#ifndef SSX3_NATIVE_PLAYER_EFFECT_COURSE_H
#define SSX3_NATIVE_PLAYER_EFFECT_COURSE_H
#include <stdint.h>
struct ssx3_grid_descriptor;
/* Native fields of the actual DF9C0 course actor. Its other streaming and
 * selection effects remain the enclosing course actor's responsibility. */
struct ssx3_player_effect_course {
 int32_t section_by_name[50];
 int32_t selection;
};
/* The real DF9C0 caller runs 4BD20/4BB70 before this mapping and sets the
 * real selection to 22 afterward; this operation alone does neither. */
int ssx3_player_effect_course_bind_sections(struct ssx3_player_effect_course *,const struct ssx3_grid_descriptor *);
int ssx3_player_effect_course_section_for(const struct ssx3_player_effect_course *,int32_t course,int32_t *section);
/* DF6D0 returns the currently live section, including the source -1 result. */
int ssx3_player_effect_course_section(const struct ssx3_player_effect_course *,int32_t *section);
#endif
