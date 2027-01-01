/* Stands in for the helper (shell/worker.cpp) in tests/shellui.c. */
extern int usleep(unsigned); static int x = 5; int *where = &x; void *elf_main(void *a) { usleep(1); return where; }
