#ifndef SSX3_NATIVE_PROCESS_ARGUMENTS_H
#define SSX3_NATIVE_PROCESS_ARGUMENTS_H
#include <stdint.h>

/* Process-owned strings and flags. NULL strings denote the original empty
 * string. E0990 initializes both flag bytes to one; argument parsing does not
 * choose another startup or game state. */
struct ssx3_native_process_arguments {
 char *username, *password, *track;
 uint8_t real_frontend, hud_enabled;
 uint32_t hud_suppressed;
};
void ssx3_native_process_arguments_init(struct ssx3_native_process_arguments *);
/* E1750. The caller owns argc argument entries and stable, terminated strings
 * throughout this operation. argv[0] is unused. Missing option values stop
 * scanning but still perform the original final HUD publication. Native
 * allocation failure preserves earlier assignments for ordinary cleanup. */
int ssx3_native_process_arguments_apply(struct ssx3_native_process_arguments *,
 int32_t argc,const char *const *argv,int *native_error);
/* Release after the real process consumers and workers have stopped. */
void ssx3_native_process_arguments_close(struct ssx3_native_process_arguments *);
#endif
