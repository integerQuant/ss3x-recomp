#ifndef SSX3_NATIVE_FE_GAME_OPTIONS_H
#define SSX3_NATIVE_FE_GAME_OPTIONS_H
struct ssx3_fe_game_options;
struct ssx3_native_first_state;
struct ssx3_ui_context;
int ssx3_fe_game_options_construct(struct ssx3_fe_game_options **,struct ssx3_native_first_state *,int *);
struct ssx3_ui_context *ssx3_fe_game_options_ui(struct ssx3_fe_game_options *);
int ssx3_fe_game_options_close(struct ssx3_fe_game_options **,int *);
/* Typed operations shared with the real admitted controller caller. */
enum ssx3_fe_position_action {SSX3_FE_POSITION_NONE,SSX3_FE_POSITION_CONFIRM,
 SSX3_FE_POSITION_CANCEL,SSX3_FE_POSITION_LEFT,SSX3_FE_POSITION_RIGHT,
 SSX3_FE_POSITION_UP,SSX3_FE_POSITION_DOWN};
int ssx3_fe_game_options_position_action(struct ssx3_ui_context *,enum ssx3_fe_position_action,int *);
int ssx3_fe_game_options_video_confirm(struct ssx3_ui_context *,int *);
#endif
