#ifndef SSX3_NATIVE_FE_BONUS_H
#define SSX3_NATIVE_FE_BONUS_H
struct ssx3_native_first_state;
struct ssx3_ui_context;
struct ssx3_fe_bonus;
struct ssx3_fe_video;
/* Native owners for 9D000 and 964E0; context registration remains its caller's
 * actual transfer. Partially constructed owners remain closable. */
int ssx3_fe_bonus_construct(struct ssx3_fe_bonus **,struct ssx3_native_first_state *,int *);
struct ssx3_ui_context *ssx3_fe_bonus_ui(struct ssx3_fe_bonus *);
int ssx3_fe_bonus_close(struct ssx3_fe_bonus **,int *);
int ssx3_fe_video_construct(struct ssx3_fe_video **,struct ssx3_native_first_state *,
 struct ssx3_ui_context *parent,const char *path,int *);
struct ssx3_ui_context *ssx3_fe_video_ui(struct ssx3_fe_video *);
/* Logical skip admission after the real input action; update still requires
 * the original draw gate before consuming it. Decline is success/consumed0. */
int ssx3_fe_video_request_skip(struct ssx3_fe_video *,int *consumed);
int ssx3_fe_video_close(struct ssx3_fe_video **,int *);
#endif
