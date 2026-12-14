#include "scene/spatial/patch.h"
#include "rendering/startup/graphics_owner.h"
#include "scene/patches/tile_registry.h"
#include "scene/patches/tile_asset.h"
#include <stdlib.h>
#include <string.h>

int ssx3_renderer_patch_pools_open(struct ssx3_renderer *r)
{
 if(r->patch_pools[0]||r->patch_pools[1])return 0;
 struct ssx3_patch_command *p=malloc(0xe10u*sizeof *p);if(!p)return 0;
 for(unsigned i=0;i<0xe10u;i++)p[i].base.ops=&ssx3_patch_command_ops;
 r->patch_pools[0]=p;r->patch_pools[1]=p+0x708;return 1;
}
void ssx3_renderer_patch_pools_close(struct ssx3_renderer *r)
{
 free(r->patch_pools[0]);r->patch_pools[0]=r->patch_pools[1]=NULL;r->patch_cursor=NULL;
 free(r->patch_scratch);r->patch_scratch=NULL;r->patch_scratch_cap=0;
}

/* A selected stream stays leased until the source changes either logical
 * key or finishes this chain. The registry may be rebound during a native
 * effect; same-key commands continue using the already selected backing. */
static int select_streams(const struct ssx3_patch_command *c,
 struct ssx3_patch_tile_asset **primary,struct ssx3_patch_tile_asset **normal,
 struct ssx3_patch_stream_selection *selected)
{
 struct ssx3_patch_tile_asset *p=ssx3_patch_tile_acquire_primary(c->tile);
 if(!p)return 0;
 struct ssx3_patch_tile_asset *n=c->variant>=0?
  ssx3_patch_tile_acquire_secondary(c->secondary_tile):ssx3_patch_tile_acquire_primary(c->tile);
 if(!n){ssx3_patch_tile_release(p);return 0;}
 if(*primary)ssx3_patch_tile_release(*primary);
 if(*normal)ssx3_patch_tile_release(*normal);
 *primary=p;*normal=n;selected->primary=&p->tile;selected->normal_color=&n->tile;
 return 1;
}

/* 1CC140's native command chain. The scene owns tile/strip/binding backings
 * through execution and the real Vulkan copy. Raster mutations are ordinary
 * native fields consumed by the corresponding draw, including the actual
 * ZERO/ONE prepass and EQUAL blended pass. No successful depth result or
 * missing material is synthesized here. */
static void execute_patch(struct ssx3_command *base,struct ssx3_renderer *r)
{
 struct ssx3_patch_command *head=(struct ssx3_patch_command *)base,*c=head;
 if(r->native_error)return;
 const struct ssx3_patch_tile_key *previous_tile=head->tile,*previous_secondary=head->secondary_tile;
 struct ssx3_patch_tile_asset *primary=NULL,*normal=NULL;
 struct ssx3_patch_stream_selection selected={0};
 if(!select_streams(head,&primary,&normal,&selected))goto failed;
 do {
  /* The source changes bases only on a logical key change. A variant-only
   * change keeps the previous stream-1 backing but changes its offset. */
  if(c->tile!=previous_tile||c->secondary_tile!=previous_secondary) {
   if(!select_streams(c,&primary,&normal,&selected))goto failed;
   previous_tile=c->tile;previous_secondary=c->secondary_tile;
  }
  if(c->variant<0) {
   r->uploaded_lighting=head->lighting;
   r->uploaded_lighting_valid=1;
  }
  struct ssx3_patch_group *group=c->group;
  if(!c->tile||!group||group->count<0||c->part>=(uint32_t)group->count||
   c->part>=group->admitted_count||!group->strips)goto failed;
  const struct ssx3_patch_strip *strip=group->strips[c->part];
  if(!strip||!strip->indices||strip->index_count>strip->admitted_index_count)goto failed;
  /* Only a negative variant uploads the chain head's ten lighting vectors.
   * Each draw still captures this command's own transform/UV inputs. */
  const struct ssx3_quadratic_lighting *light=c->variant<0?&head->lighting:NULL;
  struct ssx3_native_raster *raster=&r->graphics->raster;
  float parameters[4]={0,0,0,1};
  uint32_t blend_bits;memcpy(&blend_bits,&c->blend,sizeof blend_bits);
  VkBlendFactor source,destination;
  VkCompareOp depth;
  /* Source compares stored bits with 1.0, including its signed-zero behavior. */
  int prepassed=blend_bits!=0x3f800000u;
  if(prepassed) {
   source=raster->blend_source;destination=raster->blend_destination;depth=raster->depth_compare;
   raster->blend_source=VK_BLEND_FACTOR_ZERO;raster->blend_destination=VK_BLEND_FACTOR_ONE;
   if(!ssx3_renderer_bind_texture_selector(r,0,-1))goto failed;
   memcpy(r->primitive_parameters,parameters,sizeof parameters);
   if(!ssx3_renderer_submit_patch(r,c,strip,light,parameters,&selected,1))goto failed;
   raster->blend_source=VK_BLEND_FACTOR_SRC_ALPHA;raster->blend_destination=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
   raster->depth_compare=VK_COMPARE_OP_EQUAL;
  }
  /* Produced commands own the selected material at queue time. Direct native
   * commands retain their admitted backing and the original selector reads. */
  int32_t binding=strip->binding;
  if(binding<0||(size_t)binding>=c->binding_count)goto failed;
  const struct ssx3_patch_binding *selected_binding;
  if(c->binding_captured){if(c->captured_index!=binding)goto failed;selected_binding=&c->captured_binding;}
  else {if(!c->bindings||!c->bindings[binding])goto failed;selected_binding=c->bindings[binding];}
  if(!ssx3_renderer_bind_texture_selector(r,0,selected_binding->texture[0]))goto failed;
  binding=strip->binding;
  if(binding<0||(size_t)binding>=c->binding_count)goto failed;
  if(c->binding_captured){if(c->captured_index!=binding)goto failed;selected_binding=&c->captured_binding;}
  else {if(!c->bindings||!c->bindings[binding])goto failed;selected_binding=c->bindings[binding];}
  if(!ssx3_renderer_bind_texture_selector(r,1,selected_binding->texture[1]))goto failed;
  parameters[3]=c->blend;
  memcpy(r->primitive_parameters,parameters,sizeof parameters);
  if(!ssx3_renderer_submit_patch(r,c,strip,light,parameters,&selected,0))goto failed;
  memcpy(&blend_bits,&c->blend,sizeof blend_bits);
  if(blend_bits!=0x3f800000u) {
   /* No saved raster values exist if an initially exact-one command were
    * mutated across the real draw. Its bank must exclude that mutation. */
   if(!prepassed)goto failed;
   parameters[3]=1;memcpy(r->primitive_parameters,parameters,sizeof parameters);
   raster->blend_source=source;raster->blend_destination=destination;raster->depth_compare=depth;
  }
  /* This next link is live after the actual native draw, as in the source. */
  c=c->next;
 }while(c);
 /* SDK stream bindings have no remaining consumer after native draw input
  * copies retire. The original transform-invalid marker remains game state. */
 r->alternate_transform_active=1;
 ssx3_patch_tile_release(normal);ssx3_patch_tile_release(primary);
 return;
failed:
 if(normal)ssx3_patch_tile_release(normal);
 if(primary)ssx3_patch_tile_release(primary);
 ssx3_renderer_native_fail(r);
}
const struct ssx3_command_ops ssx3_patch_command_ops={execute_patch};
