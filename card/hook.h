/* See hook.c. */
#ifndef HOOK_H
#define HOOK_H
#ifdef __cplusplus
extern "C" {
#endif
enum { CARD_READY, CARD_FAILED, CARD_RESTARTED, CARD_CRASHED, CARD_GAVE_UP };
void card_run(void (*log)(const char *), void (*message)(const char *), void (*tell)(int), void (*every)(int pid, int settled));
int card_lock(void); /* other payloads wait meanwhile; -1: one of them is busy with SceShellUI */
void card_unlock(int lock);
#ifdef __cplusplus
}
#endif
#endif
