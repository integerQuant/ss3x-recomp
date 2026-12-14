#include "player/presentation/board_presentation.h"
#include "physics/board/board_trail.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/animation/owner.h"
#include <errno.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <string.h>
#include <xmmintrin.h>
/* 13B540 computes each source value through x87 PC24 before 212958. */
static uint16_t coordinate(float value,int inverse)
{
 double v=inverse?ssx3_native_pc24_sub_extended(1.0f,value):ssx3_native_pc24_load_extended(value);
 return (uint16_t)ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_extended(v,32767.0f));
}
int ssx3_player_board_trail_store_uv(struct ssx3_player_board_trail *o,uint32_t previous,
 const struct ssx3_player_board_trail_uv *uv)
{
 if(!o||!o->coordinates||!uv||previous>=64)return EINVAL;
 o->coordinates[2][previous][0]=coordinate(uv->left,0);
 o->coordinates[0][previous][0]=coordinate(uv->right,0);
 o->coordinates[3][previous][0]=coordinate(uv->middle,0);
 o->coordinates[4][previous][0]=coordinate(uv->middle,1);
 o->coordinates[1][previous][0]=coordinate(uv->right,1);
 o->coordinates[5][previous][0]=coordinate(uv->left,1);
 return 0;
}
int ssx3_player_board_trail_reset(struct ssx3_player_board_trail *o,
 const struct ssx3_player_board_trail_uv *uv,const float rotation[4],const float zero[4])
{
 if(!o||!o->positions||!o->colors||!o->coordinates||!uv||!rotation||!zero)return EINVAL;
 o->cursor=o->used=0;o->mode=2;o->state_ec=o->state_f8=0;
 o->surface_factor=o->scaled_factor=0.0f;
 o->distance_cooldown=0;
 memcpy(o->last_point,rotation,sizeof o->last_point);memcpy(o->previous,zero,sizeof o->previous);memcpy(o->direction,zero,sizeof o->direction);
 o->gain[0]=o->gain[1]=1.0f;
 for(unsigned i=0;i<64;i++){
  /* The original recomputes each conversion per vertex and in this order. */
  o->coordinates[2][i][0]=coordinate(uv->left,0);
  o->coordinates[0][i][0]=coordinate(uv->right,0);
  o->coordinates[3][i][0]=coordinate(uv->middle,0);
  o->coordinates[4][i][0]=coordinate(uv->middle,1);
  o->coordinates[1][i][0]=coordinate(uv->right,1);
  o->coordinates[5][i][0]=coordinate(uv->left,1);
  for(unsigned j=0;j<6;j++)o->coordinates[j][i][1]=(uint16_t)((i&1u)*32767u);
 }
 return 0;
}
int ssx3_player_board_trail_advance_needed(struct ssx3_player_board_trail *o,
 const float position[4],uint8_t state_a84,uint8_t state_a87,uint8_t state_aac,float alignment)
{
 if(o->distance_cooldown>0){--o->distance_cooldown;return 0;}
 __m128 d=_mm_sub_ps(_mm_loadu_ps(position),_mm_loadu_ps(o->last_point));
 d=_mm_mul_ps(d,d);d=_mm_add_ps(d,_mm_shuffle_ps(d,d,0xb1));
 d=_mm_add_ps(d,_mm_shuffle_ps(d,d,0x4e));
 float distance=_mm_cvtss_f32(_mm_sqrt_ps(d));
 float threshold=state_a84&&!state_a87&&state_aac?30.0f:110.0f;
 if(o->mode!=1){
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(distance,threshold);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED){
   order=ssx3_native_original_compare_f32(alignment,0.999f);
   if(order!=SSX3_NUM_LESS)return 0;
  }
 }else o->distance_cooldown=2;
 memcpy(o->last_point,position,sizeof o->last_point);
 return 1;
}
int ssx3_player_board_trail_should_emit(struct ssx3_player_board_trail *o,
 const struct ssx3_player_board_trail_gate *g,int *emit)
{
 if(!o||!g||!emit||!g->physics_state_e60)return EINVAL;
 *emit=0;
 if(*g->physics_state_e60==2){if(!g->physics_flag_40)return EINVAL;if(*g->physics_flag_40)return 0;}
 else if(*g->physics_state_e60!=0){
  if(!g->state_a84||!g->state_a87||!g->state_aac||!g->state_aad)return EINVAL;
  if(!*g->state_a84||*g->state_a87||!*g->state_aac||!*g->state_aad)return 0;
 }
 if(!g->animation||!g->animation->lists||!g->surface_index)return EINVAL;
 if(g->animation->current[2]==0x16){
  const struct ssx3_menu_animation_node *first=g->animation->lists[2].head;
  if(!first)return ENODATA;
  /* 20D7B0(2) returns the same first node both times; the separately
   * pushed 1 is 24230's event-bit argument, not a node index. */
  if((first->event_active&UINT64_C(1))&&!(first->event_active&UINT64_C(2)))return 0;
 }
 switch(*g->surface_index){
 case 0:case 5:case 6:case 12:if(!g->surface_factor_default)return EINVAL;o->surface_factor=*g->surface_factor_default;break;
 case 1:if(!g->surface_factor_1)return EINVAL;o->surface_factor=*g->surface_factor_1;break;
 case 2:case 13:if(!g->surface_factor_2)return EINVAL;o->surface_factor=*g->surface_factor_2;break;
 case 3:if(!g->surface_factor_3)return EINVAL;o->surface_factor=*g->surface_factor_3;break;
 default:return 0;
 }
 *emit=1;return 0;
}
static void fade_colors(uint32_t colors[6][64],int32_t cursor,int32_t count)
{
 /* FILD; FSTP single; FLD 1; FDIV single; FMUL 255; FSTP single. */
 float denominator=(float)count;
 double step=ssx3_native_pc24_divide_memory(1.0,denominator);
 step=ssx3_native_pc24_mul_extended(step,255.0f);
 float increment=ssx3_native_pc24_store_extended(step),accumulated=0.0f;
 if(count<=0||count==INT32_MAX)return;
 for(int64_t i=1;i<=(int64_t)count;i++){
  accumulated=ssx3_native_original_add_f32(accumulated,increment);
  unsigned at=((uint32_t)cursor+(uint32_t)i)&63u;
  uint32_t color=colors[0][at];
  uint32_t alpha=(color&UINT32_C(0xff000000))?
   ((uint32_t)ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(accumulated))<<24):0;
  color=(color&UINT32_C(0x00ffffff))|alpha;
  for(unsigned lane=0;lane<6;lane++)colors[lane][at]=color;
 }
}
void ssx3_player_board_trail_fade(struct ssx3_player_board_trail *o,int32_t count)
{fade_colors(o->colors,o->cursor,count);}
struct ssx3_player_board_trail_storage {
 atomic_size_t refs;
 float (*positions)[64][3];
 uint32_t (*colors)[64];
 uint16_t (*coordinates)[64][2];
 uint16_t *strip_indices[2],*triangle_indices[4];
};
int ssx3_player_board_trail_storage_matches(const struct ssx3_player_board_trail *o)
{
 if(!o||!o->storage)return 0;
 const struct ssx3_player_board_trail_storage *s=o->storage;
 if(o->positions!=s->positions||o->colors!=s->colors||o->coordinates!=s->coordinates)return 0;
 for(unsigned i=0;i<2;i++)if(o->strip_indices[i]!=s->strip_indices[i])return 0;
 for(unsigned i=0;i<4;i++)if(o->triangle_indices[i]!=s->triangle_indices[i])return 0;
 return 1;
}
int ssx3_player_board_trail_storage_retain(struct ssx3_player_board_trail_storage *s)
{
 if(!s)return 0;
 size_t n=atomic_load_explicit(&s->refs,memory_order_relaxed);
 while(n&&n<SIZE_MAX){
  if(atomic_compare_exchange_weak_explicit(&s->refs,&n,n+1,memory_order_relaxed,memory_order_relaxed))return 1;
 }
 return 0;
}
void ssx3_player_board_trail_storage_release(struct ssx3_player_board_trail_storage *s)
{
 if(!s||atomic_fetch_sub_explicit(&s->refs,1,memory_order_acq_rel)!=1)return;
 free(s->positions);free(s->colors);free(s->coordinates);
 for(unsigned i=0;i<2;i++)free(s->strip_indices[i]);
 for(unsigned i=0;i<4;i++)free(s->triangle_indices[i]);
 free(s);
}
void ssx3_player_board_trail_close(struct ssx3_player_board_trail *o)
{
 if(!o)return;
 struct ssx3_player_board_trail_storage *s=o->storage;
 memset(o,0,sizeof *o);
 ssx3_player_board_trail_storage_release(s);
}
int ssx3_player_board_trail_open(struct ssx3_player_board_trail *o,
 const struct ssx3_player_board_trail_uv *uv,const float rotation[4],const float zero[4])
{
 if(!o||!uv||!rotation||!zero||o->storage||o->positions||o->colors||o->coordinates)return EINVAL;
 struct ssx3_player_board_trail t={0};
 struct ssx3_player_board_trail_storage *s=calloc(1,sizeof *s);if(!s)return ENOMEM;
 atomic_init(&s->refs,1);t.storage=s;
 s->positions=calloc(6,sizeof *s->positions);s->colors=calloc(6,sizeof *s->colors);s->coordinates=calloc(6,sizeof *s->coordinates);
 for(unsigned i=0;i<2;i++)s->strip_indices[i]=malloc(132*sizeof(uint16_t));
 for(unsigned i=0;i<4;i++)s->triangle_indices[i]=malloc((i<2?910:294)*sizeof(uint16_t));
 if(!s->positions||!s->colors||!s->coordinates||!s->strip_indices[0]||!s->strip_indices[1]||!s->triangle_indices[0]||!s->triangle_indices[1]||!s->triangle_indices[2]||!s->triangle_indices[3]){ssx3_player_board_trail_close(&t);return ENOMEM;}
 t.positions=s->positions;t.colors=s->colors;t.coordinates=s->coordinates;
 for(unsigned i=0;i<2;i++)t.strip_indices[i]=s->strip_indices[i];
 for(unsigned i=0;i<4;i++)t.triangle_indices[i]=s->triangle_indices[i];
 memset(t.position_written,1,sizeof t.position_written);
 memset(t.color_bytes_written,15,sizeof t.color_bytes_written);
 for(unsigned i=0;i<48;i++)t.seam_slots[i]=-1;
 int e=ssx3_player_board_trail_reset(&t,uv,rotation,zero);if(e){ssx3_player_board_trail_close(&t);return e;}
 *o=t;return 0;
}

static int build_indices(int32_t cursor,int32_t used,const int16_t seam_slots[48],int32_t limit,
 uint16_t strip[132],uint16_t wide[910],uint16_t seams[294],struct ssx3_player_board_trail_indices *out)
{
 if(cursor<0||cursor>=64||used<2||used>64)return EINVAL;
 int64_t n=(int64_t)used-3,skip=(int64_t)limit+used-67;
 int64_t start=(int64_t)cursor-used+67;
 if(skip>0){n-=skip;start+=skip;}
 start%=64;
 if(start<0||n>63)return ERANGE;
 if(n<0)n=0;
 for(unsigned i=0;i<48;i++)if(seam_slots[i]>=64)return ERANGE;
 unsigned s=(unsigned)start;
 strip[0]=(uint16_t)s;strip[1]=(uint16_t)(s+64);
 for(int64_t i=0;i<n;i++){
  unsigned c=(s+(unsigned)i)&63u,d=(c+1u)&63u;
  strip[2+2*i]=(uint16_t)c;strip[3+2*i]=(uint16_t)(c+64);
  uint16_t a[14]={(uint16_t)(c+128),(uint16_t)(c+128),(uint16_t)(d+128),
   (uint16_t)c,(uint16_t)d,(uint16_t)(c+192),(uint16_t)(d+192),
   (uint16_t)(c+256),(uint16_t)(d+256),(uint16_t)(c+64),(uint16_t)(d+64),
   (uint16_t)(c+320),(uint16_t)(d+320),(uint16_t)(d+320)};
  memcpy(wide+14*i,a,sizeof a);
 }
 unsigned count=0;
 for(unsigned i=0;i<49;i++){
  int32_t c=i<48?seam_slots[i]:(int32_t)s;
  if(c<0)continue;
  uint16_t a[6]={(uint16_t)c,(uint16_t)c,(uint16_t)(c+192),(uint16_t)(c+64),
   (uint16_t)(c+256),(uint16_t)(c+256)};
  memcpy(seams+count,a,sizeof a);count+=6;
 }
 *out=(struct ssx3_player_board_trail_indices){strip,wide,seams,n>0?(uint32_t)(2*n+2):0,
  n>0?(uint32_t)(14*n):0,count};
 return 0;
}
int ssx3_player_board_trail_indices(struct ssx3_player_board_trail *o,int32_t limit,
 struct ssx3_player_board_trail_indices *out)
{
 if(!o||!out||o->draw_bank<0||o->draw_bank>1||o->cursor<0||o->cursor>=64||o->used<2||o->used>64)return EINVAL;
 unsigned bank=(unsigned)o->draw_bank;
 if(!o->strip_indices[bank]||!o->triangle_indices[bank]||!o->triangle_indices[bank+2])return EINVAL;
 return build_indices(o->cursor,o->used,o->seam_slots,limit,o->strip_indices[bank],o->triangle_indices[bank],o->triangle_indices[bank+2],out);
}
int ssx3_trail_sample_geometry(struct ssx3_trail_sample *sample,int32_t cursor,int32_t used,const int16_t seams[48],int32_t fade,int32_t limit)
{
 if(!sample||!seams||cursor<0||cursor>=64||used<2||used>64||fade==INT32_MAX)return EINVAL;
 fade_colors(sample->colors,cursor,fade);
 return build_indices(cursor,used,seams,limit,sample->strip,sample->wide,sample->seams,&sample->index);
}
