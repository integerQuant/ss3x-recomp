#ifndef SSX3_NATIVE_GAMEPLAY_PROFILE_SCREEN_H
#define SSX3_NATIVE_GAMEPLAY_PROFILE_SCREEN_H
struct ssx3_save_context_base;
int ssx3_gameplay_profile_screen_setup(struct ssx3_save_context_base *,int *);
int ssx3_gameplay_profile_screen_not_ready(struct ssx3_save_context_base *,int *);
int ssx3_gameplay_profile_screen_status(struct ssx3_save_context_base *,int *);
#endif
