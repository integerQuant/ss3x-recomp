#include "scene/mesh/strip_producer.h"
#include "rendering/buffers/buffer_groups.h"
#include <stdlib.h>
#include <string.h>

/* 1C5F6F allocates the three frame instance banks before the command pool. */
int ssx3_renderer_mesh_strip_instances_open(struct ssx3_renderer *r)
{
 if (!r || r->mesh_strip_instances[0]) return 0;
 struct ssx3_mesh_strip_instance *instances=malloc(3u*256u*sizeof *instances);
 if (!instances) return 0;
 for (unsigned i=0;i<3;i++) r->mesh_strip_instances[i]=instances+i*256;
 return 1;
}
/* 1C67B0 initializes the 256 resource wrappers in each frame bank, after
 * command-pool construction. The underlying attribute values stay intact. */
void ssx3_renderer_mesh_strip_instances_initialize(struct ssx3_renderer *r)
{
 for (unsigned i=0;i<256;i++)for(unsigned bank=0;bank<3;bank++) {
  struct ssx3_mesh_strip_instance *instance=&r->mesh_strip_instances[bank][i];
  instance->backing.bytes=(unsigned char *)instance->uv_offset;
  instance->backing.size=144;
  instance->wrapper.backing=&instance->backing;
 }
}
void ssx3_renderer_mesh_strip_instances_close(struct ssx3_renderer *r)
{
 if (!r) return;
 free(r->mesh_strip_instances[0]);
 for(unsigned i=0;i<3;i++) r->mesh_strip_instances[i]=NULL;
 r->mesh_strip_instances_used=0;
}
int ssx3_renderer_mesh_strip_pools_open(struct ssx3_renderer *r)
{
 if (!r || r->mesh_strip_pools[0]) return 0;
 struct ssx3_mesh_strip_command *commands=calloc(512,sizeof *commands);
 if (!commands) return 0;
 for (unsigned i=0;i<512;i++) commands[i].base.ops=&ssx3_mesh_strip_command_ops;
 r->mesh_strip_pools[0]=commands;r->mesh_strip_pools[1]=commands+256;
 return 1;
}
void ssx3_renderer_mesh_strip_pools_close(struct ssx3_renderer *r)
{
 if (!r) return;
 free(r->mesh_strip_pools[0]);
 r->mesh_strip_pools[0]=r->mesh_strip_pools[1]=r->mesh_strip_cursor=NULL;
}
void ssx3_renderer_mesh_strip_instances_reset(struct ssx3_renderer *r)
{r->mesh_strip_instances_used=0;}
static void transpose(float out[16],const float in[16])
{
 for(unsigned y=0;y<4;y++)for(unsigned x=0;x<4;x++)out[4*y+x]=in[4*x+y];
}

/* 1C52E0 constructs a single zigzag strip spanning adjacent rows. All
 * vertex and index storage is genuine renderer-owned CPU backing. */
int ssx3_native_mesh_strip_drawable_open(struct ssx3_mesh_strip_drawable *d,
 struct ssx3_renderer *r,int32_t columns,int32_t rows)
{
 if(!d || !r || d->renderer || columns<=0 || rows<2)return 0;
 uint64_t vertex_count=(uint64_t)(uint32_t)columns*(uint32_t)rows;
 uint64_t index_count=(uint64_t)(uint32_t)columns*((uint32_t)rows-1u)*2u;
 /* Original allocation-size products are 32-bit. Refuse wrapped source
  * extents until the allocator's wrapped cases have real native owners. */
 if(vertex_count>(uint64_t)UINT16_MAX+1u || vertex_count>UINT32_MAX/24u || index_count>UINT32_MAX/2u ||
    vertex_count>SIZE_MAX/24u || index_count>SIZE_MAX/2u)return 0;
 d->renderer=r;d->columns=columns;d->rows=rows;d->selection=-1;d->swap_pending=0;
 d->index_count=(uint32_t)index_count;
 d->index_storage.bytes=malloc((size_t)index_count*2u);
 if(!d->index_storage.bytes){ssx3_renderer_native_fail(r);return 0;}
 d->index_storage.size=(size_t)index_count*2u;
 d->owned_index.backing=&d->index_storage;d->index_owner=&d->owned_index;
 d->indices=(const uint16_t *)d->index_storage.bytes;
 uint32_t id=UINT32_MAX;
 int opened=ssx3_renderer_buffer_group_open(r,(size_t)vertex_count*24u,1,&id);
 if(id!=UINT32_MAX){d->group_id=id;d->group_owned=1;}
 if(!opened){ssx3_renderer_native_fail(r);return 0;}
 uint16_t *indices=(uint16_t *)d->index_storage.bytes;
 size_t written=0;
 for(int32_t y=0;y<rows-1;y++) for(int32_t x=0;x<columns;x++) {
  uint32_t column=(uint32_t)((y&1)?columns-1-x:x);
  indices[written++]=(uint16_t)((uint32_t)y*(uint32_t)columns+column);
  indices[written++]=(uint16_t)(((uint32_t)y+1u)*(uint32_t)columns+column);
 }
 return 1;
}
int ssx3_native_mesh_strip_drawable_close(struct ssx3_mesh_strip_drawable *d)
{
 if(!d || !d->renderer)return 0;
 /* 1C2330 frees index backing before disposing its renderer group. */
 free(d->index_storage.bytes);
 d->index_storage=(struct ssx3_native_stream){0};d->owned_index.backing=NULL;
 d->index_owner=NULL;d->indices=NULL;
 if(d->group_owned && !ssx3_renderer_buffer_group_close(d->renderer,d->group_id))return 0;
 d->group_owned=0;d->renderer=NULL;
 return 1;
}

/* 1CF790. The caller's real index owner and the renderer's frame instances
 * remain live until the queued draw copies them. Producer and traversal are
 * serialized by their actual actor; attachment precedes payload filling. */
void ssx3_native_produce_mesh_strip(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
                                    const struct ssx3_mesh_strip_input *in)
{
 if (r->globals->mesh_disable_flags&1u) return;
 if (!in || !in->transform || !in->indices || !in->index_owner ||
     in->sample_count>SSX3_MESH_STRIP_SAMPLE_CAPACITY || (in->sample_count&&!in->sample) ||
     !r->mesh_strip_pools[0] || !r->mesh_strip_cursor ||
     r->mesh_strip_cursor>=r->mesh_strip_pools[0]+512) {
  ssx3_renderer_native_fail(r);return;
 }
 struct ssx3_mesh_strip_command *command=r->mesh_strip_cursor++;
 struct ssx3_render_state snapshot=*r->current_draw_state;
 snapshot.texture_id[0]=in->texture_selector;
 struct ssx3_command_record *record=ssx3_command_bank_submit(r,banks,&command->base,&snapshot);
 if (!record) {ssx3_renderer_native_fail(r);return;}
 /* 1C2960 reloads the live frame after the record's state selection. */
 int32_t frame=r->frame_number%3;
 if (frame<0 || !r->mesh_strip_instances[frame] || r->mesh_strip_instances_used>=256) {
  ssx3_renderer_native_fail(r);return;
 }
 struct ssx3_mesh_strip_instance *instance=&r->mesh_strip_instances[frame][r->mesh_strip_instances_used++];
 command->secondary=(struct ssx3_buffer_slice){&instance->wrapper,0,144};
 float intermediate[16],final[16];
 ssx3_matrix_multiply(intermediate,r->second_transform,in->transform);
 ssx3_matrix_multiply(final,r->first_transform,intermediate);
 transpose(instance->final_rows,final);
 transpose(instance->intermediate_rows,intermediate);
 if (in->uv_offset) {
  instance->uv_offset[0]=in->uv_offset[0];instance->uv_offset[1]=in->uv_offset[1];
  instance->uv_offset[2]=instance->uv_offset[3]=0;
 } else memcpy(instance->uv_offset,r->owner->world->zero_vector,16);
 command->index_count=in->index_count;command->indices=in->indices;
 command->index_owner=in->index_owner;command->primary_group=in->group_id;
 command->primary_selection=in->selection;
 command->sample_count=in->sample_count;
 if(in->sample_count)memcpy(command->sample,in->sample,in->sample_count*sizeof command->sample[0]);
 r->glyph_draw_count+=in->index_count-2u;
}

/* 1BB5E0 updates the drawable's double-buffer selection before it enters the
 * producer, even when the producer's process-wide disable flag is set. */
void ssx3_native_mesh_strip_draw(struct ssx3_mesh_strip_drawable *drawable,
 int16_t texture_selector,const float transform[16],const float *uv_offset)
{
 ssx3_native_mesh_strip_draw_sample(drawable,texture_selector,transform,uv_offset,NULL,0);
}
void ssx3_native_mesh_strip_draw_sample(struct ssx3_mesh_strip_drawable *drawable,int16_t texture_selector,
 const float transform[16],const float *uv_offset,const float (*sample)[3],uint32_t count)
{
 if (drawable->swap_pending) {
  drawable->selection=drawable->selection==0;
  drawable->swap_pending=0;
 }
 struct ssx3_renderer *r=drawable->renderer;
 const struct ssx3_mesh_strip_input input={
  .texture_selector=texture_selector,.index_count=drawable->index_count,
  .indices=drawable->indices,.index_owner=drawable->index_owner,
  .transform=transform,.uv_offset=uv_offset,.group_id=drawable->group_id,
  .selection=drawable->selection,.sample=sample,.sample_count=count};
 ssx3_native_produce_mesh_strip(r,&r->owner->commands,&input);
}

/* 1C54A0 writes only xyz in the buffer opposite the current selection.
 * The actor owns both backings and serializes mutation with any active draw
 * copy. A queued later draw continues to observe the live backing;
 * the next drawable operation performs the original pending swap. */
static struct ssx3_native_stream *update_target(struct ssx3_mesh_strip_drawable *d,size_t *count)
{
 d->swap_pending=1;
 if (!d->renderer->buffer_groups || d->group_id>=512) return NULL;
 unsigned target=d->selection==0?1u:0u;
 struct ssx3_native_stream *stream=d->renderer->buffer_groups[d->group_id].slots[target].backing;
 if (!stream || !stream->bytes) return NULL;
 *count=0;
 if (d->rows>0 && d->columns>0) {
  if ((size_t)d->rows>SIZE_MAX/(size_t)d->columns) return NULL;
  *count=(size_t)d->rows*(size_t)d->columns;
 }
 if (*count>stream->size/24u) return NULL;
 return stream;
}
int ssx3_native_mesh_strip_update_positions(struct ssx3_mesh_strip_drawable *d,
                                            const float *positions,size_t source_bytes)
{
 size_t count;struct ssx3_native_stream *stream=update_target(d,&count);
 if (!stream || (count && !positions) || count>source_bytes/12u) return 0;
 const unsigned char *source=(const unsigned char *)positions;
 for (size_t i=0;i<count;i++) for(unsigned word=0;word<3;word++) {
  uint32_t value;memcpy(&value,source+i*12u+word*4u,4);
  memcpy(stream->bytes+i*24u+word*4u,&value,4);
 }
 return 1;
}

/* 1C5550 updates just the two source texture coordinates, in word order. */
int ssx3_native_mesh_strip_update_uv(struct ssx3_mesh_strip_drawable *d,
                                    const float *uv,size_t source_bytes)
{
 size_t count;struct ssx3_native_stream *stream=update_target(d,&count);
 if (!stream || (count && !uv) || count>source_bytes/8u) return 0;
 const unsigned char *source=(const unsigned char *)uv;
 for(size_t i=0;i<count;i++)for(unsigned word=0;word<2;word++) {
  uint32_t value;memcpy(&value,source+i*8u+word*4u,4);
  memcpy(stream->bytes+i*24u+16u+word*4u,&value,4);
 }
 return 1;
}

/* 1C5600 writes position followed by four unclamped PC24 color conversions.
 * Input colors are ARGB floats and conversion order is R, A, G, B. */
int ssx3_native_mesh_strip_update_positions_colors(struct ssx3_mesh_strip_drawable *d,
 const float *positions,size_t position_bytes,const float *colors,size_t color_bytes)
{
 size_t count;struct ssx3_native_stream *stream=update_target(d,&count);
 if (!stream || (count && (!positions || !colors)) || count>position_bytes/12u ||
     count>color_bytes/16u) return 0;
 const unsigned char *p=(const unsigned char *)positions,*c=(const unsigned char *)colors;
 for(size_t i=0;i<count;i++) {
  for(unsigned word=0;word<3;word++) {
   uint32_t value;memcpy(&value,p+i*12u+word*4u,4);
   memcpy(stream->bytes+i*24u+word*4u,&value,4);
  }
  float value;uint32_t packed,component;
  memcpy(&value,c+i*16u+4,4);packed=ssx3_native_original_color_component(value)&255u;
  memcpy(&value,c+i*16u,4);component=ssx3_native_original_color_component(value);
  packed|=component<<8;packed<<=8;
  memcpy(&value,c+i*16u+8,4);packed|=ssx3_native_original_color_component(value)&255u;
  packed<<=8;memcpy(&value,c+i*16u+12,4);
  packed|=ssx3_native_original_color_component(value)&255u;
  memcpy(stream->bytes+i*24u+12,&packed,4);
 }
 return 1;
}

/* 1C5740 initializes all three buffers on the first update, then updates
 * only the buffer opposite the current selection on later updates. Source
 * evaluates color conversions separately for each initial buffer. */
int ssx3_native_mesh_strip_update_all(struct ssx3_mesh_strip_drawable *d,
 const float *positions,size_t position_bytes,const float *colors,size_t color_bytes,
 const float *uv,size_t uv_bytes)
{
 d->swap_pending=1;
 int initial=d->selection<0;
 if(initial)d->selection=1;
 if(!d->renderer->buffer_groups || d->group_id>=512)return 0;
 size_t count=0;
 if(d->rows>0 && d->columns>0) {
  if((size_t)d->rows>SIZE_MAX/(size_t)d->columns)return 0;
  count=(size_t)d->rows*(size_t)d->columns;
 }
 if((count && (!positions || !colors || !uv)) || count>position_bytes/12u ||
    count>color_bytes/16u || count>uv_bytes/8u)return 0;
 struct ssx3_native_buffer_group *group=&d->renderer->buffer_groups[d->group_id];
 struct ssx3_native_stream *target[3];unsigned n=initial?3u:1u;
 for(unsigned j=0;j<n;j++) {
  unsigned slot=initial?j:(d->selection==0?1u:0u);
  target[j]=group->slots[slot].backing;
  if(!target[j] || !target[j]->bytes || count>target[j]->size/24u)return 0;
 }
 const unsigned char *p=(const unsigned char *)positions,*c=(const unsigned char *)colors,*t=(const unsigned char *)uv;
 for(size_t i=0;i<count;i++)for(unsigned j=0;j<n;j++) {
  unsigned char *dst=target[j]->bytes+i*24u;
  for(unsigned word=0;word<3;word++) {
   uint32_t value;memcpy(&value,p+i*12u+word*4u,4);memcpy(dst+word*4u,&value,4);
  }
  float value;uint32_t packed,component;
  memcpy(&value,c+i*16u+4,4);packed=ssx3_native_original_color_component(value)&255u;
  memcpy(&value,c+i*16u,4);component=ssx3_native_original_color_component(value);
  packed|=component<<8;packed<<=8;
  memcpy(&value,c+i*16u+8,4);packed|=ssx3_native_original_color_component(value)&255u;
  packed<<=8;memcpy(&value,c+i*16u+12,4);
  packed|=ssx3_native_original_color_component(value)&255u;
  memcpy(dst+12,&packed,4);
  for(unsigned word=0;word<2;word++) {
   uint32_t bits;memcpy(&bits,t+i*8u+word*4u,4);memcpy(dst+16+word*4u,&bits,4);
  }
 }
 return 1;
}
