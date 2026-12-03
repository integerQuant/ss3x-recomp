#ifndef SSX3_NATIVE_FE_LODGE_STATS_H
#define SSX3_NATIVE_FE_LODGE_STATS_H
struct ssx3_fe_lodge_stats;struct ssx3_native_first_state;struct ssx3_ui_context;
int ssx3_fe_lodge_stats_construct(struct ssx3_fe_lodge_stats **,struct ssx3_native_first_state *,int *);
struct ssx3_ui_context *ssx3_fe_lodge_stats_ui(struct ssx3_fe_lodge_stats *);
int ssx3_fe_lodge_stats_close(struct ssx3_fe_lodge_stats **,int *);
int ssx3_fe_lodge_stats_page(struct ssx3_fe_lodge_stats *,int direction,int *);
#endif
