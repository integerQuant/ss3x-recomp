#include "player/effects/effect_course.h"
#include "grid/resources/descriptor.h"
#include <errno.h>
#include <string.h>
/* Authored 4FE20 section names, 50 records from 2F0F4C. */
static const char names[50][24]={
 "ARA1","BRA2","CRA3","DRA4","ERA5","ASS1","DSS2","ESS3","ABA1","CBA2",
 "EBA3","BHP1","CHP2","EHP3","ABC1","DBC2","EBC3","A","B","C","D","E",
 "EBC3_E","E_ERA5","E_ESS3","E_EHP3","E_EBA3","ERA5_C","C_CRA3","C_CHP2",
 "C_CBA2","CRA3_D","DBC2_D","D_DRA4","D_DSS2","DRA4_A","ABC1_A","A_ARA1",
 "A_ASS1","A_ABA1","ARA1_B","B_BRA2","B_BHP1","TRANSP","ASKY","BSKY","CSKY","DSKY","ESKY","dbg"
};
/* First authored section of the 28 actual 40-byte course records. */
static const uint8_t primary[28]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,49,2,7,12,17,22};
int ssx3_player_effect_course_bind_sections(struct ssx3_player_effect_course *course,const struct ssx3_grid_descriptor *descriptor)
{
 if(!course||!descriptor||(!descriptor->sections && descriptor->section_count))return EINVAL;
 for(unsigned i=0;i<50;i++) {
  course->section_by_name[i]=-1;
  for(size_t j=0;j<descriptor->section_count;j++) {
   const char *name=descriptor->sections[j].name;
   if(!memchr(name,0,sizeof descriptor->sections[j].name))return ENOTSUP;
   if(strcmp(names[i],name)==0)course->section_by_name[i]=(int32_t)j;
  }
 }
 return 0;
}
int ssx3_player_effect_course_section_for(const struct ssx3_player_effect_course *course,int32_t selected,int32_t *section)
{
 if(!course||!section)return EINVAL;
 if(selected<0||selected>=28)return ENOTSUP;
 *section=course->section_by_name[primary[selected]];return 0;
}
int ssx3_player_effect_course_section(const struct ssx3_player_effect_course *course,int32_t *section)
{return course?ssx3_player_effect_course_section_for(course,course->selection,section):EINVAL;}
