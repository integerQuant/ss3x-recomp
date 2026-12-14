#include "gameplay/hud/notice.h"
#include "gameplay/hud/draw.h"
#include "frontend/ui/first_state_context.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/textures.h"
#include "frontend/ui/fonts.h"
#include "rendering/fonts/font_resource.h"
#include "rendering/fonts/font_measure.h"
#include "rendering/commands/strip_producer.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "rendering/textures/texture_table.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "services/modes/game_mode.h"
#include "frontend/menus/rules.h"
#include "gameplay/views/layout.h"
#include "gameplay/session/ordering.h"
#include "services/game/game_music.h"
#include "audio/music/context.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services_data.h"
#include "gameplay/metrics/metrics.h"
#include "grid/world/course_progress.h"
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
static int event(struct ssx3_ui_context *base,uint32_t number,uint32_t argument,int32_t *result,int *error)
{
 (void)argument;struct ssx3_hud_notice *h=(void *)base;if(!h||!result||!error)return 0;
 *error=0;*result=0;
 switch(number){
 case 0:h->inhibited=1;return 1;
 case 1:h->inhibited=0;return 1;
 case 2:h->inhibit_depth=0;return 1;
 case 3:{uint32_t bits;memcpy(&bits,&h->inhibit_depth,4);++bits;memcpy(&h->inhibit_depth,&bits,4);return 1;}
 case 4:if(h->inhibit_depth>0)--h->inhibit_depth;return 1;
 case 5:{
  h->hud_flags&=UINT32_C(0xfffeffff);
  if(!h->audio||!*h->audio||!(*h->audio)->music){*error=ENODATA;return 0;}
  const struct ssx3_native_music_context *music=(*h->audio)->music;
  const char *title=NULL;
  if(music->current_song>=0){
   if(music->current_song>=64){*error=ERANGE;return 0;}
   title=music->entries[music->current_song].title;
  }
  uint32_t id=UINT32_C(0xf0000000);
  if(title&&*title){h->hud_flags|=UINT32_C(0x10000);id=ssx3_ui_name_id(title);}
  if((h->hud_flags&UINT32_C(0x10000))&&id==(uint32_t)h->source_3b4)return 1;
  h->source_194=h->source_198=h->source_3a4=h->source_3a8=0;
  h->source_190=-1.0f;h->source_3b4=(int32_t)id;return 1;
 }
 case 6:h->source_3c0=0.0f;h->source_3c8=0;h->source_3c4=8;return 1;
 case 7:h->hud_flags&=UINT32_C(0xffbdc3ff);h->source_3c0=0.0f;h->source_a44=0;
  h->source_944[0]=0;h->source_3c4=80;h->source_18c=-1;return 1;
 case 8:h->notice_active=1;h->elapsed=0.0f;return 1;
 case 9:h->notice_active=0;h->elapsed=h->phase=0.0f;return 1;
 case 10:case 11:return 1;
 case 13:h->hud_flags&=UINT32_C(0xfffdffff);h->source_a44=0.0f;h->source_944[0]=0;h->text_ready[0]=1;return 1;
 case 15:h->hud_flags&=UINT32_C(0xfffbffff);h->source_a48[0]=0;h->text_ready[1]=1;return 1;
 default:if(number>15)return 1;*error=ENOTSUP;return 0;
 }
}
/* A70B0 vtable +28 is the original 73590 bare return; +10 is
 * 1A81A0, the inherited close-screens operation. The incomplete frame and
 * draw callbacks remain unadmitted. */
static void hud_deactivate(struct ssx3_ui_context *context,int requested)
{(void)context;(void)requested;}
static int hud_frame_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *context)
{
 (void)input;struct ssx3_hud_notice *h=(void *)context;
 int e=ssx3_hud_notice_frame(h);
 if(e){if(context->engine&&!context->engine->native_error)context->engine->native_error=e;return 0;}
 return 1;
}
static int hud_text_event(struct ssx3_ui_context *base,uint32_t number,
 const uint16_t *text,size_t units,int32_t *result,int *error)
{
 if(!base||!result||!error)return 0;*result=0;
 *error=ssx3_hud_notice_text_event((void *)base,number,text,units);
 return *error==0;
}
static const struct ssx3_ui_context_ops hud_ops={
 .deactivate=hud_deactivate,.close_screens=ssx3_ui_context_close_screens_callback,.update_input=hud_frame_input,
 .draw=ssx3_hud_notice_draw_callback,.context_event=event,.context_text_event=hud_text_event};
void ssx3_hud_notice_process_construct(struct ssx3_hud_notice_process *p)
{p->screen_selection=0;p->screen_selection_flag=0;p->pause_menu_index=0;p->choice_from_pause=0;
 const float pause_colors[4][4]={{1.0f,0x1.4cccccp-1f,0x1.4cccccp-1f,0x1.4cccccp-1f},{1,1,1,1},{1,0x1.333334p-2f,0x1.333334p-2f,0x1.333334p-2f},{1,0,0,0}};memcpy(p->pause_colors,pause_colors,sizeof pause_colors);ssx3_course_hud_shared_construct(&p->course);p->duration=5.0f;p->phase_period=1.0f;p->source_2fb9f8=1.0f;p->source_2fbb7c=0x1.3ffc42p+2f;
 static const float stars[5][4]={
  {1,1,0x1.999956p-1f,0},{1,0x1.eafff4p-1f,0x1.3a8fe2p-1f,0},
  {1,0x1.db6652p-1f,0x1.5c24c4p-2f,0},{1,0x1.bf65fep-1f,0x1.fe99eap-3f,0x1.1fff7ap-6f},
  {1,0x1.919978p-1f,0x1.f66624p-5f,0x1.4332fp-5f}};
 memcpy(p->star_colors,stars,sizeof stars);p->source_2fb9cc=2.0f;
 p->source_2fba54=0x1.33454ep-3f;p->source_2fba58=0x1.3338f2p-2f;
 p->source_2fba5c=0x1.332988p-2f;p->source_2fba60=0x1.0004d4p-1f;
 p->bailout_color[0]=p->bailout_color[1]=1.0f;p->bailout_color[2]=p->bailout_color[3]=0.0f;
 p->bailout_inset_initialized=0;p->uber_glyphs="UBERSUPER";
 p->aaa_text_color[0]=p->aaa_text_color[1]=p->aaa_text_color[2]=p->aaa_text_color[3]=1.0f;p->source_2fbb9c=0x1.e8571p+0f;
 p->source_2fba3c=0x1.9985acp-3f;p->source_2fba40=0x1.c2836p-2f;
 p->course_notice_color[0]=p->course_notice_color[2]=1.0f;p->course_notice_color[1]=0x1.500044p-2f;p->course_notice_color[3]=0x1.6a6656p-2f;
 p->source_2fba10=0x1.5cc41ep+0f;p->source_2fba14=0x1.1f14dcp+0f;p->source_2fba18=0x1.c01aeep+3f;
 p->source_2fb954=0x1.99999ap-3f;p->source_2fb8a0=0x1.94aae6p+0f;p->source_2fb8a4=0x1.07988cp+0f;
 p->source_2fb8a8=0x1.f2aa6ep+1f;p->source_2fb8ac=0x1.2fef48p+0f;
 p->source_2fb8b4=0x1.100402p+4f;p->source_2fb8b8=0x1.0a9a78p-2f;p->source_2fb8bc=0x1.fffc2ap-2f;
 p->clock_color[0]=p->clock_color[1]=1.0f;p->clock_color[2]=p->clock_color[3]=0.0f;
 p->score_color[0]=p->score_color[2]=1.0f;p->score_color[1]=0x1.4f32bep-2f;p->score_color[3]=0x1.6a6612p-2f;
 p->combo_color[0]=p->combo_color[2]=1.0f;p->combo_color[1]=p->combo_color[3]=0.0f;p->source_2fb9e4=0x1.333334p-3f;
 p->source_2fb9d4=p->source_2fb9d8=p->source_2fb9dc=0x1.99999ap-3f;
 p->source_2fb9fc=0x1.333334p-1f;p->source_2fba00=p->source_2fba04=0x1.99999ap-2f;
 p->source_2fba08=0x1.99999ap-4f;p->source_2fba0c=0x1.333334p-1f;
 p->source_2fba88=8.0f;p->source_2fba8c=0x1.99999ap-3f;p->source_2fbc14=2.0f;
 p->source_2fb878=0x1.98daecp-3f;p->source_2fb87c=0.5f;p->source_2fb88c=0x1.cf67a2p+0f;p->source_2fb890=0.5f;p->source_2fb894=1.0f;
 p->source_2fb880=0x1.cbf6fcp-4f;p->source_2fb884=0x1.42898ep-1f;p->source_2fb888=0x1.3e9ebep+0f;
 p->source_2fb898=0x1.e17a66p-1f;p->source_2fb89c=0x1.eb1208p-6f;
 p->source_2fba74=1.0f;p->source_2fb8c4=0x1.843f74p-3f;p->source_2fb9d0=0x1.99999ap-1f;p->source_2fbae0=1.0f;
 static const float colors[4][4]={
  {1,1,0x1.9864aap-1f,0},{1,0x1.d83362p-1f,0x1.5e0008p-2f,0},
  {1,0x1.91cc96p-1f,0x1.f00044p-5f,0x1.4cccccp-5f},{1,0x1.99999ap-1f,0x1.ccccccp-2f,1}};
 memcpy(p->effect_colors,colors,sizeof colors);
 static const float meter_colors[4][4]={
  {1,1,1,1},{1,1,0x1.98ffb8p-1f,0},
  {0x1.fa3316p-1f,0x1.d89a02p-1f,0x1.5f5a1p-2f,0},
  {1,0x1.90ccbcp-1f,0x1.f99a2p-5f,0x1.4666ecp-5f}};
 memcpy(p->meter_effect_colors,meter_colors,sizeof meter_colors);
 static const float opponent[3][4]={
  {1,0x1.4cac4cp-2f,1,0x1.6944aap-2f},{1,1,0x1.9870dap-1f,0},
  {1,0x1.90d21cp-1f,0x1.f709b8p-5f,0x1.53aa36p-5f}};
 memcpy(p->opponent_colors,opponent,sizeof opponent);
 p->score_list_highlight[0]=p->score_list_highlight[1]=1.0f;p->score_list_highlight[2]=p->score_list_highlight[3]=0.0f;
 p->source_339884=0.0f;p->source_2fba2c=0.5f;p->source_2fba30=1.0f;p->source_2fba34=0x1.997e1ep+0f;p->source_2fba38=0x1.0bfd1ep+6f;
 static const float event_colors[3][4]={{1,0x1.4c397ap-2f,1,0},{1,1,0,0},{1,1,1,1}};
 memcpy(p->event_marker_colors,event_colors,sizeof event_colors);p->event_marker_initialized=0;p->source_2fbbd0=0x1.8d5ec2p-1f;
 p->timed_color[0]=p->timed_color[1]=p->timed_color[2]=p->timed_color[3]=1.0f;p->source_2fbb80=0.5f;p->source_2fbb84=0x1.99999ap-4f;p->source_2fbb88=0x1.00082ap+0f;
 p->combo_overlay_color[0]=p->combo_overlay_color[2]=1.0f;p->combo_overlay_color[1]=p->combo_overlay_color[3]=0.5f;
 p->source_2fbb20=0x1.99999ap-3f;p->source_2fbb24=p->source_2fbb38=0x1.333334p-2f;p->source_2fbb3c=0x1.333334p-1f;
 p->combo_alt_color[0]=p->combo_alt_color[1]=1.0f;p->combo_alt_color[2]=0x1.f3b646p-5f;p->combo_alt_color[3]=0x1.3f7ceep-5f;p->source_339880=0.0f;
 p->source_2fb9e0=0x1.a83f4ap-3f;
 p->goal_color[0]=p->goal_color[2]=1.0f;p->goal_color[1]=0x1.f99956p-2f;p->goal_color[3]=0x1.f799a2p-2f;p->source_2fbae4=0x1.99999ap-3f;
 p->source_2fb8b0=0x1.b33334p+1f;p->source_2fb8c0=0x1.333428p+0f;
 p->effect_three_color[0]=p->effect_three_color[2]=1.0f;p->effect_three_color[1]=p->effect_three_color[3]=0.5f;
 p->source_2fbaf8=0x1.99999ap-3f;p->source_339870=0.0f;p->source_2fbc2c=-16.0f;p->source_2fbc30=-4.0f;p->source_2fbc34=-1.0f;p->source_2fbc38=2.0f;p->source_2fbc3c=0x1.333334p+1f;
 p->effect_two_color[0]=p->effect_two_color[2]=1.0f;p->effect_two_color[1]=p->effect_two_color[3]=0.5f;p->source_2fbb0c=0x1.99999ap-3f;
 p->source_2fb948=0x1.99a37ap-2f;p->source_2fb94c=0x1.9993a8p-1f;p->source_2fb950=0x1.998fbcp-4f;
 p->source_2fba98=300.0f;p->source_2fba9c=0x1.7ffbc6p+1f;
 p->source_2fbaa0=20.0f;p->source_2fbaa4=0x1.c0134ep+3f;p->source_2fbaa8=0x1.4ffb4p+4f;
 p->source_2fbadc=0x1.80024p-1f;p->station_name="EA RADIO BIG";
 const float a[4]={1,1,1,1},b[4]={1,0x1.b9001ep-1f,0x1.8665ep-2f,0};
 memcpy(p->color_first,a,sizeof a);memcpy(p->color_second,b,sizeof b);
 static const float music[3][4]={{1,0,0,0},{1,1,1,1},{1,0,0,0}};
 static const float background[4]={0x1.66c2fp-1f,0,0,0};
 memcpy(p->music_colors,music,sizeof music);memcpy(p->text_background,background,sizeof background);
 p->source_2fba90=30;p->source_2fba94=30;p->source_2fbb68=5;
 p->text_scale[0]=p->text_scale[1]=p->skip_scale[0]=p->skip_scale[1]=0x1.666666p-1f;
 /* Original process constructor 222450, 339B90..339CD0. */
 static const char *const labels[9]={"a","x","b","y","l1","r1","skip","g","i"};
 static const char *const names[9]={"xbbt_a","xbbt_x","xbbt_b","xbbt_y","xbtr_L","xbtr_R","xbbt_a","Left Trigger","Left Trigger span"};
 static const float widths[9]={20,20,20,20,23,22,20,23,23};
 static const float heights[9]={20,20,20,20,28,28,20,28,28};
 for(unsigned i=0;i<9;i++){
  struct ssx3_hud_button_asset *b=&p->buttons[i];
  b->label_id=ssx3_ui_name_id(labels[i]);b->texture_id=ssx3_ui_name_id(names[i]);
  b->texture_selector=0;b->width=widths[i];b->height=heights[i];
  memset(b->coordinate,0,sizeof b->coordinate);
 }
}
static int destroy_allocation(struct ssx3_ui_context_owner *base,struct ssx3_ui_context *context)
{
 struct ssx3_hud_notice_owner *owner=(void *)base;
 if(!owner||!owner->hud||context!=&owner->hud->context||context->registered)return 0;
 return ssx3_hud_notice_destroy(&owner->hud)==0;
}
int ssx3_hud_notice_construct(struct ssx3_hud_notice_owner *owner,struct ssx3_ui_engine *engine,struct ssx3_hud_notice_process *p)
{
 if(!owner||owner->hud||!engine||!p)return EINVAL;
 struct ssx3_hud_notice *h=calloc(1,sizeof *h);if(!h)return ENOMEM;
 /* 1A84B0 base has the same common fields as this native base constructor. */
 struct ssx3_fe_ui_context *base=(void *)&h->context;ssx3_fe_ui_context_construct(base,engine);
 h->context.ops=&hud_ops;h->process=p;h->owner=owner;
 h->context.allocation_owner=&owner->context_owner;h->context.destroy_allocation=destroy_allocation;
 h->source_474=-1;h->source_478=h->source_47c=h->source_488=h->source_48c=1.0f;
 for(unsigned i=0;i<2;i++){
  int e=ssx3_course_hud_construct(&h->course[i],&p->course);
  if(e){while(h->course_constructed){--h->course_constructed;(void)ssx3_course_hud_destroy(&p->course);}free(h);return e;}
  ++h->course_constructed;
 }
 owner->hud=h;return 0;
}
void ssx3_hud_notice_activation_identity(struct ssx3_hud_notice *h)
{h->context.identity=(int32_t)ssx3_ui_name_id("hud");}
void ssx3_hud_notice_activation_flags(struct ssx3_hud_notice *h)
{
 h->source_3d0=h->source_3c0=h->source_190=h->source_c94=-1.0f;
 h->source_3c4=80;h->source_3c8=0;h->source_3b4=(int32_t)UINT32_C(0xf0000000);
 h->source_194=h->source_198=h->source_3a4=h->source_3a8=h->source_a44=0;
 h->hud_flags=0;h->configuration=NULL;h->text_ready[0]=h->text_ready[1]=0;
 for(unsigned i=0;i<2;i++){
  struct ssx3_hud_view_activation *v=&h->view_activation[i];
  h->player_slot_index[i]=h->player_view_id[i]=-1;v->source_44=-1;
  v->source_48=1.0f;v->source_4c=-1.0f;
  for(unsigned j=0;j<4;j++)v->source_54[j]=1.0f;
  v->source_64=-1.0f;v->source_68=0.5f;v->source_6c=-1;v->source_70=-1.0f;
  v->source_74=0;v->source_78=-1.0f;v->source_7c=v->source_80=v->source_84=v->source_88=0;
 }
}
void ssx3_hud_notice_activation_initialize(struct ssx3_hud_notice *h)
{h->notice_active=0;h->phase=0.0f;h->elapsed=0.0f;for(unsigned i=0;i<3;i++)h->score_lines[i].player=-1;}
int ssx3_hud_notice_bind_course(struct ssx3_hud_notice *h,unsigned index,const float viewport[4])
{
 if(!h||index>=h->course_constructed||!viewport||!h->context.engine||!h->context.engine->textures||!h->context.engine->fonts)return EINVAL;
 return ssx3_course_hud_bind(&h->course[index],&h->process->course,h->context.engine->textures,h->context.engine->fonts,viewport);
}
int ssx3_hud_notice_bind_course_layouts(struct ssx3_hud_notice *h)
{
 if(!h)return EINVAL;
 /* 28B500 single-view center (60,230), 80x240. 28C040 split-view
  * anchor (320,440), 80x320; second A87D0 call mirrors the X anchor. */
 const float single[4]={20,110,80,240};
 const float split_first[4]={240,120,80,320};
 const float split_second[4]={320,120,80,320};
 const float *first=h->active_view_count==1?single:split_first;
 const float *second=h->active_view_count==1?single:split_second;
 int e=ssx3_hud_notice_bind_course(h,0,first);if(e)return e;
 return ssx3_hud_notice_bind_course(h,1,second);
}
static const struct ssx3_ui_texture_element *asset(struct ssx3_hud_notice *h,const char *name)
{
 const struct ssx3_ui_textures *t=h->context.engine->textures;uint32_t id=ssx3_ui_name_id(name);
 for(size_t i=0;i<t->element_count;i++)if(t->elements[i].identifier==id)return &t->elements[i];
 return NULL;
}
static struct ssx3_native_font_resource *font(struct ssx3_hud_notice *h,const char *name)
{
 const struct ssx3_ui_fonts *f=h->context.engine->fonts;uint32_t id=ssx3_ui_name_id(name);
 for(unsigned i=0;i<f->count;i++)if(f->entries[i].name==id)return f->entries[i].font;
 return NULL;
}
int ssx3_hud_notice_bind_players(struct ssx3_hud_notice *h,const struct ssx3_player_manager *m)
{
 if(!h||!m||m->human_count<0||m->human_count>2)return EINVAL;
 h->active_view_count=0;
 for(int32_t i=0;i<m->human_count;i++){
  const struct ssx3_player *p=m->humans[i];if(!p)return ENODATA;
  if(!p->animation_events_enabled)continue;
  if(h->active_view_count>=2)return ERANGE;
  unsigned j=h->active_view_count++;
  h->player_slot_index[j]=i;h->player_view_id[j]=p->selection_index;
 }
 return 0;
}
int ssx3_hud_notice_bind_button_assets(struct ssx3_hud_notice *h)
{
 if(!h||!h->context.engine||!h->context.engine->textures)return EINVAL;
 const struct ssx3_ui_textures *t=h->context.engine->textures;
 for(unsigned j=0;j<9;j++){
  struct ssx3_hud_button_asset *b=&h->process->buttons[j];
  const struct ssx3_ui_texture_element *e=NULL;
  for(size_t i=0;i<t->element_count;i++)if(t->elements[i].identifier==b->texture_id){e=&t->elements[i];break;}
  /* Source dereferences a lookup miss; do not fabricate a descriptor. */
  if(!e)return ENODATA;
  b->texture_selector=e->texture_selector;
  b->coordinate[0]=e->coordinate[1];b->coordinate[1]=e->coordinate[0];
  b->coordinate[2]=e->coordinate[2];b->coordinate[3]=e->coordinate[3];
 }
 return 0;
}
int ssx3_hud_notice_bind_fonts_and_first_assets(struct ssx3_hud_notice *h)
{
 if(!h||!h->context.engine||!h->context.engine->textures||!h->context.engine->fonts)return EINVAL;
 h->fe_font=font(h,"fefont");h->hud_font=font(h,"hudfont");
 h->number_slots[3]=asset(h,"nm3w");h->number_slots[2]=asset(h,"nm2w");
 h->number_slots[1]=asset(h,"nm1w");h->number_slots[0]=asset(h,"go");
 h->number_slots[15]=asset(h,"switch");return 0;
}
int ssx3_hud_notice_bind_remaining_assets(struct ssx3_hud_notice *h)
{
 if(!h||!h->context.engine||!h->context.engine->textures)return EINVAL;
 static const char *const names[11]={"nm1w","nm2w","nm3w","nm4w","nm5w","nm6w","st_w","nd_w","rd_w","th_w","slash"};
 for(unsigned i=0;i<11;i++)h->number_slots[4+i]=asset(h,names[i]);
 return 0;
}
void ssx3_hud_notice_initialize_meter_geometry(struct ssx3_hud_notice *h)
{
 /* 28AE40 and 28B980 both specify height 242; cap 54, segment 23.
  * The original rounded segment count is 8 for both authored templates.
  * 28B548 and 28C088 specify height 12, selecting the one-piece paths. */
 h->source_540=8;h->source_53c=ssx3_native_original_div_f32(242.0f,238.0f);
 h->source_548=8;h->source_544=ssx3_native_original_div_f32(242.0f,238.0f);
 h->source_550=1;h->source_54c=1.0f;
 h->source_558=1;h->source_554=1.0f;
}
int ssx3_hud_notice_measure_text(struct ssx3_hud_notice *h,uint32_t flags)
{
 if(!h||!h->hud_font||!h->hud_font->constructed)return ENODATA;
 unsigned unit=(flags>>22)&7u;
 if(unit<4)h->source_430=(unit&1u)?"'":":";
 if(!h->source_430)return ENODATA;
 uint16_t sep[2]={(uint8_t)h->source_430[0],0};
 static const uint16_t zeroes[]={ '0','0',0 },dash[]={ '-',0 },ones[]={ '1','1',0 };
 const struct ssx3_native_font_instance *font=&h->hud_font->style;
 h->source_16c=ssx3_native_font_measure16(font,1,1,sep,NULL,0);
 h->source_170=ssx3_native_font_measure16(font,1,1,zeroes,NULL,0);
 h->source_174=ssx3_native_font_measure16(font,1,1,dash,NULL,0);
 float width=ssx3_native_font_measure16(font,1,1,ones,NULL,0);
 h->source_178=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
  ssx3_native_pc24_sub_extended(h->source_170,width),0.25f));
 h->source_17c=h->source_180=h->source_184=h->source_188=0;h->source_18c=-1;
 return 0;
}
int ssx3_hud_notice_bind_effect_dimensions(struct ssx3_hud_notice *h,struct ssx3_renderer *r)
{
 if(!h||!r||!r->effect_assets)return EINVAL;
 /* 1B3480 owns this selector table, 146570 populates it, and original
  * renderer virtuals 1D28E0/1D28F0 read the corresponding texture entry. */
 int32_t selector=r->effect_assets->selectors[0];h->source_474=selector;h->source_490=(int32_t)UINT32_C(0xdeeddeed);
 if(selector<0||selector>=2048||!r->textures.entry[selector])return ENODATA;
 const struct ssx3_game_texture *t=r->textures.entry[selector];
 h->source_478=ssx3_native_original_u32_f32(t->width);
 h->source_47c=ssx3_native_original_u32_f32(t->height);return 0;
}
int ssx3_hud_notice_bind_meter_assets(struct ssx3_hud_notice *h)
{
 if(!h||!h->context.engine||!h->context.engine->textures)return EINVAL;
 /* 222360 initialized table; AC74A..AC7AA lookup in source order. */
 static const char *const names[15]={
 "Empty Coil Top","Empty Coil Mid Stacker","Empty Coil Bottom",
 "Empty Stem BG Top","Empty Stem BG Mid Stacker","Empty Stem BG Bottom",
 "White Coil Top","White Coil Mid Stacker","White Coil Bottom",
 "White Stem BG Top","White Stem BG Mid Stacker","White Stem BG Bottom",
 "White Stem Fill Top","White Stem Fill Mid Stacker","White Stem Fill Bottom"};
 for(unsigned i=0;i<15;i++)h->meter_slots[i]=asset(h,names[i]);
 h->sphere=asset(h,"Sphere");return 0;
}
int ssx3_hud_notice_bind_trigger_override(struct ssx3_hud_notice *h,uint32_t flags)
{
 if(!h||!h->context.engine||!h->context.engine->textures)return EINVAL;
 unsigned mode=flags&UINT32_C(0x01c00000);
 if(mode==UINT32_C(0x00400000))h->texture_slots[19]=asset(h,"Left Trigger");
 else if(mode==UINT32_C(0x00c00000))h->texture_slots[19]=asset(h,"Left Trigger span");
 return 0;
}
int ssx3_hud_notice_bind_texture_slots(struct ssx3_hud_notice *h)
{
 if(!h||!h->context.engine||!h->context.engine->textures)return EINVAL;
 /* Original initializer 2221D0 and AC506 lookup loop, in slot order. */
 static const char *const names[26]={
  "ubercharbkgd","knkd","timeup","ptstar","mail_icon","collectibles_icon",
  "ckpt","tmbo","fini","cc_bg","cc_25","cc_50","cc_75","cc_100",
  "bigc","bigcCIRC","Wipeout Bar Cap","Wipeout Bar Mid","xbbt_x","xbtr_L",
  "chyronleft","chyron","chyronright","stylebonus","monster trick","Off Limits"};
 const struct ssx3_ui_textures *t=h->context.engine->textures;
 for(size_t j=0;j<26;j++){
  uint32_t id=ssx3_ui_name_id(names[j]);h->texture_slots[j]=NULL;
  for(size_t i=0;i<t->element_count;i++)if(t->elements[i].identifier==id){h->texture_slots[j]=&t->elements[i];break;}
 }
 return 0;
}
int ssx3_hud_notice_activate(struct ssx3_hud_notice *h,struct ssx3_player_manager *players,
 struct ssx3_renderer *r,struct ssx3_game_services_owner *services,const struct ssx3_game_configuration *config,struct ssx3_game_random *rng)
{
 if(!h||!players||!r||!services||!config||!rng||!h->context.engine||!h->context.engine->locale)return EINVAL;
 ssx3_hud_notice_activation_identity(h);
 int e=ssx3_hud_notice_bind_button_assets(h);if(e)return e;
 ssx3_hud_notice_activation_flags(h);h->configuration=config;ssx3_hud_notice_activation_initialize(h);
 e=ssx3_hud_notice_bind_players(h,players);if(e)return e;
 e=ssx3_hud_notice_bind_course_layouts(h);if(e)return e;
 /* 4BD20's actual construction includes kind 4's lazy defaults. 4BB70
  * immediately gets that service; its result is discarded. */
 int present=0;int error=ssx3_game_services_kind_access(services,4,&present);
 if(error)return error; /* Source discards present. */
 e=ssx3_hud_notice_bind_fonts_and_first_assets(h);if(e)return e;
 e=ssx3_hud_notice_bind_texture_slots(h);if(e)return e;
 e=ssx3_hud_notice_bind_trigger_override(h,config->current.flags);if(e)return e;
 e=ssx3_hud_notice_bind_effect_dimensions(h,r);if(e)return e;
 e=ssx3_hud_notice_bind_remaining_assets(h);if(e)return e;
 e=ssx3_hud_notice_bind_meter_assets(h);if(e)return e;
 ssx3_hud_notice_initialize_meter_geometry(h);
 e=ssx3_hud_notice_measure_text(h,config->current.flags);if(e)return e;
 return ssx3_hud_notice_initialize_text_objects(h,rng,h->context.engine->locale,config->current.flags);
}
int ssx3_hud_notice_register(struct ssx3_hud_notice *h,struct ssx3_player_manager *players,
 struct ssx3_renderer *r,struct ssx3_game_services_owner *services,const struct ssx3_game_configuration *config,struct ssx3_game_random *rng)
{
 if(!h||!h->context.engine||h->context.registered)return EINVAL;
 /* CD165..CD178, before 1AAA30 sets its own activation flags. */
 h->context.state_flags=(h->context.state_flags&UINT16_C(0xc5ff))|UINT16_C(0x0500);
 h->context.state_flags|=0x60u;
 int e=ssx3_hud_notice_activate(h,players,r,services,config,rng);if(e)return e;
 struct ssx3_ui_engine *engine=h->context.engine;
 h->context.previous=engine->last_context;
 if(engine->last_context)engine->last_context->next=&h->context;else engine->first_context=&h->context;
 engine->last_context=&h->context;h->context.registered=1;return 0;
}
int ssx3_hud_notice_destroy(struct ssx3_hud_notice **out)
{
 if(!out||!*out)return EINVAL;
 struct ssx3_hud_notice *h=*out;
 /* A7130 destroys embedded components in reverse order, then 1A8550 base. */
 while(h->course_constructed){int e=ssx3_course_hud_destroy(&h->process->course);if(e)return e;--h->course_constructed;}
 ssx3_ui_context_close(&h->context);if(h->owner&&h->owner->hud==h)h->owner->hud=NULL;free(h);*out=NULL;return 0;
}
