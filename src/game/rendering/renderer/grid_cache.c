#include "rendering/renderer/grid_cache.h"
#include "physics/world/world_patch_contact.h"
#include "rendering/renderer/grid_scene.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <xmmintrin.h>
_Static_assert(offsetof(struct ssx3_renderer_grid_patch,geometry)==0,"native geometry base must remain first");

/* Original sixteen strip families. Each pair traverses adjacent rows; odd
 * rows reverse direction. The first family is a 4x4 subset of an 8x8 grid. */
static uint16_t edge_index(unsigned family,unsigned value)
{
 if(!(family&1)) {
  if(value==8)value=0;else if(value==24)value=16;
  else if(value==32)value=40;else if(value==48)value=56;
 }
 if(!(family&2)) {
  if(value==15)value=7;else if(value==31)value=23;
  else if(value==39)value=47;else if(value==55)value=63;
 }
 if(!(family&4)) {
  if(value==1)value=0;else if(value==3)value=2;
  else if(value==4)value=5;else if(value==6)value=7;
 }
 if(!(family&8)) {
  if(value==57)value=56;else if(value==59)value=58;
  else if(value==60)value=61;else if(value==62)value=63;
 }
 return (uint16_t)value;
}
static void make_indices(struct ssx3_renderer_grid_cache *cache)
{
 static const unsigned x4[4]={0,2,5,7},y4[4]={0,16,40,56};
 size_t at=0;
 for(unsigned family=0;family<16;family++) {
  unsigned n=family?8:4;
  cache->index_offset[family]=at;
  for(unsigned row=0;row<n-1;row++)for(unsigned col=0;col<n;col++) {
   unsigned x=(row&1)?n-1-col:col;
   for(unsigned side=0;side<2;side++) {
    unsigned value=family?x+(row+side)*n:x4[x]+y4[row+side];
    cache->indices[at++]=family?edge_index(family,value):(uint16_t)value;
   }
  }
  cache->index_length[family]=at-cache->index_offset[family];
 }
 cache->index_count=at;
}
static void reset_slots(struct ssx3_renderer_grid_cache *cache)
{
 size_t slots=cache->entry_count;
 cache->profile_submission=0;
 cache->ring.asset_key=UINT32_MAX;
 cache->ring.next=&cache->entries[0];cache->ring.previous=&cache->entries[slots-1];
 for(size_t i=0;i<slots;i++) {
  struct ssx3_renderer_grid_cache_entry *e=&cache->entries[i];
  e->range.first_vertex=(uint32_t)i*64u;e->asset_key=UINT32_MAX;
  e->queued_readers=0;e->profile_submission=0;
  e->previous=i?&cache->entries[i-1]:&cache->ring;
  e->next=i+1<slots?&cache->entries[i+1]:&cache->ring;
 }
}

int ssx3_renderer_grid_cache_open(struct ssx3_renderer_grid_cache *cache,size_t slots)
{
 if(!cache||cache->entries||cache->vertices.bytes||cache->indices||!slots||
    slots>=UINT32_MAX/(64u*36u)||slots>SIZE_MAX/sizeof *cache->entries||
    slots>SIZE_MAX/sizeof *cache->queue_entries||
    slots>=SIZE_MAX/(64u*36u))return 0;
 /* Source 1B8CC0 allocates slot records and index storage before 1B7D70's
  * vertex backing. Real partial allocations stay owned on failure. */
 cache->entries=malloc(slots*sizeof *cache->entries);
 if(!cache->entries)return 0;
 cache->entry_count=slots;
 cache->indices=malloc(1704u*sizeof *cache->indices);
 if(!cache->indices)return 0;
 cache->vertices.bytes=malloc((slots+1u)*64u*36u);
 if(!cache->vertices.bytes)return 0;
 cache->vertices.size=(slots+1u)*64u*36u;
 /* 1B7DC0 owns the queue subsequently traversed in reverse by 1B83F0.
  * Its real producers initialize each entry before publishing the count. */
 cache->queue_entries=malloc(slots*sizeof *cache->queue_entries);
 if(!cache->queue_entries)return 0;
 cache->queue_capacity=slots;
 for(size_t i=0;i<slots;i++)cache->queue_entries[i].object=NULL;
 make_indices(cache);
 for(unsigned i=0;i<16;i++) {
  cache->lods[i].first_index=(uint32_t)cache->index_offset[i];
  cache->lods[i].dimension=i?8u:4u;
 }
 cache->geometry.streams[0]=&cache->vertices;
 cache->geometry.indices=cache->indices;cache->geometry.index_count=cache->index_count;
 cache->geometry.lods=cache->lods;cache->geometry.lod_count=16;
 cache->geometry.rotates=0;
 cache->group.entries=cache->queue_entries;cache->group.entry_count=0;
 cache->group.pending=0;cache->group.mapped=0;
 cache->fade_input=0.0f;cache->distance_limit=6000.0f;
 reset_slots(cache);
 return 1;
}
int ssx3_renderer_grid_cache_publish_storage(struct ssx3_renderer_grid_cache *cache,
 struct ssx3_render_world *world,size_t slots)
{
 if(!cache||!world||world->geometry_group)return 0;
 cache->world=world;
 world->geometry_group=&cache->group;
 return ssx3_renderer_grid_cache_open(cache,slots);
}
void ssx3_renderer_grid_cache_unpublish(struct ssx3_renderer_grid_cache *cache,
 struct ssx3_render_world *world)
{
 if(cache&&world&&world->geometry_group==&cache->group)world->geometry_group=NULL;
 if(cache&&cache->world==world)cache->world=NULL;
}
static int grid_queue_clear(struct ssx3_renderer_grid_cache *cache)
{
 if(!cache||cache->group.entry_count>cache->queue_capacity||
    (cache->queue_capacity&&!cache->queue_entries))return 0;
 for(size_t i=0;i<cache->queue_capacity;i++){
  struct ssx3_renderer_grid_patch *patch=(void *)cache->queue_entries[i].object;
  cache->queue_entries[i].object=NULL;ssx3_renderer_grid_patch_release(&patch);
 }
 cache->group.pending=0;cache->group.mapped=0;cache->group.entry_count=0;return 1;
}
int ssx3_renderer_grid_scene_release(struct ssx3_renderer *renderer)
{
 if(!renderer||!renderer->owner||!renderer->owner->world||!renderer->owner->world->geometry_group)return 0;
 struct ssx3_renderer_grid_cache *cache=(void *)((char *)renderer->owner->world->geometry_group-
  offsetof(struct ssx3_renderer_grid_cache,group));
 if(cache->queued_readers||cache->group.entry_count||cache->group.pending)return 0;
 cache->normal_table=NULL;cache->normal_count=0;ssx3_renderer_grid_normals_release(&cache->normal_owner);return 1;
}
int ssx3_renderer_grid_cache_reset(struct ssx3_renderer_grid_cache *cache)
{
 if(!cache||!cache->entries||!cache->entry_count||!cache->indices||
    !cache->vertices.bytes||!cache->queue_entries||cache->queued_readers)return 0;
 if(!grid_queue_clear(cache))return 0;
 for(unsigned i=0;i<64;i++)if(!ssx3_renderer_grid_category_close(cache,i))return 0;
 cache->distance_limit=6000.0f;cache->group.mapped=0;cache->fade_input=0.0f;
 make_indices(cache);reset_slots(cache);cache->group.entry_count=0;
 return 1;
}
int ssx3_renderer_reset_grid_cache(struct ssx3_renderer *renderer)
{
 if(!renderer||!renderer->owner||!renderer->owner->world||
    !renderer->owner->world->geometry_group)return 0;
 struct ssx3_renderer_grid_cache *cache=(void *)((unsigned char *)renderer->owner->world->geometry_group-
  offsetof(struct ssx3_renderer_grid_cache,group));
 return ssx3_renderer_grid_cache_reset(cache);
}
int ssx3_renderer_grid_category_has_readers(const struct ssx3_renderer_grid_cache *cache,unsigned category)
{
 if(!cache||category>=64)return 1;
 const struct ssx3_renderer_grid_category *c=&cache->category[category];
 if(cache->group.entry_count>cache->queue_capacity||(cache->group.entry_count&&!cache->queue_entries)||
    (c->count&&!c->entries))return 1;
 for(size_t i=0;i<cache->group.entry_count;i++){
  const struct ssx3_renderer_grid_patch *patch=(const void *)cache->queue_entries[i].object;
  if(patch&&(patch->resource_key&255u)==category)return 1;
 }
 for(size_t i=0;i<c->count;i++)if(c->entries[i]&&c->entries[i]->queued_readers)return 1;
 return 0;
}
int ssx3_renderer_grid_category_close(struct ssx3_renderer_grid_cache *cache,unsigned category)
{
 if(ssx3_renderer_grid_category_has_readers(cache,category))return 0;
 struct ssx3_renderer_grid_category *c=&cache->category[category];
 for(size_t i=0;i<c->count;i++)if(c->entries[i])c->entries[i]->asset_key=UINT32_MAX;
 free(c->entries);c->entries=NULL;c->count=0;c->admitted=0;return 1;
}
int ssx3_renderer_grid_cache_close(struct ssx3_renderer_grid_cache *cache)
{
 if(!cache||cache->queued_readers)return 0;
 if(cache->world) {
  if(cache->world->renderer&&cache->world->renderer->grid_geometry==&cache->geometry)
   cache->world->renderer->grid_geometry=NULL;
  if(cache->world->geometry_group==&cache->group)cache->world->geometry_group=NULL;
 }
 if(!grid_queue_clear(cache))return 0;
 for(unsigned i=0;i<64;i++)if(!ssx3_renderer_grid_category_close(cache,i))return 0;
 ssx3_renderer_grid_normals_release(&cache->normal_owner);
 free(cache->queue_entries);free(cache->vertices.bytes);free(cache->indices);free(cache->entries);
 memset(cache,0,sizeof *cache);
 return 1;
}
int ssx3_renderer_grid_cache_retain_reader(struct ssx3_renderer_grid_cache *cache,struct ssx3_renderer_grid_cache_entry *entry)
{
 if(!cache||!cache->entries||!entry||cache->entry_count>SIZE_MAX/sizeof *entry||
    (uintptr_t)entry<(uintptr_t)cache->entries||
    (uintptr_t)entry-(uintptr_t)cache->entries>=cache->entry_count*sizeof *entry||
    ((uintptr_t)entry-(uintptr_t)cache->entries)%sizeof *entry||
    cache->queued_readers==SIZE_MAX||entry->queued_readers==SIZE_MAX)return 0;
 ++cache->queued_readers;++entry->queued_readers;return 1;
}
void ssx3_renderer_grid_cache_release_reader(struct ssx3_renderer_grid_cache *cache,struct ssx3_renderer_grid_cache_entry *entry)
{if(cache&&entry&&cache->queued_readers&&entry->queued_readers){--cache->queued_readers;--entry->queued_readers;}}
int ssx3_renderer_grid_cache_key_has_readers(const struct ssx3_renderer_grid_cache *cache,uint32_t key)
{
 unsigned category=key&255u;size_t index=key>>8;
 if(!cache)return 0;
 if(cache->group.entry_count>cache->queue_capacity||(cache->group.entry_count&&!cache->queue_entries))return 1;
 for(size_t i=0;i<cache->group.entry_count;i++){
  const struct ssx3_renderer_grid_patch *patch=(const void *)cache->queue_entries[i].object;
  if(patch&&patch->resource_key==key)return 1;
 }
 if(category>=64||index>=cache->category[category].count||!cache->category[category].entries)return 0;
 const struct ssx3_renderer_grid_cache_entry *entry=cache->category[category].entries[index];
 return entry&&entry->asset_key==key&&entry->queued_readers!=0;
}
int ssx3_renderer_grid_category_open(struct ssx3_renderer_grid_cache *cache,unsigned category,size_t count,
 const float (*normal_table)[3],size_t normal_count)
{
 if(!cache||category>=64||cache->category[category].admitted||count>INT16_MAX||
    (!normal_table&&normal_count))return 0;
 if(!count){cache->category[category].admitted=1;return 1;}
 struct ssx3_renderer_grid_cache_entry **entries=calloc(count,sizeof *entries);
 if(!entries)return 0;
 cache->category[category].entries=entries;cache->category[category].count=count;
 cache->category[category].admitted=1;
 cache->normal_table=normal_table;cache->normal_count=normal_count;
 return 1;
}
struct ssx3_renderer_grid_cache_entry *ssx3_renderer_grid_cache_find(
 struct ssx3_renderer_grid_cache *cache,uint32_t key)
{
 unsigned category=key&255u;size_t index=key>>8;
 if(!cache||category>=64||index>=cache->category[category].count)return NULL;
 struct ssx3_renderer_grid_cache_entry *e=cache->category[category].entries[index];
 if(!e)return NULL;
 e->previous->next=e->next;e->next->previous=e->previous;
 e->previous=cache->ring.previous;e->next=&cache->ring;
 cache->ring.previous->next=e;cache->ring.previous=e;
 return e;
}
int ssx3_renderer_grid_cache_lookup(const struct ssx3_renderer_grid_cache *cache,uint32_t key,int32_t *first_vertex)
{
 unsigned category=key&255u;size_t index=key>>8;
 if(!cache||!first_vertex||category>=64||index>=cache->category[category].count)return 0;
 const struct ssx3_renderer_grid_cache_entry *entry=cache->category[category].entries[index];
 if(!entry)return 0;
 *first_vertex=entry->asset_key==UINT32_MAX?-1:(int32_t)entry->range.first_vertex;
 return 1;
}
int ssx3_renderer_grid_cache_bind(struct ssx3_renderer_grid_cache *cache,struct ssx3_renderer *renderer)
{
 if(!cache||!renderer||!cache->vertices.bytes||!cache->indices||!cache->entry_count)return 0;
 renderer->grid_geometry=&cache->geometry;return 1;
}
void ssx3_renderer_grid_cache_unbind(struct ssx3_renderer_grid_cache *cache,struct ssx3_renderer *renderer)
{
 if(cache&&renderer&&renderer->grid_geometry==&cache->geometry)renderer->grid_geometry=NULL;
}
static double fade_product(struct ssx3_renderer_grid_cache *cache)
{
 return ssx3_native_pc24_mul_extended(
  ssx3_native_pc24_load_extended(cache->fade_input),cache->world->grid_fade_scale);
}
void ssx3_renderer_grid_set_fade(struct ssx3_renderer_grid_cache *cache,float value)
{
 cache->fade_input=value;
}
void ssx3_renderer_grid_prepare_basis(struct ssx3_render_world *world)
{
 if(!world->grid_basis_dirty)return;
 float t=0.0f;
 for(unsigned i=0;i<8;i++) {
  float square=ssx3_native_original_mul_f32(t,t);
  float cube=ssx3_native_original_mul_f32(square,t);
  float next=ssx3_native_original_add_f32(t,0x1.24924ap-3f);
  world->grid_basis[i][0]=cube;world->grid_basis[i][1]=square;
  world->grid_basis[i][2]=t;world->grid_basis[i][3]=1.0f;
  for(unsigned lane=0;lane<4;lane++) {
   world->grid_basis_powers[i][0][lane]=cube;
   world->grid_basis_powers[i][1][lane]=square;
   world->grid_basis_powers[i][2][lane]=t;
  }
  t=next;
 }
 world->grid_basis_dirty=0;
}
void ssx3_renderer_grid_evaluate_positions(struct ssx3_render_world *world,
 void *destination,const float coefficients[4][4][4])
{
 ssx3_renderer_grid_prepare_basis(world);
 unsigned char *vertices=destination;
 for(unsigned i=0;i<8;i++) {
  __m128 projected[4];
  for(unsigned k=0;k<4;k++) {
   const float *basis=world->grid_basis[i];
   __m128 a=_mm_mul_ps(_mm_set1_ps(basis[0]),_mm_loadu_ps(coefficients[k][0]));
   __m128 b=_mm_mul_ps(_mm_set1_ps(basis[1]),_mm_loadu_ps(coefficients[k][1]));
   __m128 c=_mm_mul_ps(_mm_set1_ps(basis[2]),_mm_loadu_ps(coefficients[k][2]));
   __m128 d=_mm_mul_ps(_mm_set1_ps(basis[3]),_mm_loadu_ps(coefficients[k][3]));
   projected[k]=_mm_add_ps(_mm_add_ps(_mm_add_ps(a,b),c),d);
  }
  for(unsigned j=0;j<8;j++) {
   __m128 a=_mm_mul_ps(_mm_loadu_ps(world->grid_basis_powers[j][0]),projected[0]);
   __m128 b=_mm_mul_ps(_mm_loadu_ps(world->grid_basis_powers[j][1]),projected[1]);
   __m128 c=_mm_mul_ps(_mm_loadu_ps(world->grid_basis_powers[j][2]),projected[2]);
   __m128 result=_mm_add_ps(_mm_add_ps(_mm_add_ps(a,projected[3]),b),c);
   float value[4];_mm_storeu_ps(value,result);
   /* The fourth written lane is the first UV word in the source stream.
    * memcpy avoids crossing a C subarray boundary while preserving its bits. */
   memcpy(vertices+((size_t)j*8u+i)*36u,value,sizeof value);
  }
 }
}
void ssx3_renderer_grid_copy_normals(void *destination,
 const int16_t normal_indices[8][8],const float (*normals)[3])
{
 if(!normals)return;
 unsigned char *vertices=destination;
 for(unsigned row=0;row<8;row++)for(unsigned col=0;col<8;col++)
  memcpy(vertices+((size_t)row*8u+col)*36u+20u,
   normals[normal_indices[col][row]],3u*sizeof(float));
}
static float grid_read_float(const unsigned char *vertex,unsigned offset)
{float value;memcpy(&value,vertex+offset,sizeof value);return value;}
static const unsigned grid_edges[4][8]={
 {0,1,2,3,4,5,6,7},{56,57,58,59,60,61,62,63},
 {0,8,16,24,32,40,48,56},{7,15,23,31,39,47,55,63}
};
static const float grid_edge_tolerance=0.125f;
static int grid_match_edge(unsigned char *vertices,const unsigned *edge,
 const unsigned char *other,const unsigned *candidate,unsigned flip)
{
 for(unsigned i=0;i<8;i++){
  const unsigned char *a=vertices+36u*edge[i],*b=other+36u*candidate[i^flip];
  for(unsigned offset=0;offset<12;offset+=4){
   float delta=grid_read_float(a,offset)-grid_read_float(b,offset);
   if(!(delta>=-grid_edge_tolerance&&delta<=grid_edge_tolerance))return 0;
  }
 }
 for(unsigned i=0;i<8;i++)
  memcpy(vertices+36u*edge[i],other+36u*candidate[i^flip],3u*sizeof(float));
 return 1;
}
static void grid_edge_bounds(struct ssx3_renderer_grid_cache_entry *entry,const unsigned char *vertices)
{
 for(unsigned i=0;i<4;i++){
  float a=grid_read_float(vertices,36u*grid_edges[i][0]);
  float b=grid_read_float(vertices,36u*grid_edges[i][7]);
  entry->edge_min_x[i]=a<b?a:b;
 }
}
static void grid_join_edges(const struct ssx3_renderer_grid_cache *cache,
 struct ssx3_renderer_grid_cache_entry *entry,unsigned char *vertices)
{
 grid_edge_bounds(entry,vertices);
 const __m128 tolerance=_mm_set1_ps(grid_edge_tolerance);
 unsigned joined=0;
 for(size_t slot=0;slot<cache->entry_count&&joined!=15u;slot++){
  const struct ssx3_renderer_grid_cache_entry *neighbor=&cache->entries[slot];
  if(neighbor==entry||neighbor->asset_key==UINT32_MAX)continue;
  __m128 bounds=_mm_loadu_ps(neighbor->edge_min_x);
  for(unsigned i=0;i<4;i++){
   if(joined&(1u<<i))continue;
   __m128 delta=_mm_sub_ps(bounds,_mm_set1_ps(entry->edge_min_x[i]));
   unsigned matches=(unsigned)_mm_movemask_ps(_mm_cmple_ps(_mm_andnot_ps(_mm_set1_ps(-0.0f),delta),tolerance));
   if(!matches)continue;
   const unsigned char *other=cache->vertices.bytes+(size_t)neighbor->range.first_vertex*36u;
   for(unsigned j=0;j<4;j++)if(matches&(1u<<j)){
    if(grid_match_edge(vertices,grid_edges[i],other,grid_edges[j],0)||
       grid_match_edge(vertices,grid_edges[i],other,grid_edges[j],7)){
     joined|=1u<<i;
     break;
    }
   }
  }
 }
 if(joined)grid_edge_bounds(entry,vertices);
}
static uint16_t grid_read_short(const unsigned char *vertex,unsigned offset)
{uint16_t value;memcpy(&value,vertex+offset,sizeof value);return value;}
static void grid_write_float(unsigned char *vertex,unsigned offset,float value)
{memcpy(vertex+offset,&value,sizeof value);}
static void grid_write_short(unsigned char *vertex,unsigned offset,uint16_t value)
{memcpy(vertex+offset,&value,sizeof value);}
static uint16_t grid_lightmap_value(float origin,float extent,int add_extent)
{
 double value=ssx3_native_pc24_load_extended(add_extent?extent:origin);
 if(add_extent)value=ssx3_native_pc24_add_memory_extended(value,origin);
 return (uint16_t)ssx3_native_pc24_integer_low_word(
  ssx3_native_pc24_mul_extended(value,32768.0f));
}
static void grid_interpolate_uv(unsigned char *vertices,unsigned start,unsigned end)
{
 unsigned char *first=vertices+(size_t)start*36u,*last=vertices+(size_t)end*36u;
 float inverse=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(1.0f),7.0f);
 uint32_t stride=ssx3_native_pc24_integer_low_word(
  ssx3_native_pc24_mul_pair_extended((float)(end-start),inverse));
 float delta_v=ssx3_native_original_sub_mul_f32(grid_read_float(last,16),grid_read_float(first,16),inverse);
 float delta_u=ssx3_native_original_sub_mul_f32(grid_read_float(last,12),grid_read_float(first,12),inverse);
 uint16_t x=grid_read_short(first,32),y=grid_read_short(first,34);
 int32_t dx=(int32_t)grid_read_short(last,32)-(int32_t)x;
 int32_t dy=(int32_t)grid_read_short(last,34)-(int32_t)y;
 uint32_t step_x=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended((float)dx,inverse));
 uint32_t step_y=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended((float)dy,inverse));
 float u=grid_read_float(first,12),v=grid_read_float(first,16);
 for(unsigned i=0;i<7;i++) {
  u=ssx3_native_original_add_f32(u,delta_u);
  x=(uint16_t)(x+step_x);y=(uint16_t)(y+step_y);
  unsigned char *vertex=vertices+((size_t)start+(size_t)(i+1u)*stride)*36u;
  grid_write_float(vertex,12,u);grid_write_short(vertex,32,x);grid_write_short(vertex,34,y);
  v=ssx3_native_original_add_f32(v,delta_v);
  grid_write_float(vertex,16,v);
 }
}
void ssx3_renderer_grid_generate_uv(void *destination,const struct ssx3_renderer_grid_patch_uv *source)
{
 unsigned char *vertices=destination;
 static const unsigned target[4]={0,7,56,63};
 static const unsigned corner[4]={0,2,1,3};
 for(unsigned i=0;i<4;i++) {
  unsigned char *v=vertices+(size_t)target[i]*36u;
  memcpy(v+12,source->corner[corner[i]],2u*sizeof(float));
  grid_write_short(v,32,grid_lightmap_value(source->lightmap_origin[0],source->lightmap_extent[0],i&1));
  grid_write_short(v,34,grid_lightmap_value(source->lightmap_origin[1],source->lightmap_extent[1],i&2));
 }
 grid_interpolate_uv(vertices,0,7);
 grid_interpolate_uv(vertices,56,63);
 for(unsigned col=0;col<8;col++)grid_interpolate_uv(vertices,col,56+col);
}
static int decode_patch(struct ssx3_renderer_grid_patch *out,const void *data,size_t size,
 uint16_t world_texture_base)
{
 if(!out||!data||size<0x1bau)return 0;
 const unsigned char *bytes=data;
 struct ssx3_renderer_grid_patch patch={0};
 memcpy(&patch.geometry.flags,bytes+0x0c,sizeof patch.geometry.flags);
 memcpy(&patch.spatial.kind,bytes+0x08,sizeof patch.spatial.kind);
 memcpy(patch.geometry.minimum,bytes+0x180,sizeof patch.geometry.minimum);
 memcpy(patch.geometry.maximum,bytes+0x18c,sizeof patch.geometry.maximum);
 memcpy(&patch.resource_key,bytes+0x1a8,sizeof patch.resource_key);
 patch.surface_category=bytes[0x1ad];
 memcpy(&patch.surface_index,bytes+0x1ae,sizeof patch.surface_index);
 memcpy(patch.texture_selector,bytes+0x1b4,sizeof patch.texture_selector);
 uint16_t adjusted;memcpy(&adjusted,&patch.texture_selector[1],sizeof adjusted);
 adjusted=(uint16_t)(adjusted+world_texture_base);
 memcpy(&patch.texture_selector[1],&adjusted,sizeof adjusted);
 memcpy(patch.uv.lightmap_origin,bytes+0x10,2u*sizeof(float));
 memcpy(patch.uv.lightmap_extent,bytes+0x18,2u*sizeof(float));
 memcpy(patch.uv.corner,bytes+0x20,sizeof patch.uv.corner);
 memcpy(patch.coefficients,bytes+0x40,sizeof patch.coefficients);
 memcpy(patch.draw_sphere,bytes+0x140,sizeof patch.draw_sphere);
 memcpy(patch.draw_detail,bytes+0x150,sizeof patch.draw_detail);
 patch.has_normal_indices=size>=0x23au;
 if(patch.has_normal_indices)for(unsigned col=0;col<8;col++)for(unsigned row=0;row<8;row++) {
  int16_t index;memcpy(&index,bytes+0x1ba+col*16u+row*2u,sizeof index);
  patch.normal_indices[col][row]=index;
 }
 *out=patch;return 1;
}
int ssx3_renderer_grid_patch_create(struct ssx3_renderer_grid_patch **out,
 const void *data,size_t size,uint16_t world_texture_base)
{
 if(!out||*out)return 0;
 struct ssx3_renderer_grid_patch *patch=malloc(sizeof *patch);
 if(!patch)return 0;
 if(!decode_patch(patch,data,size,world_texture_base)){free(patch);return 0;}
 atomic_init(&patch->native_references,1);patch->actor_stopped=0;*out=patch;return 1;
}
int ssx3_renderer_grid_patch_retain_existing(struct ssx3_renderer_grid_patch *patch)
{
 if(!patch)return 0;
 size_t n=atomic_load_explicit(&patch->native_references,memory_order_relaxed);
 do {if(!n||n==SIZE_MAX)return 0;}
 while(!atomic_compare_exchange_weak_explicit(&patch->native_references,&n,n+1,
  memory_order_relaxed,memory_order_relaxed));
 return 1;
}
int ssx3_renderer_grid_patch_retain_new(struct ssx3_renderer_grid_patch *patch)
{
 return patch&&!patch->actor_stopped&&ssx3_renderer_grid_patch_retain_existing(patch);
}
void ssx3_renderer_grid_patch_stop(struct ssx3_renderer_grid_patch *patch)
{
 if(patch){patch->actor_stopped=1;ssx3_world_placement_hints_clear_patch(patch);}
}
void ssx3_renderer_grid_patch_release(struct ssx3_renderer_grid_patch **slot)
{
 if(!slot||!*slot)return;
 struct ssx3_renderer_grid_patch *patch=*slot;*slot=NULL;
 if(atomic_fetch_sub_explicit(&patch->native_references,1,memory_order_acq_rel)==1){
  ssx3_world_placement_hints_clear_patch(patch);free(patch);
 }
}
struct ssx3_renderer_grid_cache_entry *ssx3_renderer_grid_cache_resolve(
 struct ssx3_renderer_grid_cache *cache,uint32_t key,
 const struct ssx3_renderer_grid_patch *patch,const int16_t texture_selector[3])
{
 if(!cache||!cache->world||!cache->entries||!cache->vertices.bytes)return NULL;
 unsigned category=key&255u;size_t index=key>>8;
 if(category>=64||index>=cache->category[category].count)return NULL;
 struct ssx3_renderer_grid_cache_entry *entry=ssx3_renderer_grid_cache_find(cache,key);
 if(entry)return entry;
 if(!patch||!texture_selector)return NULL;
 /* The selected manager table is live, and can change when another category
  * is admitted. Validate the entire source span at this operation boundary. */
 if(cache->normal_table&&!patch->has_normal_indices)return NULL;
 if(cache->normal_table)for(unsigned col=0;col<8;col++)for(unsigned row=0;row<8;row++) {
  int16_t n=patch->normal_indices[col][row];
  if(n<0||(size_t)n>=cache->normal_count)return NULL;
 }
 entry=cache->ring.next;
 /* The selected source LRU slot cannot be overwritten while a bank owns
  * its range and vertices. Preserve source selection and decline admission. */
 if(entry->queued_readers)return NULL;
 if(entry->asset_key!=UINT32_MAX) {
  unsigned old_category=entry->asset_key&255u;size_t old_index=entry->asset_key>>8;
  cache->category[old_category].entries[old_index]=NULL;
 }
 entry->asset_key=key;cache->category[category].entries[index]=entry;
 memcpy(entry->texture_selector,texture_selector,sizeof entry->texture_selector);
 cache->group.mapped=1;
 void *vertices=cache->vertices.bytes+(size_t)entry->range.first_vertex*36u;
 ssx3_renderer_grid_evaluate_positions(cache->world,vertices,patch->coefficients);
 grid_join_edges(cache,entry,vertices);
 ssx3_renderer_grid_copy_normals(vertices,patch->normal_indices,cache->normal_table);
 ssx3_renderer_grid_generate_uv(vertices,&patch->uv);
 /* The source promotes the selected slot only after generating its bytes. */
 return ssx3_renderer_grid_cache_find(cache,key);
}
static float source_fade(struct ssx3_renderer_grid_cache *cache)
{
 enum ssx3_numeric_order first=ssx3_native_pc24_compare_registers(fade_product(cache),0.0);
 if(first!=SSX3_NUM_LESS) {
  float product=ssx3_native_pc24_store_extended(fade_product(cache));
  if(ssx3_native_original_compare_f32(255.0f,product)==SSX3_NUM_LESS)return 255.0f;
 }
 if(ssx3_native_pc24_compare_registers(fade_product(cache),0.0)==SSX3_NUM_LESS)return 0.0f;
 return ssx3_native_pc24_store_extended(fade_product(cache));
}
int ssx3_renderer_grid_enqueue(struct ssx3_renderer_grid_cache *cache,struct ssx3_renderer *r,
 struct ssx3_renderer_grid_patch *patch,uint32_t mask)
{
 if(!cache||!cache->world||!r||!r->globals||!r->current_draw_state||!patch)return 0;
 if(r->native_error)return 0;
 if(r->globals->geometry_chain_disabled)return 1;
 if(cache->group.entry_count>=cache->queue_capacity||!cache->queue_entries)return 0;
 size_t index=cache->group.entry_count;
 struct ssx3_native_geometry_entry *entry=&cache->queue_entries[index];
 if(!ssx3_renderer_grid_patch_retain_new(patch))return 0;
 uint32_t was_pending=cache->group.pending;cache->group.pending=1;
 struct ssx3_renderer_grid_patch *previous=(void *)entry->object;
 entry->object=&patch->geometry;
 uint32_t bits=mask&0x08080808u;
 entry->grid_index=(uint8_t)(((bits>>24)|(bits>>17)|(bits>>10)|(bits>>3))&15u);
 entry->layer=r->command_layer;
 entry->priority_class=(uint8_t)((r->current_draw_state->sort_mode>>26)&63u);
 entry->record_mode=(uint8_t)ssx3_renderer_select_state_snapshot(r);
 if(r->native_error){cache->group.pending=was_pending;entry->object=previous?&previous->geometry:NULL;ssx3_renderer_grid_patch_release(&patch);return 0;}
 ssx3_renderer_grid_patch_release(&previous);
 entry->priority=(uint8_t)(uint32_t)ssx3_float_to_game_int(source_fade(cache));
 ++cache->group.entry_count;
 return 1;
}
