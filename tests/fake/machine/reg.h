#pragma once
#include <stdint.h>
struct reg { int64_t r_rax, r_rdi, r_rsi, r_rdx, r_rcx, r_r10, r_r8, r_r9, r_rip, r_rsp, r_rflags, r_rbx; };
struct fpreg { char all[512]; };
