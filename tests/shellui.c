/* card/load.c and card/remote.h against a made-up SceShellUI that behaves badly: threads that never come back to their own code, signals in between,
 * a call that never ends. What counts: nothing waits for ever, nothing is left behind in it, and no signal is lost. shellui HELPER.so */
#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "sys/ptrace.h"
#include "machine/reg.h"

enum { SHELL = 90, IMAGE = 0x500000, GADGET = 0x20000a, CREATE = 0x300000 };
struct thread { lwpid_t id; struct reg r, was; int step, asleep, stuck; };          /* stuck: its call is started over again and again */
static struct thread T[2]; static struct { int who, sig; } events[64]; static int first, last, running, attached, gone, passed, given, never, made, wide, kills, back; static unsigned char memory[0x40000]; static int failed;
static void event(int who, int sig) { events[last++ % 64].who = who; events[(last - 1) % 64].sig = sig; }
static struct thread *of(int id) { return id == T[1].id ? &T[1] : &T[0]; }
static void move(struct thread *t) {                                             /* one instruction, or all of our call */
    if (t->r.r_rip == GADGET) { t->r.r_rax = IMAGE; t->r.r_rip += 2; }
    else if (t->r.r_rip == GADGET + 2) { t->r.r_rip = 0x201234; t->r.r_rsp += 8; }
    else t->r.r_rip++;
}
static int other; static void go(void) {
    running = 1;
    if (first != last) return;
    if (given && (other = !other)) { given--; event(T[given & 1].id, SIGUSR1); return; }
    for (int i = 0; i < 2; i++) { struct thread *t = &T[i];
        if (t->r.r_rip >= IMAGE) { if (t->step) { printf("FAIL the single step is still on in the call\n"); failed++; }
            if (never) continue; if (t->r.r_rax == CREATE) { made++; if (t->r.r_rsp & 15) failed++, printf("FAIL the stack is crooked\n"); if (t->r.r_rdx < IMAGE || t->r.r_rdx >= IMAGE + 0x20000) failed++, printf("FAIL the thread begins elsewhere\n"); t->r.r_rax = 0; t->r.r_rip += 3; event(t->id, SIGTRAP); return; } }
        else if (t->step && !t->stuck) { t->asleep = 0; move(t); event(t->id, SIGTRAP); return; } }
}
static long fake_ptrace(int req, pid_t pid, void *addr, int data) {
    if (gone) { errno = ESRCH; return -1; } struct thread *t = of(pid);
    if (req == PT_ATTACH) { attached = 1; event(T[0].id, SIGSTOP); return 0; }
    if (!attached || (running && req != PT_LWPINFO)) { errno = EBUSY; return -1; }
    switch (req) {
        case PT_LWPINFO: ((struct ptrace_lwpinfo *)addr)->pl_lwpid = events[(first - 1) % 64].who; return 0;
        case PT_SETSTEP: t->step = 1; return 0; case PT_CLEARSTEP: t->step = 0; return 0;
        case PT_GETREGS: *(struct reg *)addr = t->r; return 0; case PT_SETREGS: t->r = *(struct reg *)addr; return 0; case PT_GETFPREGS: case PT_SETFPREGS: return 0;
        case PT_IO: { struct ptrace_io_desc *d = addr; const size_t at = (size_t)d->piod_offs - IMAGE; if (at + d->piod_len > sizeof(memory)) { errno = EFAULT; return -1; } memcpy(memory + at, d->piod_addr, d->piod_len); return 0; }
        case PT_CONTINUE: if (data) passed++; go(); return 0;
        case PT_DETACH: if (data == SIGKILL) { back = gone = 1; attached = 0; return 0; } if (data) passed++; attached = 0; first = last = running = 0;
            for (int i = 0; i < 2; i++) if (T[i].step || T[i].r.r_rip >= CREATE || (T[i].r.r_rip >= GADGET && T[i].r.r_rip <= GADGET + 2) || T[i].r.r_rsp != T[i].was.r_rsp || T[i].r.r_rdi != T[i].was.r_rdi) { printf("FAIL something of ours is left in thread %d\n", T[i].id); failed++; }
            return 0;
        default: errno = EINVAL; return -1;
    }
}
static pid_t fake_waitpid(pid_t pid, int *st, int how) { (void)how; if (gone) { if (gone++ == 1) { if (st) *st = SIGKILL; return pid; } errno = ECHILD; return -1; } if (first == last) return 0; running = 0; const int s = events[first++ % 64].sig; if (st) *st = s << 8 | 0x7f; return pid; }
static int fake_kill(pid_t pid, int sig) { (void)pid; if (sig == SIGKILL) { gone = 1; kills++; } else if (sig == SIGSTOP) event(T[wide ? 1 : 0].id, SIGSTOP); return 0; }
static int fake_usleep(unsigned us) { struct timespec t = { 0, us > 1000 ? 1000000 : us * 1000L }; nanosleep(&t, NULL); T[0].asleep = !attached ? 1 : T[0].asleep; return 0; }
#undef __syscall
#define __syscall(n, req, pid, addr, data) fake_ptrace(req, pid, addr, data)
#undef SYS_ptrace
#define SYS_ptrace 26
#define waitpid fake_waitpid
#define kill fake_kill
#define usleep fake_usleep
uint64_t kernel_get_ucred_authid(pid_t p) { (void)p; return 1; } int kernel_set_ucred_authid(pid_t p, uint64_t v) { (void)p; (void)v; return 0; } int kernel_get_ucred_caps(pid_t p, uint8_t *c) { (void)p; memset(c, 0, 16); return 0; } int kernel_set_ucred_caps(pid_t p, const uint8_t *c) { (void)p; (void)c; return 0; }
int kernel_dynlib_handle(pid_t p, const char *n, uint32_t *h) { (void)p; (void)n; *h = 1; return 0; } intptr_t kernel_dynlib_dlsym(pid_t p, uint32_t h, const char *n) { (void)p; (void)h; return !strcmp(n, "pthread_create") ? CREATE : !strcmp(n, "usleep") ? 0x7777 : 0; } intptr_t kernel_dynlib_resolve(pid_t p, uint32_t h, const char *n) { (void)p; (void)h; return !strcmp(n, "HoLVWNanBBc") ? GADGET - 0xa : 0; }
int kernel_mprotect(pid_t p, intptr_t a, size_t n, int w) { (void)p; (void)a; (void)n; (void)w; return 0; } int nid_encode(const char *n, char *o) { (void)n; (void)o; return 0; }
static int noise, blind; int mdbg_copyout(pid_t p, intptr_t a, void *o, size_t n) { (void)p; if (blind) return -1; if (a == GADGET) { memcpy(o, "\x0f\x05", n); return 0; } memcpy(o, T[0].asleep && !(noise && noise--) ? "\x0f\x05" : "\x90\x90", n); return 0; }
static int held; void card_guard(int pid) { held = pid; }
#include "../card/load.c"

static char said[4000]; static void hears(const char *line) { const size_t n = strlen(said); if (n + strlen(line) + 2 < sizeof(said)) sprintf(said + n, "%s\n", line); }
static void fresh(void) { memset(T, 0, sizeof(T)); memset(memory, 0, sizeof(memory)); for (int i = 0; i < 2; i++) { T[i].id = 100 + i; T[i].r.r_rip = 0x201000; T[i].r.r_rsp = 0x7008; T[i].r.r_rdi = 42; T[i].was = T[i].r; T[i].asleep = 1; } first = last = running = attached = gone = passed = given = never = made = wide = kills = back = noise = blind = 0; said[0] = 0; }
static void ok(const char *what, int yes) { printf("%s %s\n", yes ? "ok  " : "FAIL", what); if (!yes) { failed++; printf("%s", said); } }
int main(int n, char **v) {
    FILE *f = n > 1 ? fopen(v[1], "rb") : NULL; static unsigned char elf[1 << 20]; const size_t size = f ? fread(elf, 1, sizeof(elf), f) : 0; int rc; int64_t t;
    fresh(); rc = card_load(SHELL, elf, size, hears); ok("the helper is put in and started", rc == 1 && made == 1 && !attached && !held);
    uint64_t moved = 0, outside = 0; for (size_t i = 0; i + 8 <= sizeof(memory); i += 8) { uint64_t x; memcpy(&x, memory + i, 8); moved += x > IMAGE && x < IMAGE + 0x20000; outside += x == 0x7777; } ok("its addresses are right", moved >= 1 && outside == 1);
    fresh(); given = 9; rc = card_load(SHELL, elf, size, hears); ok("signals in between reach the menus", rc == 1 && passed > 0 && passed == 9 - given);
    fresh(); noise = 7; rc = card_load(SHELL, elf, size, hears); ok("it waits for a thread that is not in the middle of something", rc == 1 && made == 1 && noise == 0);
    fresh(); blind = 1; rc = card_load(SHELL, elf, size, hears); ok("it also starts where system calls cannot be read", rc == 1 && made == 1);
    fresh(); T[0].stuck = 1; wide = 1; t = remote_ms(); rc = card_load(SHELL, elf, size, hears); ok("a thread that never moves: no harm is done, and it ends", rc == 0 && made == 0 && !kills && !attached && !held && remote_ms() - t < 12000);
    fresh(); never = 1; t = remote_ms(); rc = card_load(SHELL, elf, size, hears); ok("a call that never ends: the menus are given back to end and start anew, after three seconds", rc == -1 && back && kills == 1 && !held && remote_ms() - t < 5000); if (failed) printf("rc %d kills %d held %d %d ms\n", rc, kills, held, (int)(remote_ms() - t));
    fresh(); rc = card_load(SHELL, elf, 100, hears); ok("half a file is refused", rc == 0 && !attached); fresh(); gone = 5; ok("menus that are gone", card_load(SHELL, elf, size, hears) == 0 && !held);
    printf(failed ? "FAILED %d\n" : "all well\n", failed); return failed != 0;
}
