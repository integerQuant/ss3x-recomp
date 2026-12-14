#include "frontend/riders/rider_uber.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/menus/context_factory.h"
#include "frontend/riders/character_camera.h"
#include "frontend/riders/uber_pose.h"
#include "frontend/equipment/buy.h"
#include "frontend/startup/owner.h"
#include "services/process/process_callbacks.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "services/game/game_music.h"
#include "player/animation/runtime.h"
#include "frontend/riders/character_process.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text.h"
#include "frontend/ui/fonts.h"
#include "rendering/fonts/font_measure.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/input.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/controller_overlay.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_fe_rider_uber {
 struct ssx3_fe_ui_context context;struct ssx3_fe_rider_uber **slot;struct ssx3_native_first_state *frontend;
 struct ssx3_ui_screen *screen;struct ssx3_ui_context *next;struct ssx3_ui_menu *main,*trick;struct ssx3_fe_buy *buy;
 int32_t character;uint8_t player,initialized,submenu;unsigned phase,buy_phase,buy_group,buy_choice;uint16_t buy_cost;int activation_error;
};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_rider_uber *o=(void *)base;if(!o||owner!=&o->frontend->context_owner)return 0;struct ssx3_fe_rider_uber *v=o;int e=0;return ssx3_fe_rider_uber_close(&v,&e);}
int ssx3_fe_rider_uber_construct(struct ssx3_fe_rider_uber **slot,struct ssx3_native_first_state *f,uint8_t player,int *error)
{if(!error)return 0;*error=0;if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->process||!f->process->process_context||!f->process->selected_cursor||!f->ui_engine||!f->fe_delegate||player>=2){*error=EINVAL;return 0;}
 if(!ssx3_process_callbacks_is_actor(f->process->process_context->callbacks)){*error=EPERM;return 0;}struct ssx3_fe_rider_uber *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}
 ssx3_fe_ui_context_construct(&o->context,f->ui_engine);o->frontend=f;o->slot=slot;o->player=player;o->context.base.identity=18;o->context.base.equipment_category=(int8_t)player;
 o->context.base.ops=&ops;o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;*slot=o;*f->process->selected_cursor=-1;
 return ssx3_fe_ui_delegate_player_controller(f->fe_delegate,player,&o->context.base.controller_mask,error);}
struct ssx3_ui_context *ssx3_fe_rider_uber_ui(struct ssx3_fe_rider_uber *o){return o?&o->context.base:NULL;}
int ssx3_fe_rider_uber_close(struct ssx3_fe_rider_uber **slot,int *error)
{if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_rider_uber *o=*slot;if(!o)return 1;if(o->context.base.registered){*error=EBUSY;return 0;}
 if(!ssx3_fe_buy_close(&o->buy,error))return 0;ssx3_ui_context_close(&o->context.base);if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;}
static struct ssx3_ui_object *find(struct ssx3_fe_rider_uber *o,const char *name)
{return o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id(name)):NULL;}
static void visible(struct ssx3_fe_rider_uber *o,const char *name,int on)
{struct ssx3_ui_object *v=find(o,name);if(v)ssx3_ui_object_set_visible(v,on);}
static int ascii(struct ssx3_fe_rider_uber *o,struct ssx3_ui_object *v,const char *s,int *error)
{if(!v)return 1;if(!s||!v->definition||v->definition->node_kind!=7||!o->frontend->process->text_globals){*error=EINVAL;return 0;}size_t n=strlen(s);if(n>1023){*error=EOVERFLOW;return 0;}uint16_t wide[1024];for(size_t i=0;i<=n;i++)wide[i]=(unsigned char)s[i];((struct ssx3_ui_text *)v)->text_key=0;return ssx3_ui_text_set_wide((void *)v,wide,n,&o->frontend->process->text_globals->separator,error);}
static int key(struct ssx3_ui_object *v,const char *s,int *error)
{if(!v)return 1;if(!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}((struct ssx3_ui_text *)v)->text_key=ssx3_ui_name_id(s);v->flags&=~UINT32_C(4);return 1;}
static int texture(struct ssx3_fe_rider_uber *o,struct ssx3_ui_object *v,const char *name,int *error)
{if(!v)return 1;if(!v->definition||v->definition->node_kind!=1||!o->context.base.engine->textures){*error=EINVAL;return 0;}struct ssx3_ui_sprite *sprite=(void *)v;sprite->fallback_texture_selector=-1;ssx3_ui_sprite_set_texture(sprite,o->context.base.engine->textures,ssx3_ui_name_id(name));return 1;}
static int configure(struct ssx3_ui_context *base,struct ssx3_ui_object *v,int *error)
{struct ssx3_fe_rider_uber *o=(void *)base;static const struct {const char *node,*label;uint32_t group;} map[]={{"mute","Mute",1},{"indy","Indy",3},{"stalefish","Stalefish",2},{"method","Method",0},{"nose","Nose Grab",4},{"tail","Tail Grab",9}};
 for(unsigned i=0;i<6;i++)if(v->identifier==ssx3_ui_name_id(map[i].node)){v->command=map[i].group;return ascii(o,v,map[i].label,error);}
 if(v->identifier==ssx3_ui_name_id("done"))v->command=UINT32_MAX;
 if(v->identifier==ssx3_ui_name_id("MenuMain")){if(!v->definition||v->definition->node_kind!=3){*error=EINVAL;return 0;}o->main=(void *)v;}
 if(v->identifier==ssx3_ui_name_id("MenuTrick")){if(!v->definition||v->definition->node_kind!=3){*error=EINVAL;return 0;}o->trick=(void *)v;}return 1;}
static int options(struct ssx3_fe_rider_uber *o,unsigned group,const struct ssx3_game_uber_choice **choices,unsigned *count,struct ssx3_character_option **option,int *error)
{return ssx3_game_services_uber_options(o->frontend->process->services,o->player,group,choices,count,option,error);}
/* 8A2F0 initializes nine real row/checkbox slots before admitting the
 * selected category's actually unlocked choices. */
static int refresh_rows(struct ssx3_fe_rider_uber *o,int *error)
{
 if(!o->main||!o->trick){*error=EINVAL;return 0;}struct ssx3_ui_object *rows[9],*boxes[9];
 for(unsigned i=0;i<9;i++){char name[16];snprintf(name,sizeof name,"Trick%02u",i);rows[i]=find(o,name);snprintf(name,sizeof name,"ck%02u",i);boxes[i]=find(o,name);
  if(rows[i]){rows[i]->flags|=0x20u;ssx3_ui_object_set_visible(rows[i],0);rows[i]->command=UINT32_MAX;}
  if(boxes[i]){ssx3_ui_object_set_visible(boxes[i],0);boxes[i]->command=UINT32_MAX;}}
 unsigned group=o->main->selected?o->main->selected->command:1;const struct ssx3_game_uber_choice *choices=NULL;unsigned count=0;struct ssx3_character_option *option=NULL;
 if(!options(o,group,&choices,&count,&option,error))return 0;unsigned row=0;
 for(unsigned i=0;i<count;i++)if(option->unlocked&(UINT32_C(1)<<(i&31))){
  if(row>=9){*error=EOVERFLOW;return 0;}const char *name=ssx3_game_services_uber_name(choices[i].name);if(!name){*error=ENODATA;return 0;}
  if(rows[row]){if(!ascii(o,rows[row],name,error))return 0;ssx3_ui_object_set_visible(rows[row],1);rows[row]->flags&=~UINT32_C(0x20);rows[row]->command=i;}
  if(boxes[row]){ssx3_ui_object_set_visible(boxes[row],1);const char *image=(option->available&(UINT32_C(1)<<(i&31)))?"yell_dollar sign":option->selected==i?"checkbox":"empty box";
   if(!texture(o,boxes[row],image,error))return 0;}++row;}
 return 1;
}
/* 8AB10: real screen, current selection, model request, camera and music.
 * The menu is kept private until all of 8A2F0's button-layout effects exist. */
static int activate(struct ssx3_ui_context *base,int *error)
{
 struct ssx3_fe_rider_uber *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;
 if(o->activation_error){*error=o->activation_error;return 0;}
 if(!o->phase){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(base->engine,&o->screen,base,ssx3_ui_name_id("66ut_btnmap"),p->ui_object_initial);
  if(st!=SSX3_UI_ENGINE_OK){*error=base->engine->native_error?base->engine->native_error:st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;o->activation_error=*error;return 0;}o->phase=1;}
 if(o->phase==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}o->phase=2;}
 if(o->phase==2){if(!ssx3_game_services_current_character(p->services,o->player,&o->character,error)||!ssx3_game_services_capture_current_selection(p->services,error))return 0;
  if(o->character<0||o->character>=10||!p->renderer||!p->renderer->owner||!p->renderer->owner->world){*error=EINVAL;return 0;}
  ssx3_menu_actor_request_model(&o->frontend->actors[o->player],o->character,0,p->renderer->source_frame_number);ssx3_menu_actor_request_active(&o->frontend->actors[o->player],0);o->phase=3;}
 if(o->phase==3){if(!ssx3_fe_uber_camera_start(&o->frontend->camera,p->renderer->owner->world)){*error=ERANGE;return 0;}
  uint32_t fov_bits=UINT32_C(0x3edf66f3);memcpy(&o->frontend->camera.projection[0],&fov_bits,4);o->phase=4;}
 if(o->phase==4){if(!ssx3_native_game_audio_set_mode(p->audio,5,error))return 0;o->phase=5;}
 if(o->phase==5){visible(o,"cost_num",0);visible(o,"cost_text",0);visible(o,"have_num",0);visible(o,"have_text",0);visible(o,"btext5",0);visible(o,"xby",0);o->phase=6;}
 return 1;
}
/* 8A280, 1A9350 and 1AC450: admitted texture dimensions and actual
 * localized text/parent positions, rather than baked button sizes. */
static int icon(struct ssx3_fe_rider_uber *o,struct ssx3_ui_object *v,const char *image,float scale,int *error)
{
 if(!v||!v->definition||v->definition->node_kind!=1){*error=EINVAL;return 0;}
 struct ssx3_ui_sprite *sprite=(void *)v;if(image){if(!texture(o,v,image,error))return 0;}else{sprite->texture=NULL;sprite->fallback_texture_selector=-1;}
 if(!sprite->texture){ssx3_ui_object_set_visible(v,0);return 1;}
 const float *c=sprite->texture->coordinate;float extent[3];
 if(v->node_ops->extent)v->node_ops->extent(v,extent);else memcpy(extent,v->parameters,sizeof extent);
 extent[0]=ssx3_native_original_mul3_f32(ssx3_native_original_sub_f32(c[2],c[1]),scale,0.5f);
 extent[1]=ssx3_native_original_mul3_f32(ssx3_native_original_sub_f32(c[3],c[0]),scale,0.5f);
 ssx3_ui_node_set_extent(v,extent);ssx3_ui_object_set_visible(v,1);return 1;
}
static int text_size(struct ssx3_fe_rider_uber *o,struct ssx3_ui_object *v,float size[2],int *error)
{
 size[0]=size[1]=0;if(!v||!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}
 struct ssx3_ui_text *t=(void *)v;struct ssx3_ui_engine *e=o->context.base.engine;
 if((!t->text_buffer||!(v->flags&4u))&&!ssx3_ui_text_resolve(t,e->locale,&e->text_globals->separator,error))return 0;
 struct ssx3_native_font_resource *font=e->fonts?e->fonts->entries[t->text_flags&3u].font:NULL;if(!font||!t->text_buffer)return 1;
 float bounds[4];ssx3_native_font_measure16(&font->style,v->scale[0],v->scale[1],t->text_buffer,bounds,0);size[0]=bounds[2];size[1]=bounds[3];return 1;
}
static void absolute_position(const struct ssx3_ui_object *v,float out[3])
{memcpy(out,v->position,3*sizeof(float));for(v=v->parent;v;v=v->parent)for(unsigned i=0;i<3;i++)out[i]=ssx3_native_original_add_f32(v->position[i],out[i]);}
static void extent(const struct ssx3_ui_object *v,float out[3])
{if(v->node_ops->extent)v->node_ops->extent(v,out);else memcpy(out,v->parameters,3*sizeof(float));}
static int button_icons(struct ssx3_fe_rider_uber *o,unsigned group,int *error)
{
 int rumble=0;int32_t scheme=0;if(!ssx3_game_services_controller_options_get(o->frontend->process->services,o->player,&rumble,&scheme,error))return 0;
 struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(o->frontend->process->services,&config,error))return 0;
 const char *left=NULL,*right=NULL;switch((config->current.flags>>22)&7u){case 0:case 2:left="xbtr_L";right="xbtr_R";break;case 1:left="Left Trigger";right="Right Trigger";break;case 3:left="Left Trigger span";right="Right Trigger";break;default:break;}
 const char *first=NULL,*second=NULL;float first_scale=0.8f,second_scale=0.8f;
 if(scheme){switch(group){case 0:first="xbbt_y";break;case 1:first="xbbt_b";break;case 2:first="xbbt_a";break;case 3:first="xbbt_x";break;case 4:first="xbbt_x";second="xbbt_y";break;case 9:first="xbbt_a";second="xbbt_b";break;}}
 else {switch(group){case 0:first="xbbt_y";break;case 1:first="xbbt_b";break;case 2:first=right;first_scale=0.65f;break;case 3:first="xbbt_x";break;case 4:first="xbbt_x";second=right;second_scale=0.65f;break;case 9:first="xbbt_x";second=right;second_scale=0.65f;break;}}
 struct ssx3_ui_object *i0=find(o,"InstBtn0"),*i1=find(o,"InstBtn1"),*i2=find(o,"InstBtn2");
 if(!icon(o,i0,first,first_scale,error)||!icon(o,i1,second,second_scale,error)||!icon(o,i2,left,0.65f,error))return 0;
 struct ssx3_ui_object *t0=find(o,"inst0"),*t1=find(o,"inst1"),*t2=find(o,"inst2_xbox");float a[2],c[2],unused[2],p0[3],p2[3],e0[3],e1[3],e2[3];
 if(!text_size(o,t0,a,error)||!text_size(o,t1,unused,error)||!text_size(o,t2,c,error))return 0;
 absolute_position(t0,p0);absolute_position(t2,p2);extent(i0,e0);extent(i1,e1);extent(i2,e2);
 float x=ssx3_native_original_add_f32(a[0],p0[0]);i0->position[0]=x;
 if(((struct ssx3_ui_sprite *)i1)->texture){i1->position[0]=ssx3_native_original_add_f32(ssx3_native_original_add_f32(x,e0[0]),10.0f);i1->position[1]=ssx3_native_original_add_f32(i1->position[1],10.0f);}
 else memset(i1->position,0,sizeof i1->position);
 i2->position[0]=ssx3_native_original_add_f32(c[0],p2[0]);
 float next=ssx3_native_original_add_f32(i1->position[0],e0[0]);next=ssx3_native_original_add_f32(next,ssx3_native_original_add_f32(a[1],10.0f));
 t1->position[0]=ssx3_native_original_add_f32(ssx3_native_original_add_f32(next,t1->position[0]),10.0f);
 (void)rumble;(void)e1;(void)e2;return 1;
}
static int money(struct ssx3_fe_rider_uber *o,struct ssx3_ui_object *v,int32_t value,int *error)
{
 struct ssx3_game_configuration *c=NULL;if(!ssx3_game_services_configuration(o->frontend->process->services,&c,error))return 0;
 unsigned language=(c->current.flags>>22)&7u;char sep=language==0?',':language==2?'.':' ';int prefix=language!=1&&language!=3;
 uint32_t magnitude=value<0?0u-(uint32_t)value:(uint32_t)value;int32_t signed_magnitude;memcpy(&signed_magnitude,&magnitude,4);
 char raw[16],out[32];snprintf(raw,sizeof raw,"%d",signed_magnitude);size_t n=0,len=strlen(raw);if(prefix){out[n++]='$';out[n++]=' ';}if(value<0)out[n++]='-';
 for(size_t i=0;i<len;i++){if(i&&(len-i)%3==0)out[n++]=sep;out[n++]=raw[i];}if(!prefix){out[n++]=' ';out[n++]='$';}out[n]=0;return ascii(o,v,out,error);
}
static int current(struct ssx3_fe_rider_uber *o,unsigned *group,unsigned *choice,const struct ssx3_game_uber_choice **choices,struct ssx3_character_option **option,int *error)
{
 if(!o->main||!o->trick||!o->main->selected||!o->trick->selected){*error=EINVAL;return 0;}*group=o->main->selected->command;*choice=o->trick->selected->command;
 unsigned count=0;if(!options(o,*group,choices,&count,option,error))return 0;if(*choice>=count){*error=ERANGE;return 0;}return 1;
}
static int cost_help(struct ssx3_fe_rider_uber *o,int *error)
{
 unsigned group,choice;const struct ssx3_game_uber_choice *choices;struct ssx3_character_option *option;
 if(!current(o,&group,&choice,&choices,&option,error))return 0;
 struct ssx3_game_song_profile profile;if(!ssx3_game_services_song_profile(o->frontend->process->services,o->player,(unsigned)o->character,&profile,error))return 0;
 uint32_t bit=UINT32_C(1)<<(choice&31);const char *help=NULL;
 if((option->unlocked&bit)&&!(option->available&bit))help="kT_66HELPCustomUber";
 else if(o->frontend->process->process_context->game_mode.selection.session)help="kT_FEHELPTrickBuyCTM";
 else if(option->available&bit)help=profile.credit<(int32_t)choices[choice].cost?"kT_OVRCMNSaveCashUber":"kT_FEHELPTrickAvailBuy";
 if(help&&!key(find(o,"helptext_custom"),help,error))return 0;
 return money(o,find(o,"cost_num"),choices[choice].cost,error)&&money(o,find(o,"have_num"),profile.credit,error);
}
static void details_visible(struct ssx3_fe_rider_uber *o,int on)
{static const char *const names[]={"To Execute info","Checkboxes","MenuTrick","InstBtn0","InstBtn1","InstBtn2"};for(unsigned i=0;i<6;i++)visible(o,names[i],on);}
static void purchase_visible(struct ssx3_fe_rider_uber *o,int on)
{static const char *const names[]={"cost_num","cost_text","have_num","have_text","btext5","xby"};for(unsigned i=0;i<6;i++)visible(o,names[i],on);}
static int refresh_all(struct ssx3_fe_rider_uber *o,int *error)
{if(!refresh_rows(o,error))return 0;unsigned group=o->main&&o->main->selected?o->main->selected->command:1;return button_icons(o,group,error);}
static int transition(struct ssx3_ui_context *base,int requested,int *complete,int *error)
{if(!complete||!error)return 0;*complete=0;*error=0;struct ssx3_fe_rider_uber *o=(void *)base;if(requested&&!refresh_all(o,error))return 0;return 1;}
static int poll(struct ssx3_ui_context *base,int *complete,int *error)
{(void)base;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static int apply(struct ssx3_ui_context *base,int active,int *error)
{(void)active;struct ssx3_fe_rider_uber *o=(void *)base;return !o->screen||ssx3_ui_screen_set_active(o->screen,1,error);}
static void deactivate(struct ssx3_ui_context *base,int arg)
{(void)arg;struct ssx3_fe_rider_uber *o=(void *)base;ssx3_menu_actor_request_active(&o->frontend->actors[o->player],0);}
static int close_screens(struct ssx3_ui_context *base,int *error)
{if(!error)return 0;*error=0;struct ssx3_fe_rider_uber *o=(void *)base;if(!ssx3_fe_buy_close(&o->buy,error))return 0;ssx3_ui_context_close_screens(base);o->screen=NULL;o->main=o->trick=NULL;o->phase=0;o->activation_error=0;return 1;}
static int play_error(struct ssx3_fe_rider_uber *o,int *error)
{struct ssx3_ui_sound *sound=o->context.base.engine->sound;if(!sound||!sound->play){*error=ENOTSUP;return 0;}return sound->play(sound,4,error);}
static int preview(struct ssx3_fe_rider_uber *o,const struct ssx3_game_uber_choice *choice,int *error)
{
 struct ssx3_menu_actor *actor=&o->frontend->actors[o->player];if(!o->initialized||!actor->animation)return 1;
 struct ssx3_animation_runtime *runtime=o->frontend->process->animation;struct ssx3_renderer *r=o->frontend->process->renderer;
 if(!runtime||!runtime->selection||!runtime->mapping||!r||!r->owner||!r->owner->world){*error=EINVAL;return 0;}
 struct ssx3_render_world *world=r->owner->world;uint32_t selected;
 if(ssx3_menu_animation_select(&runtime->selection->catalog,choice->animation,actor->animation_mask,&world->random,&selected)!=SSX3_MENU_ANIMATION_SELECTED){*error=EIO;return 0;}
 actor->selected_animation=selected;if(selected!=0x207u){uint32_t result;if(!ssx3_animation_process_apply(runtime->mapping,actor->animation,choice->animation,selected,0,-1.0f,world->identity_transform,&result)){*error=EIO;return 0;}}return 1;
}
static int open_purchase(struct ssx3_fe_rider_uber *o,unsigned group,unsigned choice,const struct ssx3_game_uber_choice *choices,int *error)
{
 struct ssx3_game_song_profile profile;if(!ssx3_game_services_song_profile(o->frontend->process->services,o->player,(unsigned)o->character,&profile,error))return 0;
 const char *name=ssx3_game_services_uber_name(choices[choice].name);if(!name){*error=ENODATA;return 0;}
 const struct ssx3_fe_buy_content content={name,"kT_OVRCMNUbertrick","kT_OVRCMNBuyThisUber",choices[choice].cost,profile.credit,0};
 o->buy_phase=0;o->buy_group=group;o->buy_choice=choice;o->buy_cost=choices[choice].cost;
 return ssx3_fe_buy_open(&o->buy,o->frontend,&o->context.base,o->player,&content,error);
}
static int return_parent(struct ssx3_fe_rider_uber *o,struct ssx3_ui_object *object,int *error)
{
 if(!o->next){if(!ssx3_fe_delegate_create_back(o->frontend,&o->context.base,object?object->command:0,&o->next,error))return 0;}
 if(o->next&&!o->next->registered){enum ssx3_ui_engine_status st=ssx3_ui_engine_register_primary(o->context.base.engine,o->next);
  if(st!=SSX3_UI_ENGINE_OK){*error=o->context.base.engine->native_error?o->context.base.engine->native_error:EINVAL;return 0;}}
 return 1;
}
static int query(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{
 (void)index;if(!answer||!error)return 0;*error=0;struct ssx3_fe_rider_uber *o=(void *)base;
 *answer=(o->trick&&v==&o->trick->group.object)?(code==9?0x100:0x101):((code==8||code==9)?0x100:0x101);return 1;
}
static int pair_query(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,uint32_t *answer,int *error)
{(void)base;(void)v;(void)code;if(!answer||!error)return 0;*error=0;*answer=0x101;return 1;}
static int notice(struct ssx3_ui_context *base,struct ssx3_ui_object *v,uint32_t code,int *error)
{
 if(!error)return 0;*error=0;if(!v)return 1;struct ssx3_fe_rider_uber *o=(void *)base;struct ssx3_menu_actor *actor=&o->frontend->actors[o->player];
 if(code==1){actor->alternate_palette=1;
  if(o->main&&v->parent==&o->main->group.object){if(!o->trick||v->command==UINT32_MAX){details_visible(o,0);return key(find(o,"helptext_choose"),"kT_FEHELPAcceptTrick",error);}
   details_visible(o,1);if(!refresh_all(o,error))return 0;return key(find(o,"helptext_choose"),"kT_66HELPChooseCat",error);}
  if(o->trick&&v->parent==&o->trick->group.object)return cost_help(o,error);return 1;}
 if(code==2){actor->alternate_palette=0;return 1;}
 if(code==5&&o->main&&v->parent==&o->main->group.object){
  if(v->command==UINT32_MAX)return return_parent(o,v,error);if(!o->trick){*error=EINVAL;return 0;}
  if(!ssx3_ui_menu_set_active(o->main,0,error)||!ssx3_ui_menu_select_index(o->trick,0,error)||!ssx3_ui_menu_set_active(o->trick,1,error))return 0;
  visible(o,"hilite right",1);visible(o,"hilite left",0);visible(o,"helptext_choose",0);visible(o,"helptext_custom",1);purchase_visible(o,1);o->submenu=1;return 1;}
 if(code==5&&o->trick&&v->parent==&o->trick->group.object){
  unsigned group,choice;const struct ssx3_game_uber_choice *choices;struct ssx3_character_option *option;if(!current(o,&group,&choice,&choices,&option,error))return 0;
  uint16_t bit=(uint16_t)(UINT32_C(1)<<(choice&31));
  if((option->unlocked&bit)&&!(option->available&bit)){option->selected=(uint8_t)choice;if(!ssx3_game_services_uber_commit(o->frontend->process->services,error))return 0;return refresh_all(o,error);}
  if(o->frontend->process->process_context->game_mode.selection.session)return play_error(o,error);
  if(option->available&bit){struct ssx3_game_song_profile profile;if(!ssx3_game_services_song_profile(o->frontend->process->services,o->player,(unsigned)o->character,&profile,error))return 0;
   if(profile.credit<(int32_t)choices[choice].cost)return play_error(o,error);return open_purchase(o,group,choice,choices,error);}return 1;}
 if(code==6){if(o->trick&&v->parent==&o->trick->group.object){if(!o->main){*error=EINVAL;return 0;}
   if(!ssx3_ui_menu_set_active(o->main,1,error)||!ssx3_ui_menu_set_active(o->trick,0,error))return 0;
   if(o->trick->selected){static const float black[4]={1.0f,0.0f,0.0f,0.0f};ssx3_ui_node_set_color(o->trick->selected,black);}
   if(!ssx3_ui_menu_select_index(o->trick,0xff,error))return 0;
   visible(o,"hilite right",0);visible(o,"hilite left",1);visible(o,"helptext_choose",1);visible(o,"helptext_custom",0);purchase_visible(o,0);o->submenu=0;return 1;}
  return return_parent(o,v,error);}
 if(code==7&&o->trick&&v->parent==&o->trick->group.object){unsigned group,choice;const struct ssx3_game_uber_choice *choices;struct ssx3_character_option *option;
  if(!current(o,&group,&choice,&choices,&option,error))return 0;return preview(o,&choices[choice],error);}
 return 1;
}
static int parent_notify(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *error)
{(void)base;(void)child;(void)event;if(!error)return 0;*error=0;return 1;}
static int parent_operation(struct ssx3_ui_context *base,struct ssx3_ui_context *child,uint32_t event,int *complete,int *error)
{
 if(!complete||!error)return 0;*complete=0;*error=0;struct ssx3_fe_rider_uber *o=(void *)base;
 if(event!=22){*complete=1;return 1;}
 if(!o->buy||child!=ssx3_fe_buy_ui(o->buy)||!ssx3_fe_buy_accepted(o->buy)){if(!refresh_all(o,error))return 0;*complete=1;return 1;}
 if(!o->buy_phase){unsigned group,choice;const struct ssx3_game_uber_choice *choices;struct ssx3_character_option *option;
  if(!current(o,&group,&choice,&choices,&option,error))return 0;o->buy_group=group;o->buy_choice=choice;int32_t remaining;
  if(!ssx3_game_services_uber_purchase(o->frontend->process->services,o->player,(unsigned)o->character,group,choice,o->buy_cost,&remaining,error))return 0;o->buy_phase=1;}
 if(o->buy_phase==1){unsigned group,choice;const struct ssx3_game_uber_choice *choices;struct ssx3_character_option *option;
  if(!current(o,&group,&choice,&choices,&option,error))return 0;option->selected=(uint8_t)choice;if(!ssx3_game_services_uber_commit(o->frontend->process->services,error))return 0;o->buy_phase=2;}
 if(o->buy_phase==2){if(!key(find(o,"helptext_custom"),"kT_66HELPCustomUber",error)||!cost_help(o,error))return 0;o->buy_phase=3;}
 if(o->buy_phase==3){if(!refresh_all(o,error))return 0;o->buy_phase=4;}
 *complete=1;return 1;
}
static int input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *base)
{
 struct ssx3_fe_rider_uber *o=(void *)base;struct ssx3_native_first_state_process *p=o->frontend->process;int error=0;int32_t controller=-1;
 if(!ssx3_fe_uber_update_pose(o->frontend,o->player,&o->initialized,&error))goto fail;*p->selected_cursor=-1;
 if(!ssx3_game_services_active_controller(p->services,o->player,&controller,&error))goto fail;
 if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto fail;}
  if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
 if(!ssx3_native_ui_input_fe_update(input,base)){error=base->engine->native_error?base->engine->native_error:EIO;goto fail;}return 1;
fail:if(!base->engine->native_error)base->engine->native_error=error?error:EIO;return 0;
}
static void draw(struct ssx3_ui_context *base,struct ssx3_renderer *renderer,struct ssx3_command_banks *banks)
{struct ssx3_fe_rider_uber *o=(void *)base;ssx3_fe_ui_context_draw_screens(base,renderer,banks);int32_t controller=*o->frontend->process->selected_cursor;
 if(controller!=-1){int error=0;if(controller<0||controller>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,renderer,banks,1u<<(unsigned)controller,&error))if(!base->engine->native_error)base->engine->native_error=error?error:EIO;}}
static int command(struct ssx3_ui_context *base,struct ssx3_ui_screen *screen,uint32_t v)
{(void)base;(void)screen;(void)v;return 0;}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,
 .close_screens=close_screens,.parent_notify=parent_notify,.parent_notify_operation=parent_operation,.update_input=input,.draw=draw,.handle_command=command,
 .configure_node=configure,.menu_query=query,.menu_notify=notice,.pair_query=pair_query};
