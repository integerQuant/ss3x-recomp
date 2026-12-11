#include "native_mesh_secondary_pool.h"
#include "native_mesh_secondary_shader.h"
#include "native_renderer_internal.h"
#include "native_graphics_owner.h"
#include "native_mesh_decode.h"
#include "native_menu_scene_lifetime.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* ARL admits only palette rows represented by this actual part. Integer
 * inspection avoids introducing floating-point exceptions on the game actor. */
static int palette_row_admitted(float value,unsigned count)
{
 uint32_t bits;memcpy(&bits,&value,sizeof bits);
 uint32_t absolute=bits&0x7fffffffu,exponent=absolute>>23;
 if(exponent==255u || ((bits>>31)!=0u && exponent!=0u))return 0;
 unsigned row=0;
 if(exponent>=127u) {
  unsigned shift=exponent-127u;if(shift>=8u)return 0;
  row=((absolute&0x7fffffu)|0x800000u)>>(23u-shift);
 }
 return row<count && count-row>=4u;
}

static int draw_part(struct ssx3_renderer *r,const struct ssx3_mesh_secondary_command *c,
                     const struct ssx3_mesh_part *part,size_t part_index,
                     const struct ssx3_native_stream *first,
                     const struct ssx3_native_stream *morph,size_t stride)
{
 if(part->palette_count<0 || part->palette_count>32 || part->index_count<=0 ||
    !part->palette_and_strip_indices ||
    (size_t)part->palette_count+(size_t)part->index_count>part->palette_and_strip_count ||
    !first || !first->bytes)return 0;
 if(!morph || !morph->bytes || part_index>=c->part_palette_count || !c->part_palettes)return 0;
 const struct ssx3_mesh_part_palette *palette=&c->part_palettes[part_index];
 if(palette->count!=(size_t)part->palette_count)return 0;
 struct ssx3_vk_mesh_secondary_uniforms uniforms={0};
 for(unsigned i=0;i<(unsigned)part->palette_count;i++)
  memcpy(&uniforms.palette_rows[i*4u],palette->matrices[i],16u*sizeof(float));
 const uint16_t *indices=part->palette_and_strip_indices+part->palette_count;
 uint32_t maximum=0;
 for(int i=0;i<part->index_count;i++)if(indices[i]>maximum)maximum=indices[i];
 size_t count=(size_t)maximum+1u;
 if(count>SIZE_MAX/sizeof(struct ssx3_vk_mesh_vertex))return 0;
 if(count>r->mesh_scratch_cap){
  struct ssx3_vk_mesh_vertex *grown=realloc(r->mesh_scratch,count*sizeof *grown);
  if(!grown)return 0;
  r->mesh_scratch=grown;r->mesh_scratch_cap=count;
 }
 struct ssx3_vk_mesh_vertex *vertices=r->mesh_scratch;
 int ok=ssx3_native_mesh_decode_vertices(vertices,count,first->bytes,
                                         first->size,morph->bytes,morph->size,stride);
 if(ok)for(int i=0;i<part->index_count;i++)
  if(!palette_row_admitted(vertices[indices[i]].palette_row,(unsigned)part->palette_count*4u)){ok=0;break;}
 if(ok) {
  memcpy(uniforms.final_transform,r->special_final_rows,sizeof uniforms.final_transform);
  memcpy(uniforms.viewport_scale,r->uploaded_viewport_scale,sizeof uniforms.viewport_scale);
  memcpy(uniforms.viewport_bias,r->uploaded_viewport_bias,sizeof uniforms.viewport_bias);
  uniforms.color_rgba[0]=c->draw_vector[1];uniforms.color_rgba[1]=c->draw_vector[2];
  uniforms.color_rgba[2]=c->draw_vector[3];uniforms.color_rgba[3]=c->draw_vector[0];
  struct ssx3_vk_runtime_draw_request request={0};
  ok=ssx3_renderer_draw_request(r,&request);
  if(ok) {
   request.vertices=vertices;request.vertex_count=(uint32_t)count;
   request.indices=indices;request.index_count=(uint32_t)part->index_count;
   request.vertex_layout=SSX3_VK_VERTEX_MESH_SECONDARY;
   request.fragment_kind=SSX3_VK_FRAGMENT_MESH_SECONDARY;
   request.mesh_secondary_uniforms=&uniforms;
   request.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
   const struct ssx3_graphics_material_inputs inputs={0};
   ok=ssx3_graphics_queue_draw(r->graphics,&request,&inputs);
  }
 }
 return ok;
}

static int load_mesh(struct ssx3_mesh_secondary_command *command,
 struct ssx3_menu_scene_lifetime **loan,struct ssx3_native_mesh **mesh)
{
 struct ssx3_menu_scene_lifetime *owner=command->scene_owner;
 if(!owner||!ssx3_menu_scene_lifetime_retain_existing(owner))return 0;
 struct ssx3_native_mesh *value=command->mesh;
 if(!value||value->lifetime!=owner){ssx3_menu_scene_lifetime_release(&owner);return 0;}
 *loan=owner;*mesh=value;return 1;
}
static void execute_secondary(struct ssx3_command *base,struct ssx3_renderer *r)
{
 struct ssx3_mesh_secondary_command *c=(struct ssx3_mesh_secondary_command *)base;
 struct ssx3_menu_scene_lifetime *first_loan=NULL,*morph_loan=NULL,*parts_loan=NULL,*count_loan=NULL;
 struct ssx3_native_mesh *mesh;
 if(r->native_error)return;
 if(r->alternate_transform_active) {
  ssx3_renderer_restore_standard_transform(r);r->alternate_transform_active=0;
  if(!ssx3_renderer_reset_derived_state(r))goto failed;
 }
 /* 1CD0F0/102/128 bind two live streams then capture the part base. */
 if(!load_mesh(c,&first_loan,&mesh))goto failed;
 const struct ssx3_native_stream *first=mesh->first_stream;
 if(!load_mesh(c,&morph_loan,&mesh))goto failed;
 if(mesh->morph.active>1)goto failed;
 const struct ssx3_native_stream *morph=c->morph_snapshot?ssx3_mesh_morph_snapshot_stream(c->morph_snapshot):mesh->second_stream[mesh->morph.active];
 size_t stride=mesh->morph.target_count?12u:0u;
 if(!load_mesh(c,&parts_loan,&mesh))goto failed;
 const struct ssx3_mesh_part *parts=mesh->parts;
 int32_t count=mesh->part_count;
 /* The captured part allocation is admitted for its original live extent.
  * A later replacement with a larger count needs a separate backing admission. */
 const int32_t admitted_count=count;
 if(count>0 && !parts)goto failed;
 for(int32_t i=0;i<count;) {
  const struct ssx3_mesh_part *part=&parts[i];
  int32_t texture=r->globals->mesh_base_texture_enabled?part->texture_selector[0]:0;
  if(!ssx3_renderer_bind_texture_selector(r,0,texture))goto failed;
  if(!draw_part(r,c,part,i,first,morph,stride))goto failed;
  ++i;
  /* Original reloads command.mesh after the draw but retains the original
   * part pointer. Protect this possibly replaced live mesh for its count. */
  if(!load_mesh(c,&count_loan,&mesh))goto failed;
  count=mesh->part_count;
  ssx3_menu_scene_lifetime_release(&count_loan);
  if(count>admitted_count)goto failed;
 }
 goto done;
failed:
 ssx3_renderer_native_fail(r);
done:
 ssx3_menu_scene_lifetime_release(&count_loan);
 ssx3_menu_scene_lifetime_release(&parts_loan);
 ssx3_menu_scene_lifetime_release(&morph_loan);
 ssx3_menu_scene_lifetime_release(&first_loan);
}
const struct ssx3_command_ops ssx3_mesh_secondary_command_ops={execute_secondary};
