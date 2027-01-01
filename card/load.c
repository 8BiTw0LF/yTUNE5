/*
 * Puts the helper that plays the sound (shell/worker.cpp) into SceShellUI and starts it there.
 *
 * It takes the place of a loader that waited without a limit and swallowed the signals the menus wait for: on firmware 14.42 that once left the
 * whole console standing still. Here SceShellUI is stopped twice, for some milliseconds each: once to reserve memory and fill it, once to let one of
 * its threads call pthread_create. That thread is one that sleeps in the kernel, so it is not in the middle of anything the call would need.
 */
#include <elf.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "hook.h"
#include "remote.h"
#include <ps5/mdbg.h>
#include <ps5/nid.h>

#define PAGE 0x4000u
static void (*g_say)(const char *);
static void tell_log(const char *fmt, ...) {
    char line[300];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (g_say) g_say(line);
}
static int put(pid_t pid, uintptr_t at, const void *from, size_t n) {
    struct ptrace_io_desc io = {.piod_op = PIOD_WRITE_D, .piod_offs = (void *)at, .piod_addr = (void *)from, .piod_len = n};
    return pt(PT_IO, pid, &io, 0);
}

static uintptr_t import(pid_t pid, const char *name) {
    static const char *const libs[] = {"libkernel_sys.sprx", "libkernel.sprx", "libSceLibcInternal.sprx"};
    char nid[12] = {0};
    int has = nid_encode(name, nid) != 0;
    for (unsigned i = 0; i < sizeof(libs) / sizeof(libs[0]); i++) {
        uint32_t h = 0;
        intptr_t a = 0;
        if (kernel_dynlib_handle(pid, libs[i], &h) < 0 || !h) continue;
        if ((a = kernel_dynlib_dlsym(pid, h, name)) || (has && (a = kernel_dynlib_resolve(pid, h, nid)))) return (uintptr_t)a;
    }
    return 0;
}

/* The object as it lies in memory, for address 0; where[] says what has to be moved with it. NULL: it cannot be used. */
struct image { unsigned char *mem; size_t size, entry; uint32_t *moved; unsigned n; };
static int lay_out(struct image *o, pid_t pid, const unsigned char *elf, size_t size) {
    const Elf64_Ehdr *e = (const Elf64_Ehdr *)elf;
    if (size < sizeof(*e) || memcmp(elf, ELFMAG, SELFMAG) || e->e_type != ET_DYN || e->e_phoff + e->e_phnum * sizeof(Elf64_Phdr) > size) { tell_log("the helper is no shared object"); return -1; }
    const Elf64_Phdr *p = (const Elf64_Phdr *)(elf + e->e_phoff);
    const Elf64_Dyn *d = NULL;
    size_t top = 0, rela = 0, rela_size = 0, sym = 0, str = 0;
    for (int i = 0; i < e->e_phnum; i++) if (p[i].p_type == PT_LOAD && p[i].p_vaddr + p[i].p_memsz > top) top = p[i].p_vaddr + p[i].p_memsz;
    o->size = (top + PAGE - 1) / PAGE * PAGE;
    o->entry = e->e_entry;
    if (!top || o->size > 0x1000000u || !(o->mem = calloc(1, o->size))) return -1;
    for (int i = 0; i < e->e_phnum; i++) {
        if (p[i].p_type == PT_DYNAMIC) d = (const Elf64_Dyn *)(o->mem + p[i].p_vaddr);
        if (p[i].p_type != PT_LOAD) continue;
        if (p[i].p_offset + p[i].p_filesz > size || p[i].p_filesz > p[i].p_memsz) return -1;
        memcpy(o->mem + p[i].p_vaddr, elf + p[i].p_offset, p[i].p_filesz);
    }
    for (; d && d->d_tag != DT_NULL; d++) {
        if (d->d_tag == DT_RELA) rela = d->d_un.d_ptr;
        if (d->d_tag == DT_RELASZ) rela_size = d->d_un.d_val;
        if (d->d_tag == DT_SYMTAB) sym = d->d_un.d_ptr;
        if (d->d_tag == DT_STRTAB) str = d->d_un.d_ptr;
        if (d->d_tag == DT_JMPREL) { tell_log("the helper has lazy imports"); return -1; }
    }
    if (rela + rela_size > o->size || !(o->moved = calloc(rela_size / sizeof(Elf64_Rela) + 1, sizeof(uint32_t)))) return -1;
    for (const Elf64_Rela *r = (const Elf64_Rela *)(o->mem + rela), *z = r + rela_size / sizeof(*r); r < z; r++) {
        const unsigned type = ELF64_R_TYPE(r->r_info);
        const Elf64_Sym *s = (const Elf64_Sym *)(o->mem + sym) + ELF64_R_SYM(r->r_info);
        uint64_t v = (uint64_t)r->r_addend;
        if (r->r_offset + 8 > o->size) return -1;
        if (type == R_X86_64_RELATIVE) o->moved[o->n++] = (uint32_t)r->r_offset;
        else if (type != R_X86_64_64 && type != R_X86_64_GLOB_DAT) { tell_log("the helper has a relocation of type %u", type); return -1; }
        else if (s->st_shndx != SHN_UNDEF) { v += s->st_value; o->moved[o->n++] = (uint32_t)r->r_offset; }
        else {
            const char *name = (const char *)o->mem + str + s->st_name;
            const uintptr_t a = import(pid, name);
            if (!a) { tell_log("SceShellUI has no %s", name); return -1; }
            v += a;
        }
        memcpy(o->mem + r->r_offset, &v, 8);
    }
    return 0;
}

/* Our thread calls f(a, b, c, d) from its own stack. 0: done. -1: not started, and nothing has changed. -2: it does not come back, and there is no way to undo that. */
static int remote_call(struct remote *r, uintptr_t stub, uintptr_t f, const uint64_t a[4], uint64_t *ret) {
    struct reg bak, g;
    struct fpreg fp;
    if (remote_begin(r, &bak, 0)) return -1;
    pt(PT_CLEARSTEP, r->tid, 0, 0);
    bak.r_rflags &= ~0x100;
    if (pt(PT_GETFPREGS, r->tid, &fp, 0)) return remote_fail(r, "read registers");
    g = bak;
    g.r_rip = (int64_t)stub; /* call *%rax; int3 */
    g.r_rax = (int64_t)f;
    g.r_rdi = (int64_t)a[0]; g.r_rsi = (int64_t)a[1]; g.r_rdx = (int64_t)a[2]; g.r_rcx = (int64_t)a[3];
    g.r_rsp = (int64_t)(((uint64_t)bak.r_rsp - 512) & ~15ull);
    g.r_rflags &= ~0x400;
    if (pt(PT_SETREGS, r->tid, &g, 0)) return remote_fail(r, "set registers");
    for (int64_t end = remote_ms() + 3000; remote_ms() < end;) {
        lwpid_t who = 0;
        int sig = 0, w;
        if (remote_go(r)) return -2;
        while ((w = remote_wait(r, 100, &who, &sig)) > 0 && remote_ms() < end) { }
        if (w) { if (w > 0) { errno = ETIMEDOUT; remote_fail(r, "the call does not come back"); } return -2; }
        if (sig == SIGTRAP && who == r->tid) {
            if (pt(PT_GETREGS, r->tid, &g, 0) || (uintptr_t)g.r_rip != stub + 3) { remote_fail(r, "the call went elsewhere"); return -2; }
            *ret = (uint64_t)g.r_rax;
            if (pt(PT_SETFPREGS, r->tid, &fp, 0) || pt(PT_SETREGS, r->tid, &bak, 0)) { remote_fail(r, "restore registers"); return -2; }
            return 0;
        }
        if (sig != SIGSTOP && sig != SIGTRAP) r->sig = sig;
    }
    errno = ETIMEDOUT;
    remote_fail(r, "the call does not come back");
    return -2;
}

static int is_syscall(pid_t pid, uintptr_t at) { unsigned char b[2] = {0}; return !mdbg_copyout(pid, (intptr_t)at, b, 2) && b[0] == 0x0f && b[1] == 0x05; }

/* Does our thread wait in the kernel, right after a syscall instruction? loose: where that cannot be read, being near the others of them has to do. */
static int sleeps(struct remote *r, uintptr_t gadget, int loose) {
    struct reg g;
    if (pt(PT_GETREGS, r->tid, &g, 0)) return 0;
    const uintptr_t at = (uintptr_t)g.r_rip;
    return is_syscall(r->pid, at - 2) || (loose && at > gadget - 0x40000 && at < gadget + 0x40000);
}

static int load_into(pid_t pid, struct image *o) {
    static const unsigned char call[] = {0xff, 0xd0, 0xcc};
    uintptr_t at = 0, gadget = remote_gadget(pid), create = import(pid, "pthread_create");
    if (!gadget || !create) { tell_log("SceShellUI has no %s", gadget ? "pthread_create" : "system call to borrow"); return 0; }
    const int blind = !is_syscall(pid, gadget);
    if (blind) tell_log("the helper: system calls cannot be read here");
    int busy = 0, started = 0, stiff = 0;
    for (int i = 0; i < 60 && stiff < 8 && !started; i++) {
        if (i) usleep(100000);
        struct remote t;
        card_guard(pid);
        if (remote_attach(&t, pid)) {
            card_guard(0);
            if (!strcmp(t.why, "wait") || !strcmp(t.why, "the process ended")) { tell_log("SceShellUI has ended"); return 0; }
            continue;
        }
        const int64_t since = remote_ms();
        int rc = 0;
        uint64_t ret = 0;
        if (!at) { /* the first time: a place for it. One page more for the call and what it writes */
            if ((at = remote_mmap(&t, gadget, o->size + PAGE))) {
                for (unsigned k = 0; k < o->n; k++) { uint64_t v; memcpy(&v, o->mem + o->moved[k], 8); v += at; memcpy(o->mem + o->moved[k], &v, 8); }
                if (put(pid, at, o->mem, o->size) || put(pid, at + o->size, call, sizeof(call)) || kernel_mprotect(pid, (intptr_t)at, o->size + PAGE, PROT_READ | PROT_WRITE | PROT_EXEC)) { remote_fail(&t, "place the helper"); rc = -9; }
            }
            if (!at) stiff++;
            if (!at || rc) tell_log("try %d: %s (%d)", i + 1, t.why, t.err);
        } else if (!sleeps(&t, gadget, blind || i >= 30)) busy++;
        else {
            const uint64_t a[4] = {at + o->size + 64, 0, at + o->entry, 0};
            rc = remote_call(&t, at + o->size, create, a, &ret);
            if (!rc) started = 1;
            else { stiff++; tell_log("try %d: %s (%d)", i + 1, t.why, t.err); }
        }
        if (rc == -2) { /* that thread is lost, and the menus with it: they start anew */
            remote_end(pid);
            card_guard(0);
            tell_log("SceShellUI is started anew");
            return -1;
        }
        if (remote_detach(&t)) tell_log("detach failed: %s (%d)", t.why, t.err);
        card_guard(0);
        if (started || rc) tell_log("the helper: try %d, held for %ld ms, busy %d times, pthread_create %d", i + 1, (long)(remote_ms() - since), busy, (int)ret);
        if (rc == -9 || (started && (int)ret)) return 0;
    }
    if (!started) tell_log("the helper: no quiet moment was found (busy %d times)", busy);
    return started;
}

int card_load(int pid, const unsigned char *elf, unsigned long size, void (*log)(const char *)) {
    struct image o = {0};
    g_say = log;
    const int rc = lay_out(&o, pid, elf, size) ? 0 : load_into(pid, &o);
    free(o.mem);
    free(o.moved);
    return rc;
}
