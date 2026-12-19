#include "scene/patches/model_asset.h"
#include "scene/patches/material.h"
#include "rendering/renderer/owner.h"
#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
static int range(size_t n,size_t at,size_t count){return at<=n&&count<=n-at;}
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static float f32(const unsigned char *p){uint32_t v=u32(p);float f;memcpy(&f,&v,4);return f;}
static _Atomic uint64_t next_model_generation;

static unsigned beam_uf_find(unsigned *parent,unsigned x)
{
 while(parent[x]!=x){parent[x]=parent[parent[x]];x=parent[x];}
 return x;
}

static void beam_uf_union(unsigned *parent,unsigned a,unsigned b)
{
 unsigned ra=beam_uf_find(parent,a),rb=beam_uf_find(parent,b);
 if(ra!=rb)parent[rb]=ra;
}

struct beam_topology_info {
 unsigned sides;
 unsigned vert_count;
 uint16_t verts[68];
 unsigned comp[68];
 unsigned tri_count;
 uint8_t tris[64][3];
 uint8_t tri_comp[64];
};

static int beam_extract_topology(const struct ssx3_patch_strip *strip,struct beam_topology_info *out)
{
 if(!strip||!strip->indices||strip->index_count<3u)return 0;
 unsigned n=strip->index_count;
 unsigned tri_count=0,vert_count=0;
 uint16_t verts[68];
 uint8_t tris[64][3];
 for(unsigned i=0;i+2u<n;i++){
  uint16_t a=strip->indices[i],b=strip->indices[i+1u],c=strip->indices[i+2u];
  if(a==b||b==c||c==a)continue;
  if(tri_count>=64u)return 0;
  uint16_t tv[3]={a,b,c};
  for(unsigned k=0;k<3u;k++){
   unsigned slot=vert_count;
   for(unsigned j=0;j<vert_count;j++)if(verts[j]==tv[k]){slot=j;break;}
   if(slot==vert_count){
    if(vert_count>=68u)return 0;
    verts[vert_count++]=tv[k];
   }
   tris[tri_count][k]=(uint8_t)slot;
  }
  ++tri_count;
 }
 if(tri_count<24u||tri_count>64u||(tri_count&3u)!=0u)return 0;
 unsigned sides=tri_count/4u;
 if(sides<6u||sides>16u||vert_count!=4u*(sides+1u))return 0;
 unsigned parent[68];
 for(unsigned i=0;i<vert_count;i++)parent[i]=i;
 for(unsigned i=0;i<tri_count;i++){
  beam_uf_union(parent,tris[i][0],tris[i][1]);
  beam_uf_union(parent,tris[i][1],tris[i][2]);
 }
 unsigned roots[2]={0,0},root_count=0;
 unsigned comp_verts[2]={0,0},comp_tris[2]={0,0};
 unsigned comp[68];
 for(unsigned i=0;i<vert_count;i++){
  unsigned r=beam_uf_find(parent,i);
  unsigned cid=root_count;
  for(unsigned j=0;j<root_count;j++)if(roots[j]==r){cid=j;break;}
  if(cid==root_count){
   if(root_count>=2u)return 0;
   roots[root_count++]=r;
  }
  comp[i]=cid;
  ++comp_verts[cid];
 }
 if(root_count!=2u||comp_verts[0]!=2u*(sides+1u)||comp_verts[1]!=2u*(sides+1u))return 0;
 uint8_t tri_comp[64];
 for(unsigned i=0;i<tri_count;i++){
  unsigned c0=comp[tris[i][0]];
  if(comp[tris[i][1]]!=c0||comp[tris[i][2]]!=c0)return 0;
  tri_comp[i]=(uint8_t)c0;
  ++comp_tris[c0];
 }
 if(comp_tris[0]!=2u*sides||comp_tris[1]!=2u*sides)return 0;
 if(out){
  out->sides=sides;
  out->vert_count=vert_count;
  memcpy(out->verts,verts,vert_count*sizeof verts[0]);
  memcpy(out->comp,comp,vert_count*sizeof comp[0]);
  out->tri_count=tri_count;
  memcpy(out->tris,tris,tri_count*sizeof tris[0]);
  memcpy(out->tri_comp,tri_comp,tri_count*sizeof tri_comp[0]);
 }
 return 1;
}

int ssx3_patch_strip_admit_beam_topology(struct ssx3_patch_strip *strip)
{
 if(!strip)return 0;
 strip->beam_topology=0;
 strip->beam_shell_sides=0;
 strip->beam_checked=0;
 strip->beam_classified=0;
 struct beam_topology_info info;
 if(!beam_extract_topology(strip,&info))return 0;
 strip->beam_topology=1;
 strip->beam_shell_sides=(uint8_t)info.sides;
 return 1;
}

int ssx3_patch_strip_classify_beam(struct ssx3_patch_strip *strip,uint64_t model_generation,
 const struct ssx3_patch_tile *primary,const struct ssx3_patch_tile *normal_color,
 uint32_t first_vertex,uint32_t normal_first_vertex)
{
 if(!strip||!strip->beam_topology||!model_generation||!primary||!normal_color||
    !primary->generation||!normal_color->generation)return 0;
 if(strip->beam_checked&&
    strip->beam_model_generation==model_generation&&
    strip->beam_primary_generation==primary->generation&&
    strip->beam_normal_generation==normal_color->generation&&
    strip->beam_first_vertex==first_vertex&&
    strip->beam_normal_first_vertex==normal_first_vertex)
  return strip->beam_classified!=0;
 int ok=0;
 struct beam_topology_info info;
 if(!beam_extract_topology(strip,&info))goto store;
 uint32_t max_index=0;
 for(unsigned i=0;i<info.vert_count;i++)if(info.verts[i]>max_index)max_index=info.verts[i];
 if(!primary->positions||!primary->texcoords||!normal_color->normal_colors||
    first_vertex>primary->position_count||max_index>=primary->position_count-first_vertex||
    first_vertex>primary->texcoord_count||max_index>=primary->texcoord_count-first_vertex||
    normal_first_vertex>normal_color->normal_color_count||
    max_index>=normal_color->normal_color_count-normal_first_vertex)goto store;
 float pos[68][3],uv[68][2],alpha[68];
 uint8_t ring[68];
 for(unsigned i=0;i<info.vert_count;i++){
  uint32_t vi=info.verts[i];
  const float *p=primary->positions[first_vertex+vi].xyz;
  const float *t=primary->texcoords[first_vertex+vi].uv;
  float a=normal_color->normal_colors[normal_first_vertex+vi].rgba[3];
  if(!isfinite(p[0])||!isfinite(p[1])||!isfinite(p[2])||
     !isfinite(t[0])||!isfinite(t[1])||!isfinite(a)||a<0.0f||a>1.0f)goto store;
  pos[i][0]=p[0];pos[i][1]=p[1];pos[i][2]=p[2];
  uv[i][0]=t[0];uv[i][1]=t[1];
  alpha[i]=a;
  if(a<=1e-4f)ring[i]=0;
  else if(a>0.01f)ring[i]=1;
  else goto store;
 }
 unsigned sides=info.sides;
 float bmin[2][3],bmax[2][3],bspan[2][3];
 unsigned fade_axis_mask=3u;
 for(unsigned c=0;c<2u;c++){
  unsigned faded_idx[34],bright_idx[34];
  unsigned faded_n=0,bright_n=0;
  float bright_a_min=2.0f,bright_a_max=-1.0f;
  int have_box=0;
  for(unsigned i=0;i<info.vert_count;i++){
   if(info.comp[i]!=c)continue;
   if(!have_box){
    for(unsigned k=0;k<3u;k++)bmin[c][k]=bmax[c][k]=pos[i][k];
    have_box=1;
   }else{
    for(unsigned k=0;k<3u;k++){
     if(pos[i][k]<bmin[c][k])bmin[c][k]=pos[i][k];
     if(pos[i][k]>bmax[c][k])bmax[c][k]=pos[i][k];
    }
   }
   if(ring[i]==0){
    if(faded_n>=34u)goto store;
    faded_idx[faded_n++]=i;
   }else{
    if(bright_n>=34u)goto store;
    bright_idx[bright_n++]=i;
    if(alpha[i]<bright_a_min)bright_a_min=alpha[i];
    if(alpha[i]>bright_a_max)bright_a_max=alpha[i];
   }
  }
  if(faded_n!=sides+1u||bright_n!=sides+1u)goto store;
  if(bright_a_max-bright_a_min>0.02f)goto store;
  for(unsigned i=0;i<info.tri_count;i++){
   if(info.tri_comp[i]!=c)continue;
   unsigned rsum=(unsigned)ring[info.tris[i][0]]+(unsigned)ring[info.tris[i][1]]+(unsigned)ring[info.tris[i][2]];
   if(rsum==0u||rsum==3u)goto store;
  }
  unsigned bright_unique=0,faded_unique=0;
  for(unsigned i=0;i<bright_n;i++){
   int dup=0;
   for(unsigned j=0;j<i;j++){
    float dx=pos[bright_idx[i]][0]-pos[bright_idx[j]][0];
    float dy=pos[bright_idx[i]][1]-pos[bright_idx[j]][1];
    float dz=pos[bright_idx[i]][2]-pos[bright_idx[j]][2];
    if(dx*dx+dy*dy+dz*dz<=1e-6f){dup=1;break;}
   }
   if(!dup)++bright_unique;
  }
  for(unsigned i=0;i<faded_n;i++){
   int dup=0;
   for(unsigned j=0;j<i;j++){
    float dx=pos[faded_idx[i]][0]-pos[faded_idx[j]][0];
    float dy=pos[faded_idx[i]][1]-pos[faded_idx[j]][1];
    float dz=pos[faded_idx[i]][2]-pos[faded_idx[j]][2];
    if(dx*dx+dy*dy+dz*dz<=1e-6f){dup=1;break;}
   }
   if(!dup)++faded_unique;
  }
  if(bright_unique<3u||bright_unique>sides||faded_unique<1u||faded_unique>sides)goto store;
  unsigned c_axis_mask=0;
  for(unsigned ax=0;ax<2u;ax++){
   unsigned wax=1u-ax;
   float b_lo=uv[bright_idx[0]][ax],b_hi=b_lo;
   float f_lo=uv[faded_idx[0]][ax],f_hi=f_lo;
   float wb_lo=uv[bright_idx[0]][wax],wb_hi=wb_lo;
   float wf_lo=uv[faded_idx[0]][wax],wf_hi=wf_lo;
   for(unsigned i=1;i<bright_n;i++){
    float v=uv[bright_idx[i]][ax],w=uv[bright_idx[i]][wax];
    if(v<b_lo)b_lo=v;
    if(v>b_hi)b_hi=v;
    if(w<wb_lo)wb_lo=w;
    if(w>wb_hi)wb_hi=w;
   }
   for(unsigned i=1;i<faded_n;i++){
    float v=uv[faded_idx[i]][ax],w=uv[faded_idx[i]][wax];
    if(v<f_lo)f_lo=v;
    if(v>f_hi)f_hi=v;
    if(w<wf_lo)wf_lo=w;
    if(w>wf_hi)wf_hi=w;
   }
   if(b_hi-b_lo>1e-3f||f_hi-f_lo>1e-3f||fabsf(b_lo-f_lo)<=1e-3f)continue;
   if(wb_hi-wb_lo<=0.01f||wf_hi-wf_lo<=0.01f)continue;
   unsigned wb_steps=0,wf_steps=0;
   for(unsigned i=0;i<bright_n;i++){
    int dup=0;
    for(unsigned j=0;j<i;j++)if(fabsf(uv[bright_idx[i]][wax]-uv[bright_idx[j]][wax])<=1e-3f){dup=1;break;}
    if(!dup)++wb_steps;
   }
   for(unsigned i=0;i<faded_n;i++){
    int dup=0;
    for(unsigned j=0;j<i;j++)if(fabsf(uv[faded_idx[i]][wax]-uv[faded_idx[j]][wax])<=1e-3f){dup=1;break;}
    if(!dup)++wf_steps;
   }
   if(wb_steps>=sides&&wf_steps>=sides)c_axis_mask|=1u<<ax;
  }
  fade_axis_mask&=c_axis_mask;
  if(!fade_axis_mask)goto store;
  unsigned active_axes=0;
  for(unsigned k=0;k<3u;k++){
   bspan[c][k]=bmax[c][k]-bmin[c][k];
   if(bspan[c][k]>1e-4f)++active_axes;
  }
  if(active_axes<2u)goto store;
 }
 int nested=0;
 for(unsigned outer=0;outer<2u;outer++){
  unsigned inner=1u-outer;
  int fits=1;
  unsigned smaller=0;
  for(unsigned k=0;k<3u;k++){
   if(bmin[inner][k]<bmin[outer][k]-1e-3f||bmax[inner][k]>bmax[outer][k]+1e-3f){fits=0;break;}
   if(bspan[inner][k]<bspan[outer][k]-1e-4f)++smaller;
  }
  if(fits&&smaller>=2u){nested=1;break;}
 }
 ok=nested;
store:
 strip->beam_model_generation=model_generation;
 strip->beam_primary_generation=primary->generation;
 strip->beam_normal_generation=normal_color->generation;
 strip->beam_first_vertex=first_vertex;
 strip->beam_normal_first_vertex=normal_first_vertex;
 strip->beam_classified=ok?1u:0u;
 strip->beam_checked=1u;
 return ok;
}

int ssx3_patch_model_crowd_binding_ready(const struct ssx3_patch_model_asset *o)
{return !o||!o->crowd2d_binding_owner||o->crowd2d_binding_owner->crowd2d_material_active;}
void ssx3_patch_model_close(struct ssx3_patch_model_asset *o)
{
 if(!o||o->queued_readers||o->dependent_readers)return;
 if(o->parts)for(size_t i=0;i<o->model.part_capacity;i++)if(o->parts[i].secondary){
  struct ssx3_patch_motion_secondary *s=o->parts[i].secondary;
  if(s->curves)for(size_t j=0;j<s->curve_count;j++)free(s->curves[j].knots);
  free(s->curves);free(s);
 }
 for(size_t i=0;i<o->material_owner_count;i++){
  struct ssx3_patch_material *m=o->material_owners[i];
  --m->model_references;
  if(!m->model_references&&!m->published){ssx3_patch_material_close(m);free(m);}
 }
 if(o->crowd2d_binding_owner)--o->crowd2d_binding_owner->crowd2d_model_borrowers;
 free(o->material_owners);
 for(size_t i=0;i<o->owned_group_count;i++)ssx3_patch_group_close(&o->owned_groups[i]);
 free(o->owned_groups);free(o->groups);free(o->parts);free(o->matrices);free(o->bindings);memset(o,0,sizeof *o);
}
/* The source relocates each group and strip in place. Repeating either
 * object in the relocation walk would apply its offset twice; decline that
 * not-yet-qualified asset rather than manufacture independent aliases. */
static int unique_group_strips(const unsigned char *p,size_t bytes,size_t table,size_t part)
{
 uint32_t group=u32(p+table+part*16+4);if(!group)return 1;
 if(!range(bytes,group,0x24))return 0;
 int32_t count=(int32_t)u32(p+group+0x1c);size_t n=count>0?(size_t)count:0;
 size_t list=u32(p+group+0x20);
 if(n>SIZE_MAX/4||(n&&!range(bytes,list,n*4)))return 0;
 for(size_t earlier=0;earlier<=part;earlier++){
  uint32_t old_group=u32(p+table+earlier*16+4);if(!old_group)continue;
  if(earlier<part&&old_group==group)return 0;
  if(!range(bytes,old_group,0x24))return 0;
  int32_t old_count=(int32_t)u32(p+old_group+0x1c);
  size_t old_n=old_count>0?(size_t)old_count:0,old_list=u32(p+old_group+0x20);
  if(old_n>SIZE_MAX/4||(old_n&&!range(bytes,old_list,old_n*4)))return 0;
  for(size_t i=0;i<n;i++)for(size_t j=0;j<(earlier==part?i:old_n);j++)
   if(u32(p+list+4*i)==u32(p+old_list+4*j))return 0;
 }
 return 1;
}
static int material(const struct ssx3_patch_world_sections *w,uint32_t selector,
 struct ssx3_patch_binding **out)
{
 const struct ssx3_world_resource_collection *c=w->section[(uint8_t)selector];
 uint32_t i=selector>>8;*out=NULL;
 if(!c||i>=c->count[0])return 1;
 if(c->slots[0][i].empty)return 0;
 *out=c->slots[0][i].object;return 1;
}
/* 1A6E30 -> 1A6FC0 -> 1A7010: the part owns one secondary record,
 * which owns its pointer array, curve headers and 24-byte key records. */
static int secondary_open(struct ssx3_patch_motion_secondary **out,
 const unsigned char *p,size_t bytes,uint32_t at)
{
 if(!range(bytes,at,0x24))return -1;
 struct ssx3_patch_motion_secondary *s=calloc(1,sizeof *s);if(!s)return 0;
 *out=s;for(unsigned i=0;i<6;i++)s->defaults[i]=f32(p+at+i*4);
 s->flags=u32(p+at+0x18);int32_t count=(int32_t)u32(p+at+0x1c);
 s->curve_count=count>0?(size_t)count:0;size_t table=u32(p+at+0x20);
 if(s->curve_count>SIZE_MAX/4||(s->curve_count&&!range(bytes,table,s->curve_count*4)))return -1;
 if(s->curve_count){s->curves=calloc(s->curve_count,sizeof *s->curves);if(!s->curves)return 0;}
 for(size_t i=0;i<s->curve_count;i++){
  size_t curve=u32(p+table+i*4);if(!range(bytes,curve,8))return -1;
  int32_t n=(int32_t)u32(p+curve);size_t count_knots=n>0?(size_t)n:0,keys=u32(p+curve+4);
  if(count_knots>SIZE_MAX/24||(count_knots&&!range(bytes,keys,count_knots*24)))return -1;
  s->curves[i].count=count_knots;
  if(count_knots){s->curves[i].knots=calloc(count_knots,sizeof *s->curves[i].knots);if(!s->curves[i].knots)return 0;}
  for(size_t j=0;j<count_knots;j++)for(unsigned lane=0;lane<6;lane++)
   s->curves[i].knots[j].values[lane]=f32(p+keys+j*24+lane*4);
 }
 return 1;
}
/* The packed loader relocates each secondary, table slot and curve header
 * in place. Re-visiting an already relocated word would apply the base a
 * second time; refuse that serialized alias at native admission. */
static int relocation_word(size_t **words,size_t *count,size_t *capacity,size_t at)
{
 for(size_t i=0;i<*count;i++)if(at<(*words)[i]+4&&(*words)[i]<at+4)return -1;
 if(*count==*capacity){size_t n=*capacity?*capacity*2:16;
  if(n<*capacity||n>SIZE_MAX/sizeof **words)return 0;
  void *p=realloc(*words,n*sizeof **words);if(!p)return 0;*words=p;*capacity=n;}
 (*words)[(*count)++]=at;return 1;
}
static int secondary_relocations(const unsigned char *p,size_t bytes,size_t part_table,size_t parts)
{
 size_t *words=NULL,count=0,capacity=0;int result=1;
 for(size_t i=0;i<parts;i++){
  size_t secondary=u32(p+part_table+i*16+8);if(!secondary)continue;
  if(!range(bytes,secondary,0x24)){result=-1;break;}
  result=relocation_word(&words,&count,&capacity,secondary+0x20);if(result!=1)break;
  int32_t n=(int32_t)u32(p+secondary+0x1c);size_t curves=n>0?(size_t)n:0,table=u32(p+secondary+0x20);
  if(curves>SIZE_MAX/4||(curves&&!range(bytes,table,curves*4))){result=-1;break;}
  for(size_t j=0;j<curves;j++){
   size_t slot=table+j*4,curve=u32(p+slot);
   if(!range(bytes,curve,8)){result=-1;break;}
   result=relocation_word(&words,&count,&capacity,slot);if(result!=1)break;
   result=relocation_word(&words,&count,&capacity,curve+4);if(result!=1)break;
  }
  if(result!=1)break;
 }
 free(words);return result;
}
enum ssx3_patch_model_decode_result ssx3_patch_model_decode(
 struct ssx3_patch_model_asset *out,const void *data,size_t bytes,
 const struct ssx3_patch_world_sections *world,struct ssx3_patch_tile_registry *tiles,
 const float identity[16])
{
 if(!out||!data||!world||!tiles||!tiles->slots||!identity||out->parts||out->groups||out->bindings||
    out->owned_groups||out->matrices||!range(bytes,0,0x3c))return SSX3_PATCH_MODEL_INVALID;
 const unsigned char *p=data;int32_t part_count=(int32_t)u32(p+8);
 size_t parts=part_count>0?(size_t)part_count:0,part_table=u32(p+12),material_table=u32(p+16);
 if(parts>SIZE_MAX/16 || (parts&&!range(bytes,part_table,parts*16)) ||
    !range(bytes,material_table,4) || parts>SIZE_MAX/sizeof *out->parts ||
    parts>SIZE_MAX/sizeof *out->groups || parts>SIZE_MAX/sizeof *out->owned_groups ||
    parts>SIZE_MAX/sizeof *out->matrices)
  return SSX3_PATCH_MODEL_INVALID;
 int32_t signed_bindings=(int32_t)u32(p+material_table);
 size_t bindings=signed_bindings>0?(size_t)signed_bindings:0;
 if(bindings>SIZE_MAX/4 || !range(bytes,material_table+4,bindings*4) ||
    bindings>SIZE_MAX/sizeof *out->bindings)return SSX3_PATCH_MODEL_INVALID;
 int relocations=secondary_relocations(p,bytes,part_table,parts);
 if(relocations<0)return SSX3_PATCH_MODEL_INVALID;
 if(!relocations)return SSX3_PATCH_MODEL_NOMEM;
 struct ssx3_patch_model_asset c={0};c.source_key=u32(p);
 if(parts){
  c.parts=calloc(parts,sizeof *c.parts);c.groups=calloc(parts,sizeof *c.groups);
  c.owned_groups=calloc(parts,sizeof *c.owned_groups);c.matrices=malloc(parts*sizeof *c.matrices);
  if(!c.parts||!c.groups||!c.owned_groups||!c.matrices)goto nomem;
 }
 c.model.part_capacity=parts;
 if(bindings && !(c.bindings=calloc(bindings,sizeof *c.bindings)))goto nomem;
 c.binding_count=bindings;
 for(size_t i=0;i<bindings;i++)
  if(!material(world,u32(p+material_table+4+4*i),&c.bindings[i]))goto material_unsupported;
 c.model.descriptor.first_vertex=u32(p+24);c.model.descriptor.flags=u32(p+40);
 c.model.source_2c=f32(p+44);
 for(unsigned k=0;k<3;k++)c.model.descriptor.scale[k]=f32(p+48+4*k);
 for(size_t i=0;i<parts;i++){
  size_t at=part_table+16*i;uint32_t group=u32(p+at+4),secondary=u32(p+at+8),matrix=u32(p+at+12);
  if(secondary){int result=secondary_open(&c.parts[i].secondary,p,bytes,secondary);
   if(result<0)goto invalid;
   if(!result)goto nomem;}
  c.parts[i].parent=(int32_t)u32(p+at);
  /* Both rendering and collision compose against an already produced parent
   * matrix. Admit that native hierarchy once while loading the model. */
  if(c.parts[i].parent!=-1&&(c.parts[i].parent<0||(size_t)c.parts[i].parent>=i))goto invalid;
  if(matrix==UINT32_MAX)c.parts[i].transform=identity;
  else {
   if(!range(bytes,matrix,64))goto invalid;
   /* Matrices become actual native storage, not a retained serialized view. */
   for(unsigned j=0;j<16;j++)c.matrices[i][j]=f32(p+matrix+4*j);
   c.parts[i].transform=c.matrices[i];
  }
  if(group){
   if(!unique_group_strips(p,bytes,part_table,i))goto invalid;
   enum ssx3_patch_group_decode_result g=ssx3_patch_group_decode(
    &c.owned_groups[i],data,bytes,group,bindings);
   if(g==SSX3_PATCH_GROUP_NOMEM)goto nomem;
   if(g!=SSX3_PATCH_GROUP_OK)goto invalid;
   c.groups[i]=&c.owned_groups[i].source;
  }
  c.owned_group_count=i+1;
 }
 c.model.descriptor.primary_tile=ssx3_patch_tile_key_admit(tiles,u32(p+20));
 if(!c.model.descriptor.primary_tile)goto nomem;
 c.model_generation=atomic_fetch_add(&next_model_generation,1u)+1u;
 if(c.model.descriptor.flags&8u){
  for(size_t i=0;i<c.owned_group_count;i++){
   struct ssx3_patch_group_asset *g=&c.owned_groups[i];
   for(size_t j=0;j<g->source.draw.admitted_count;j++)
    ssx3_patch_strip_admit_beam_topology(&g->strips[j].draw);
  }
 }
 c.model.parts=c.parts;c.model.groups=c.groups;c.model.part_count=part_count;c.model.part_capacity=parts;
 *out=c;return SSX3_PATCH_MODEL_OK;
material_unsupported:
 ssx3_patch_model_close(&c);return SSX3_PATCH_MODEL_MATERIAL_UNSUPPORTED;
invalid:
 ssx3_patch_model_close(&c);return SSX3_PATCH_MODEL_INVALID;
nomem:
 ssx3_patch_model_close(&c);return SSX3_PATCH_MODEL_NOMEM;
}
