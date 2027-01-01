/* See hook.c. */
#ifndef HOOK_H
#define HOOK_H
#ifdef __cplusplus
extern "C" {
#endif
enum { CARD_READY, CARD_FAILED, CARD_RESTARTED, CARD_CRASHED, CARD_GAVE_UP };
void card_run(void (*log)(const char *), void (*message)(const char *), void (*tell)(int), void (*every)(int pid, int settled));
/* While SceShellUI is stopped by us. If that lasts too long, whatever the reason, it is ended, and the console starts it anew: better than menus
 * that stand still until somebody pulls the plug. 0: it runs again. */
void card_guard(int pid);
/* Puts a shared object into SceShellUI and starts its elf_main in a thread. 1: it runs. 0: it could not be done, and nothing has changed. -1: SceShellUI had to be ended. */
int card_load(int pid, const unsigned char *elf, unsigned long size, void (*log)(const char *));
int card_lock(void); /* other payloads wait meanwhile; -1: one of them is busy with SceShellUI */
void card_unlock(int lock);
#ifdef __cplusplus
}
#endif
#endif
