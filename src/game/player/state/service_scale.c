#include "player/state/service_scale.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_options.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services_data.h"
#include "services/modes/game_mode_selection.h"
#include "frontend/scenes/mesh_scene.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
int ssx3_player_character_animation_mask(const struct ssx3_character_process *characters,
 unsigned player,uint32_t *mask)
{
 if(!characters||!mask||player>=19||characters->active_selections[player]>=6)return EINVAL;
 int character=characters->selections[characters->active_selections[player]].character;
 static const uint32_t masks[10]={1,4,32,2,8,256,512,128,16,64};
 *mask=character>=0&&character<10?masks[character]:UINT32_MAX;
 return 0;
}
int ssx3_player_service_scale(const struct ssx3_character_process *characters,
 const struct ssx3_game_mode_selection *mode,unsigned player,float *scale)
{
 if(!characters||!mode||!scale||player>=19||characters->active_selections[player]>=6)return EINVAL;
 const struct ssx3_character_selection *selection=&characters->selections[characters->active_selections[player]];
 int variant=selection->variant;
 if(variant&&(mode->session!=0||player!=0)){
  static const float variants[20]={
   0.98f,0.85f,0.9f,1.0f,0.85f,0.75f,0.9f,0.75f,1.0f,1.0f,
   1.2f,1.0f,1.3f,1.3f,0.9f,0.9f,1.5f,0.9f,0.7f,2.0f};
  *scale=variant>=10&&variant<30?variants[variant-10]:0.9f;return 0;
 }
 if(selection->flags&4u){*scale=0.8f;return 0;}
 int character=selection->character;if(character<0||character>=10)return EINVAL;
 int32_t height;memcpy(&height,&characters->characters[character].attributes[2],sizeof height);
 float stored=ssx3_native_original_i32_f32(height);
 *scale=ssx3_native_original_div_f32(stored,100.0f);return 0;
}
int ssx3_player_scene_apply_service_scale(struct ssx3_menu_mesh_scene *scene,
 const struct ssx3_character_process *characters,const struct ssx3_game_mode_selection *mode,
 unsigned player,float *scale)
{
 if(!scene||!scene->ready||!scale)return EINVAL;
 int error=ssx3_player_service_scale(characters,mode,player,scale);if(error)return error;
 scene->scale[0]=scene->scale[1]=scene->scale[2]=*scale;scene->scale[3]=1.0f;
 return 0;
}
/* 4DC40: 4AB00 resolves the actual Player's current character; database
 * record +44 is the decoded second character attribute. */
int ssx3_player_service_stance(const struct ssx3_character_process *characters,
 unsigned player,uint8_t *stance)
{
 if(!characters||!stance||player>=19||characters->active_selections[player]>=6)return EINVAL;
 int character=characters->selections[characters->active_selections[player]].character;
 if(character<0||character>=10)return EINVAL;
 *stance=characters->characters[character].attributes[1]!=0;return 0;
}

int ssx3_player_profile_enabled(const struct ssx3_character_process *characters,
 const struct ssx3_game_services_data *data,unsigned player,uint8_t *enabled)
{
 if(!characters||!data||!enabled||characters->profiles_initialized!=30||player>=19||characters->active_selections[player]>=6)return EINVAL;
 unsigned slot=characters->active_selections[player];
 const struct ssx3_character_selection *saved=&characters->selections[slot];
 unsigned profile=saved->identity==-1?2u:(saved->flags&1u);
 int character=data->current_selections[slot].character;
 if(character<0||character>=10)return EINVAL;
 *enabled=characters->profiles[profile][character].enabled;return 0;
}
static int service_stat_ratio(const struct ssx3_character_process *c,const struct ssx3_game_services_data *d,
 unsigned player,int32_t override,unsigned column,double *ratio)
{
 if(!c||!d||!ratio||player>=19)return EINVAL;
 uint32_t slot=c->active_selections[player];if(slot>=6)return ERANGE;
 const struct ssx3_character_selection *saved=&c->selections[slot];
 /*510A0 reads the independent current snapshot;4AB00/4AB40 do not. */
 if(d->current_selections[slot].flags&4u){*ratio=0.5;return 0;}
 int character=saved->character;if(character<0||character>=10)return ERANGE;
 unsigned profile=saved->identity==-1?2u:(saved->flags&1u);
 int8_t limit;memcpy(&limit,&c->value_defaults[character].limits[column],1);
 int32_t value=override;
 if(value<=0){int8_t current;memcpy(&current,&d->current_values[profile][character][column],1);value=current/5;}
 *ratio=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(ssx3_native_original_i32_f32(value)),
  ssx3_native_original_i32_f32(limit));return 0;
}
int ssx3_player_service_speed(const struct ssx3_character_process *c,const struct ssx3_game_services_data *d,
 unsigned player,int32_t override,double *ratio)
{return service_stat_ratio(c,d,player,override,0,ratio);}
int ssx3_player_service_score_gain(const struct ssx3_character_process *c,const struct ssx3_game_services_data *d,
 unsigned player,int32_t override,double *ratio)
{return service_stat_ratio(c,d,player,override,2,ratio);}
int ssx3_player_service_contact(const struct ssx3_character_process *c,const struct ssx3_game_services_data *d,
 unsigned player,int32_t override,double *ratio)
{return service_stat_ratio(c,d,player,override,5,ratio);}
int ssx3_player_service_rotation(const struct ssx3_character_process *c,const struct ssx3_game_services_data *d,
 unsigned player,int32_t override,double *ratio)
{return service_stat_ratio(c,d,player,override,1,ratio);}

/*56F80: the distinct mode-4 handling stat uses column 6. */
int ssx3_player_service_mode4(const struct ssx3_character_process *c,const struct ssx3_game_services_data *d,
 unsigned player,int32_t override,double *ratio)
{return service_stat_ratio(c,d,player,override,6,ratio);}
int ssx3_player_service_ground(const struct ssx3_character_process *c,const struct ssx3_game_services_data *d,
 unsigned player,int32_t override,double *ratio)
{return service_stat_ratio(c,d,player,override,3,ratio);}

/*569A0: seven signed current stat bytes, each divided by5 before the sum.
 * The minimum is applied after signed division by7, not to each stat. */
int ssx3_player_service_level(const struct ssx3_character_process *c,const struct ssx3_game_services_data *d,
 unsigned player,int32_t *out)
{
 if(!c||!d||!out||player>=19)return EINVAL;
 uint32_t slot=c->active_selections[player];if(slot>=6)return ERANGE;
 int32_t profile,character=c->selections[slot].character;
 if(!ssx3_character_selected_category(c,player,&profile)||profile<0||profile>=3||character<0||character>=10)return ERANGE;
 int32_t total=0;
 for(unsigned i=0;i<7;i++){int8_t value;memcpy(&value,&d->current_values[profile][character][i],1);total+=value/5;}
 total/=7;*out=total<1?1:total;return 0;
}

int ssx3_player_service_score_achievement(const struct ssx3_character_process *c,const struct ssx3_game_services_data *d,
 unsigned player,int32_t delta,int *out)
{
 if(!c||!d||!out||player>=19)return EINVAL;
 uint32_t slot=c->active_selections[player];if(slot>=6)return ERANGE;
 if(d->current_selections[slot].flags&4u){*out=0;return 0;}
 int32_t level;int e=ssx3_player_service_level(c,d,player,&level);if(e)return e;
 level-=1;if(level<0)level=0;else if(level>10)level=10;
 static const int32_t threshold[11]={3000,5000,7000,9000,12000,15000,20000,25000,30000,40000,50000};
 *out=delta>=threshold[level];return 0;
}

/* 4C5C0/4C7B0/4C870/4C930: use the real saved selection and current
 * option snapshot, including the four authored special-character overrides. */
int ssx3_player_service_trick_choice(const struct ssx3_character_process *c,
 const struct ssx3_game_services_data *d,unsigned player,unsigned group,uint8_t alternate,
 unsigned field,uint32_t *choice)
{
 if(!c||!d||!choice||player>=19||group>=15||field>=3)return EINVAL;
 unsigned slot=c->active_selections[player];if(slot>=6)return ERANGE;
 const struct ssx3_character_selection *saved=&c->selections[slot];
 int variant=saved->variant;int special=0;
 if(group==4){if(variant==20)special=1;else if(variant==24)special=2;else if(variant==28)special=3;}
 else if(group==9&&variant==25)special=4;
 if(special){
  static const uint16_t overrides[3][4]={{160,159,161,162},{210,209,211,212},{82,81,83,84}};
  *choice=overrides[field][special-1];return 0;
 }
 const struct ssx3_game_trick_group *row=ssx3_game_services_trick_group(group);
 if(!row)return ERANGE;if(!row->count){*choice=field==2?0u:0x1b6u;return 0;}
 unsigned profile=saved->identity==-1?2u:(saved->flags&1u);int character=saved->character;
 if(profile>=3||character<0||character>=10)return ERANGE;
 const struct ssx3_character_option *option=&d->current_options[profile][character][group];
 unsigned index=alternate?option->selected:option->kind;
 if(index>=row->count||!row->choices)return ERANGE;
 const struct ssx3_game_uber_choice *value=&row->choices[index];
 *choice=field==0?value->animation:field==1?value->alternate:value->name;return 0;
}
