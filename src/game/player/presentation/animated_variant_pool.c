#include "player/presentation/animated_variant_pool.h"
#include "rendering/renderer/internal.h"
#include <stdlib.h>
#include <string.h>
static float float_bits(uint32_t bits)
{ float value;memcpy(&value,&bits,sizeof value);return value; }
/* 1C6300 constructs 512 objects, runs 1D1740 for each embedded effect,
 * and leaves the track elements untouched. Banks own the backing until
 * actual queued readers retire; reuse must not clear the tracks. */
int ssx3_renderer_animated_points_variant_pools_open(struct ssx3_renderer *r)
{
 if(!r || r->animated_points_variant_pools[0] || r->animated_points_variant_pools[1])return 0;
 size_t command_bytes=512u*sizeof(struct ssx3_animated_points_variant_command);
 size_t track_bytes=512u*sizeof(struct ssx3_native_animated_tracks);
 struct ssx3_animated_points_variant_command *p=malloc(command_bytes+track_bytes);
 if(!p)return 0;
 struct ssx3_native_animated_tracks *tracks=(void *)((unsigned char *)p+command_bytes);
 for(unsigned i=0;i<512;i++) {
  p[i].base.ops=&ssx3_animated_points_variant_command_ops;
  memset(&p[i].effect,0,sizeof p[i].effect);
  memset(p[i].motion_origin,0,sizeof p[i].motion_origin);
  memset(p[i].target_origin,0,sizeof p[i].target_origin);
  memset(p[i].color_origin,0,sizeof p[i].color_origin);
  p[i].color_alpha_scale=0.0f;p[i].first_word=0;
  p[i].effect.color_scale[3]=1.0f;
  p[i].effect.time_control[2]=float_bits(0x402ccccdu);
  p[i].effect.motion_curve[0]=float_bits(0xbf3ae148u);
  p[i].effect.motion_curve[1]=float_bits(0x3de76c8bu);
  p[i].motion_origin[3]=1.0f;
  p[i].tracks=&tracks[i];
 }
 r->animated_points_variant_pools[0]=p;r->animated_points_variant_pools[1]=p+256;
 return 1;
}
void ssx3_renderer_animated_points_variant_pools_close(struct ssx3_renderer *r)
{
 if(!r)return;
 free(r->animated_points_variant_pools[0]);
 r->animated_points_variant_pools[0]=r->animated_points_variant_pools[1]=NULL;
 r->animated_points_variant_cursor=NULL;
}

/* 1BEBF0 copies both source header values, the complete effect, every track
 * value and the variant byte, while leaving destination ownership intact. */
void ssx3_native_animated_variant_clone(struct ssx3_animated_points_variant_command *dst,
 const struct ssx3_animated_points_variant_command *src)
{
 dst->next=src->next;dst->point_count=src->point_count;
 dst->first_word=src->first_word;
 memcpy(&dst->effect,&src->effect,sizeof dst->effect);
 memcpy(dst->motion_origin,src->motion_origin,sizeof dst->motion_origin);
 memcpy(dst->target_origin,src->target_origin,sizeof dst->target_origin);
 memcpy(dst->color_origin,src->color_origin,sizeof dst->color_origin);
 memcpy(&dst->color_alpha_scale,&src->color_alpha_scale,sizeof dst->color_alpha_scale);
 memcpy(dst->tracks,src->tracks,sizeof *dst->tracks);
 dst->track_variant=src->track_variant;
}
