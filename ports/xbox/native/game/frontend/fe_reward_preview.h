#ifndef SSX3_NATIVE_FE_REWARD_PREVIEW_H
#define SSX3_NATIVE_FE_REWARD_PREVIEW_H
struct ssx3_fe_reward_preview;struct ssx3_native_first_state;struct ssx3_ui_context;struct ssx3_character_reward;
int ssx3_fe_reward_preview_open(struct ssx3_fe_reward_preview **,struct ssx3_native_first_state *,struct ssx3_ui_context *,unsigned player,unsigned kind,const struct ssx3_character_reward *,int *);
int ssx3_fe_reward_preview_ready(const struct ssx3_fe_reward_preview *);
int ssx3_fe_reward_preview_back(struct ssx3_fe_reward_preview *,int *);
int ssx3_fe_reward_preview_close(struct ssx3_fe_reward_preview **,int *);
struct ssx3_ui_context *ssx3_fe_reward_preview_ui(struct ssx3_fe_reward_preview *);
#endif
