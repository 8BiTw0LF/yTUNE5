/* What the console's headers give card/remote.h and card/load.c, for tests/shellui.c. */
#pragma once
#include <stddef.h>
#include <sys/types.h>
enum { PT_CONTINUE = 7, PT_ATTACH = 10, PT_DETACH = 11, PT_IO = 12, PT_LWPINFO = 13, PT_CLEARSTEP = 16, PT_SETSTEP = 17, PT_GETREGS = 33, PT_SETREGS = 34, PT_GETFPREGS = 35, PT_SETFPREGS = 36, PIOD_WRITE_D = 2, SYS_ptrace_ = 26 };
typedef int lwpid_t;
struct ptrace_lwpinfo { lwpid_t pl_lwpid; };
struct ptrace_io_desc { int piod_op; void *piod_offs, *piod_addr; size_t piod_len; };
