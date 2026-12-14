#include "scene/mesh/secondary_pool.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "frontend/scenes/scene_lifetime.h"
#include <stdlib.h>
/* 1C650C initializes 0x200 commands in two 0x100-command banks. The
 * executor is a separate unresolved native join; no fake draw is installed. */
int ssx3_renderer_mesh_secondary_pools_open(struct ssx3_renderer *r)
{
 if (!r || r->mesh_secondary_pools[0] || r->mesh_secondary_pools[1]) return 0;
 struct ssx3_mesh_secondary_command *p=malloc(0x200u*sizeof *p);
 if (!p) return 0;
 for (unsigned i=0;i<0x200u;i++) {
  p[i].base.ops=&ssx3_mesh_secondary_command_ops;
  p[i].scene_owner=NULL;p[i].part_palettes=NULL;p[i].part_palette_count=0;
 }
 r->mesh_secondary_pools[0]=p;r->mesh_secondary_pools[1]=p+0x100u;
 return 1;
}
int ssx3_renderer_mesh_secondary_pools_close(struct ssx3_renderer *r)
{
 if(!r||!r->owner||r->owner->commands.traversal_depth)return 0;
 if(r->mesh_secondary_pools[0])for(size_t i=0;i<0x200;i++)
  {ssx3_menu_scene_lifetime_release(&r->mesh_secondary_pools[0][i].scene_owner);
   free(r->mesh_secondary_pools[0][i].part_palettes);}
 free(r->mesh_secondary_pools[0]);
 r->mesh_secondary_pools[0]=r->mesh_secondary_pools[1]=r->mesh_secondary_cursor=NULL;
 return 1;
}
