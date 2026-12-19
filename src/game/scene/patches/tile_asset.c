#include <stdatomic.h>
#include "scene/patches/tile_asset.h"
#include "rendering/renderer/grid_scene.h"
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
/* Same integer RNE conversion as the admitted native mesh decoder: no game
 * CPU floating exception is introduced by vertex input materialization.
 * Original NV2A normalization last-bit fidelity is still unqualified. */
static float snorm(int32_t value,uint32_t den)
{
 uint32_t bits=0,sign=value<0?0x80000000u:0;
 uint32_t n=value<0?(uint32_t)-value:(uint32_t)value;
 if(n>den)n=den;
 if(n){int exponent=0;while(n<den){n<<=1;--exponent;}
  uint64_t scaled=(uint64_t)n<<23;uint32_t sig=(uint32_t)(scaled/den),rem=(uint32_t)(scaled%den);
  if((uint64_t)rem*2u>den||((uint64_t)rem*2u==den&&(sig&1u)))++sig;
  if(sig==(1u<<24)){sig>>=1;++exponent;}
  bits=sign|((uint32_t)(exponent+127)<<23)|(sig&0x7fffffu);
 }
 float f;memcpy(&f,&bits,4);return f;
}
static int32_t field(uint32_t v,unsigned n)
{uint32_t mask=(1u<<n)-1u,sign=1u<<(n-1);v&=mask;return v&sign?-(int32_t)((1u<<n)-v):(int32_t)v;}
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
/* Positive byte / 255, calculated by integer RNE with the same normalizer. */
static float unorm8(unsigned value){return snorm((int32_t)value,255);}
int ssx3_patch_tile_retain(struct ssx3_patch_tile_asset *o)
{if(!o||o->native_leases==SIZE_MAX)return 0;++o->native_leases;return 1;}
int ssx3_patch_tile_release(struct ssx3_patch_tile_asset *o)
{
 if(!o||!o->native_leases)return 0;
 --o->native_leases;
 if(!o->native_leases&&o->retired&&o->owned_heap){
  ssx3_renderer_grid_normals_release(&o->related_normals);
  free(o->positions);free(o->normal_colors);free(o->texcoords);
  free(o->source_positions);free(o->source_texcoords);free(o->source_colors);free(o);
 }
 return 1;
}
int ssx3_patch_tile_retire(struct ssx3_patch_tile_asset **slot)
{
 if(!slot||!*slot||!(*slot)->owned_heap||(*slot)->retired)return 0;
 struct ssx3_patch_tile_asset *o=*slot;*slot=NULL;o->retired=1;
 if(!o->native_leases){ssx3_renderer_grid_normals_release(&o->related_normals);free(o->positions);free(o->normal_colors);free(o->texcoords);
  free(o->source_positions);free(o->source_texcoords);free(o->source_colors);free(o);}
 return 1;
}
int ssx3_patch_tile_close(struct ssx3_patch_tile_asset *o)
{if(!o||o->native_leases)return 0;ssx3_renderer_grid_normals_release(&o->related_normals);free(o->positions);free(o->normal_colors);free(o->texcoords);
 free(o->source_positions);free(o->source_texcoords);free(o->source_colors);memset(o,0,sizeof *o);return 1;}
enum ssx3_patch_tile_decode_result ssx3_patch_tile_decode(
 struct ssx3_patch_tile_asset *out,const void *positions,size_t pos_bytes,
 const void *normal,size_t normal_bytes,const void *uv,size_t uv_bytes)
{
 if(!out||out->positions||out->normal_colors||out->texcoords||out->related_normals||out->source_positions||out->source_texcoords||out->source_colors||out->native_leases||
    (!positions&&pos_bytes)||(!normal&&normal_bytes)||(!uv&&uv_bytes))return SSX3_PATCH_TILE_INVALID;
 size_t np=pos_bytes/6,nn=normal_bytes/4,nt=uv_bytes/4;
 if(np>SIZE_MAX/sizeof *out->positions||nn>SIZE_MAX/sizeof *out->normal_colors||
    nt>SIZE_MAX/sizeof *out->texcoords)return SSX3_PATCH_TILE_INVALID;
 struct ssx3_patch_tile_asset c={0};
 if(np && (!(c.positions=malloc(np*sizeof *c.positions))||!(c.source_positions=malloc(np*sizeof *c.source_positions))))goto nomem;
 if(nn && (!(c.normal_colors=malloc(nn*sizeof *c.normal_colors))||!(c.source_colors=malloc(nn*sizeof *c.source_colors))))goto nomem;
 if(nt && (!(c.texcoords=malloc(nt*sizeof *c.texcoords))||!(c.source_texcoords=malloc(nt*sizeof *c.source_texcoords))))goto nomem;
 const unsigned char *p=positions,*n=normal,*t=uv;
 for(size_t i=0;i<np;i++)for(unsigned k=0;k<3;k++){
  uint16_t raw=u16(p+6*i+2*k);memcpy(&c.source_positions[i][k],&raw,sizeof raw);
  c.positions[i].xyz[k]=snorm(field(raw,16),32767);
 }
 for(size_t i=0;i<nn;i++){
  uint32_t v=u32(n+4*i);c.source_colors[i]=v;
  c.normal_colors[i].normal[0]=snorm(field(v,11),1023);
  c.normal_colors[i].normal[1]=snorm(field(v>>11,11),1023);
  c.normal_colors[i].normal[2]=snorm(field(v>>22,10),511);
  c.normal_colors[i].rgba[0]=unorm8(n[4*i+2]);c.normal_colors[i].rgba[1]=unorm8(n[4*i+1]);
  c.normal_colors[i].rgba[2]=unorm8(n[4*i]);c.normal_colors[i].rgba[3]=unorm8(n[4*i+3]);
 }
 for(size_t i=0;i<nt;i++)for(unsigned k=0;k<2;k++){
  uint16_t raw=u16(t+4*i+2*k);memcpy(&c.source_texcoords[i][k],&raw,sizeof raw);
  c.texcoords[i].uv[k]=snorm(field(raw,16),32767);
 }
 c.tile.positions=c.positions;c.tile.position_count=np;
 c.tile.normal_colors=c.normal_colors;c.tile.normal_color_count=nn;
 c.tile.texcoords=c.texcoords;c.tile.texcoord_count=nt;
 static atomic_uint_fast64_t generations;
 uint_fast64_t current=atomic_load_explicit(&generations,memory_order_relaxed);
 while(current<UINT64_MAX){
  if(atomic_compare_exchange_weak_explicit(&generations,&current,current+1,memory_order_relaxed,memory_order_relaxed)){
   c.tile.generation=current+1;break;
  }
 }
 *out=c;return SSX3_PATCH_TILE_OK;
nomem:ssx3_patch_tile_close(&c);return SSX3_PATCH_TILE_NOMEM;
}
