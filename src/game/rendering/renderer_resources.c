#include "rendering/renderer_resources.h"
#include "rendering/renderer_owner.h"
#include "scene/mesh_owner.h"
#include <stdlib.h>
#include <string.h>

struct ssx3_renderer_palette_storage {
 struct ssx3_mesh_palette pages[64];
 float (*matrices)[16];
 float (*expanded[64])[16];
 size_t capacity[64];
};

/* 1C5F27 allocates one contiguous 1 MiB backing and publishes 64
 * 0x4000-byte pages. The original allocation does not initialize its values. */
int ssx3_renderer_palette_storage_open(struct ssx3_renderer_owner *owner)
{
 if (!owner || owner->palette_storage || owner->renderer.mesh_palettes) return 0;
 struct ssx3_renderer_palette_storage *storage=
  malloc(sizeof *storage+64u*256u*sizeof *storage->matrices);
 if (!storage) return 0;
 memset(storage->expanded,0,sizeof storage->expanded);
 storage->matrices=(float (*)[16])(storage+1);
 for (unsigned i=0;i<64;i++) {
  storage->pages[i].matrix=storage->matrices+i*256u;
  storage->pages[i].count=0;storage->capacity[i]=256;
 }
 owner->palette_storage=storage;
 owner->renderer.mesh_palettes=storage->pages;
 owner->renderer.mesh_palette_count=64;
 owner->renderer.mesh_palette_selector=0;
 return 1;
}

void ssx3_renderer_palette_storage_close(struct ssx3_renderer_owner *owner)
{
 if (!owner || !owner->palette_storage) return;
 struct ssx3_renderer_palette_storage *storage=owner->palette_storage;
 owner->renderer.mesh_palettes=NULL;
 owner->renderer.mesh_palette_count=0;
 owner->palette_storage=NULL;
 for(unsigned i=0;i<64;i++)free(storage->expanded[i]);
 free(storage);
}

float (*ssx3_renderer_palette_page(struct ssx3_renderer_owner *owner,unsigned page))[16]
{
 if (!owner || !owner->palette_storage || page>=64) return NULL;
 return (float (*)[16])owner->palette_storage->pages[page].matrix;
}

int ssx3_renderer_palette_reserve(struct ssx3_renderer_owner *owner,unsigned page,size_t count)
{
 if(!owner||!owner->palette_storage||page>=64||count>1024)return 0;
 struct ssx3_renderer_palette_storage *storage=owner->palette_storage;
 if(count<=storage->capacity[page])return 1;
 float (*larger)[16]=malloc(count*sizeof *larger);if(!larger)return 0;
 memcpy(larger,storage->pages[page].matrix,storage->pages[page].count*sizeof *larger);
 free(storage->expanded[page]);storage->expanded[page]=larger;
 storage->pages[page].matrix=larger;storage->capacity[page]=count;return 1;
}

/* 1C617E constructs 0x140 screen-quad commands, split into two banks. */
int ssx3_renderer_quad_pools_open(struct ssx3_renderer *r)
{
 if (!r || r->quad_pools[0] || r->quad_pools[1]) return 0;
 struct ssx3_quad_command *commands=malloc(0x140u*sizeof *commands);
 if (!commands) return 0;
 for (unsigned i=0;i<0x140u;i++) commands[i].base.ops=&ssx3_quad_command_ops;
 r->quad_pools[0]=commands;r->quad_pools[1]=commands+0xa0u;
 return 1;
}
void ssx3_renderer_quad_pools_close(struct ssx3_renderer *r)
{
 if (!r) return;
 free(r->quad_pools[0]);
 r->quad_pools[0]=r->quad_pools[1]=r->quad_cursor=NULL;
}

/* 1C6640 constructs the texture-target commands independently of the
 * adjacent default-target pool: seven commands in each bank. */
int ssx3_renderer_texture_target_pools_open(struct ssx3_renderer *r)
{
 if (!r || r->texture_target_pools[0] || r->texture_target_pools[1]) return 0;
 struct ssx3_target_command *commands=malloc(14u*sizeof *commands);
 if (!commands) return 0;
 for (unsigned i=0;i<14u;i++) commands[i].base.ops=&ssx3_texture_target_command_ops;
 r->texture_target_pools[0]=commands;r->texture_target_pools[1]=commands+7;
 return 1;
}
void ssx3_renderer_texture_target_pools_close(struct ssx3_renderer *r)
{
 if (!r) return;
 free(r->texture_target_pools[0]);
 r->texture_target_pools[0]=r->texture_target_pools[1]=r->texture_target_cursor=NULL;
}
