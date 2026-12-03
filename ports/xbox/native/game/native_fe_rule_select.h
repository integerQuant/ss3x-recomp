#ifndef SSX3_NATIVE_FE_RULE_SELECT_H
#define SSX3_NATIVE_FE_RULE_SELECT_H
struct ssx3_fe_rule_select;
struct ssx3_native_first_state;
struct ssx3_ui_context;
int ssx3_fe_rule_select_construct(struct ssx3_fe_rule_select **,struct ssx3_native_first_state *,int *);
struct ssx3_ui_context *ssx3_fe_rule_select_context(struct ssx3_fe_rule_select *);
int ssx3_fe_rule_select_close(struct ssx3_fe_rule_select **,int *);
#endif
