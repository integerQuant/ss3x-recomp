#include "grid/objects/child3.h"
#include "grid/objects/object.h"
#include "replay/replay_frames.h"
#include "grid/class4/attachments.h"
#include "services/process/game_process_context.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "grid/class4/owner.h"
#include "rendering/geometry/rotated_quad.h"
#include <xmmintrin.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
/* 1DC020/1E5350: +14 list and 37DE30/3C own the new child. */
int ssx3_grid_child3_attach(struct ssx3_grid_class4_attachments **slot,struct ssx3_native_game_process_context *process,struct ssx3_grid_object *object,const struct ssx3_grid_child3_parameters *p)
{
 if(!slot||!process||!object||!p)return EINVAL;
 struct ssx3_grid_particle_child *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 c->source_kind=3;c->process=process;c->object=object;c->icon=p->icon;c->part=p->part;c->size=p->size;c->angular_step=p->angular_step;memcpy(c->color,p->color,sizeof c->color);
 if(!*slot){*slot=calloc(1,sizeof **slot);if(!*slot){free(c);return ENOMEM;}}
 ++process->attachment_count_37de30;++process->icon_count_37de3c;c->next=(*slot)->particles;(*slot)->particles=c;return 0;
}
/* 1E4B20: FILD/F32 then FADD/F32, single reset outside (-360,+360). */
void ssx3_grid_child3_frame(struct ssx3_grid_particle_child *c)
{
 float step=ssx3_native_original_i32_f32(c->angular_step);
 c->angle=ssx3_native_original_add_f32(step,c->angle);
 enum ssx3_numeric_order hi=ssx3_native_original_compare_f32(c->angle,360.0f);
 enum ssx3_numeric_order lo=ssx3_native_original_compare_f32(c->angle,-360.0f);
 if(hi==SSX3_NUM_GREATER||hi==SSX3_NUM_EQUAL||lo==SSX3_NUM_LESS||lo==SSX3_NUM_EQUAL)c->angle=0.0f;
}
/* 1E5150 -> 12B7D0. The point gate performs the two real 1D580
 * projections before constructing the Source raster state and quad. */
int ssx3_grid_child3_draw(struct ssx3_grid_particle_child *c,struct ssx3_renderer *r)
{
 if(!c||!r||!c->object)return EINVAL;
 if(!r->owner||!r->camera_matrix||!r->effect_assets)return ENODATA;
 float matrix[16],view[4],clip[4];int e=ssx3_grid_actor_object_part_transform(c->object,c->part,matrix);if(e)return e;
 ssx3_native_project_vector(view,matrix+12,r->camera_matrix);
 ssx3_native_project_vector(clip,view,r->first_transform);
 __m128 p=_mm_loadu_ps(clip),w=_mm_shuffle_ps(p,p,0xff),input_w=_mm_set1_ps(view[3]);
 __m128 zero=_mm_sub_ps(input_w,input_w);
 unsigned low=(unsigned)_mm_movemask_ps(_mm_cmpnle_ps(_mm_sub_ps(zero,w),p))&7u;
 unsigned high=(unsigned)_mm_movemask_ps(_mm_cmple_ps(w,p));
 if((low|((high&~low)<<3))&0x3fu)return 0;
 if(c->icon<0||c->icon>=SSX3_EFFECT_ASSET_COUNT-37)return ERANGE;
 if(!ssx3_renderer_state_scope_available(r))return ENODATA;
 struct ssx3_render_state *saved=r->current_draw_state;saved[1]=r->globals->default_state;r->current_draw_state=saved+1;
 struct ssx3_render_state *state=r->current_draw_state;
 state->raster|=0x20000u;state->sort_mode&=0xfcffffffu;state->sort_mode&=0xff00001fu;
 state->raster=(state->raster&~0x60u)|0x1cu;state->sort_mode=(state->sort_mode&0x03ffffffu)|0x20000000u;
 state->raster=(state->raster&~0x180000u)|0x40000u;state->raster&=~0x18000u;
 state->raster=(state->raster&0xffff8a7fu)|0xa00u;
 state->texture_id[0]=(int16_t)(uint16_t)r->effect_assets->selectors[37+c->icon];
 float color[4];memcpy(color,c->color,sizeof color);
 float size=ssx3_native_original_mul_f32(c->process->icon_scale_300300,c->size);
 float extent[2]={size,size},uv0[2]={0,0},uv1[2]={1,1};
 struct ssx3_rotated_quad_input in={.center=matrix+12,.extent=extent,.uv0=uv0,.uv1=uv1,.color=color,.count=1};
 if(ssx3_native_original_compare_f32(c->angle,0.0f)==SSX3_NUM_EQUAL)
  ssx3_native_produce_quad(r,&r->owner->commands,&in);
 else {in.angle=ssx3_native_original_mul_f32(c->angle,0x1.1df46ap-6f);
  ssx3_native_produce_rotated_quads(r,&r->owner->commands,&in);
  if(c->icon==1||c->icon==4){in.angle=ssx3_native_original_mul_f32(c->angle,-0x1.1df46ap-6f);ssx3_native_produce_rotated_quads(r,&r->owner->commands,&in);}}
 r->current_draw_state=saved;return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}

static void child3_word(unsigned char *p,uint32_t x)
{p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8);p[2]=(unsigned char)(x>>16);p[3]=(unsigned char)(x>>24);}
static uint32_t child3_read_word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void child3_put(unsigned char *p,const void *v){uint32_t bits;memcpy(&bits,v,4);child3_word(p,bits);}
static void child3_get(const unsigned char *p,void *v){uint32_t bits=child3_read_word(p);memcpy(v,&bits,4);}
int ssx3_grid_child3_replay_write(const struct ssx3_grid_particle_child *c,struct ssx3_replay_frame *f)
{
 if(!c||c->source_kind!=3||!c->object||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[52]={0};child3_word(p,c->object->draw.lighting_subject.handle);
 for(unsigned i=0;i<4;i++)child3_put(p+4+4*i,&c->color[i]);child3_put(p+20,&c->size);child3_put(p+24,&c->icon);
 child3_put(p+28,&c->part);child3_put(p+32,&c->angular_step);child3_put(p+36,&c->angle);return ssx3_replay_frame_write(f,p,sizeof p);
}
int ssx3_grid_child3_replay_restore(struct ssx3_grid_particle_child **out,struct ssx3_native_game_process_context *process,struct ssx3_grid_object *object,struct ssx3_replay_frame *f)
{
 if(!out||*out||!process||!object||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[52];int e=ssx3_replay_frame_read(f,p,sizeof p);if(e)return e;
 if(child3_read_word(p)!=object->draw.lighting_subject.handle)return ENOTSUP;
 struct ssx3_grid_particle_child *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 c->source_kind=3;c->process=process;c->object=object;for(unsigned i=0;i<4;i++)child3_get(p+4+4*i,&c->color[i]);
 child3_get(p+20,&c->size);child3_get(p+24,&c->icon);child3_get(p+28,&c->part);child3_get(p+32,&c->angular_step);child3_get(p+36,&c->angle);
 ++process->attachment_count_37de30;++process->icon_count_37de3c;*out=c;return 0;
}
