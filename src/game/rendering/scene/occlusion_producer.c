#include "rendering/scene/occlusion.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/renderer/owner.h"
#include "rendering/fonts/glyph_producer.h"
#include <stdlib.h>
#include <string.h>

void ssx3_renderer_occlusion_slots_initialize(struct ssx3_renderer *r)
{memset(r->query_slots,0,sizeof r->query_slots);r->query_next=0;}

int ssx3_renderer_occlusion_pools_open(struct ssx3_renderer *r)
{
 if(!r || r->occlusion_pools[0] || r->occlusion_pools[1])return 0;
 /* Source 1C6250: two 0x2000-byte banks of 32-byte commands, 256 each. */
 struct ssx3_occlusion_command *p=calloc(512,sizeof *p);if(!p)return 0;
 for(unsigned i=0;i<512;i++)p[i].base.ops=&ssx3_occlusion_command_ops;
 r->occlusion_pools[0]=p;r->occlusion_pools[1]=p+256;
 return 1;
}
void ssx3_renderer_occlusion_pools_close(struct ssx3_renderer *r)
{
 free(r->occlusion_pools[0]);r->occlusion_pools[0]=r->occlusion_pools[1]=NULL;
 r->occlusion_cursor=NULL;
}
int32_t ssx3_native_produce_occlusion(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const float rect[4],float depth)
{
 if(!r || !banks || !rect || r->native_error)return -1;
 /* Source tests this entire process word, rather than just its glyph bit. */
 if(r->globals->occlusion_disabled)return -1;
 int32_t frame=r->frame_number%3;
 if(frame<0 || !r->quad_streams[frame] || !r->mapped_quad_vertices) {
  ssx3_renderer_native_fail(r);return -1;
 }
 size_t capacity=r->quad_streams[frame]->size/sizeof(struct ssx3_glyph_vertex);
 if(r->quad_vertices_used>capacity || 4u>capacity-r->quad_vertices_used) {
  ssx3_renderer_native_fail(r);return -1;
 }
 if(!r->occlusion_cursor || r->occlusion_cursor>=r->occlusion_pools[0]+512 ||
    r->query_next>=512 || !ssx3_renderer_state_scope_available(r)) {
  ssx3_renderer_native_fail(r);return -1;
 }
 struct ssx3_game_query_slot *prior=&r->query_slots[r->query_next];
 if(prior->state==2&&!prior->available&&!ssx3_graphics_resolve_query(r->graphics,prior)){
  ssx3_renderer_native_fail(r);return -1;
 }
 uint32_t first=r->quad_vertices_used;r->quad_vertices_used+=4u;
 struct ssx3_glyph_vertex *v=(struct ssx3_glyph_vertex *)r->mapped_quad_vertices+first;
 struct ssx3_occlusion_command *command=r->occlusion_cursor++;
 memcpy(command->rectangle,rect,sizeof command->rectangle);
 command->first_vertex=first;
 uint32_t id=r->query_next++;command->slot=&r->query_slots[id];
 command->slot->state=1;command->slot->available=0;
 struct ssx3_render_state *state=r->current_draw_state+1;
 *state=*r->current_draw_state;r->current_draw_state=state;
 *state=r->globals->default_state;
 /* 1FED0(1,0,20), followed by the source's explicit sort/raster changes. */
 state->raster=(state->raster&~0x001c0000u)|0x00040000u;
 state->raster&=~0x00018000u;
 state->raster=(state->raster&~0x00007f80u)|0x00000a00u;
 state->sort_mode=(state->sort_mode&0xfeffffffu)|0x02000000u;
 state->sort_mode&=0xff00001fu;
 state->sort_mode=(state->sort_mode&0x03ffffffu)|0x14000000u;
 state->raster=(state->raster&0xffffff9fu)|0x1cu;
 state->raster|=0x20000u;state->texture_id[0]=-1;
 /* Preserve the original repeated memory loads and F32 stores. The source
  * leaves the two UV words untouched; they do not influence depth/alpha or
  * the real samples query under its alpha-only color-write operation. */
 float y=ssx3_native_original_add_f32(rect[1],rect[3]);
 v[0].x=rect[0];v[0].y=y;v[0].z=depth;
 v[1].x=rect[0];v[1].y=rect[1];v[1].z=depth;
 y=ssx3_native_original_add_f32(rect[1],rect[3]);
 float x=ssx3_native_original_add_f32(rect[0],rect[2]);
 v[2].x=x;v[2].y=y;v[2].z=depth;
 x=ssx3_native_original_add_f32(rect[0],rect[2]);
 v[3].x=x;v[3].y=rect[1];v[3].z=depth;
 v[3].color=v[2].color=v[1].color=v[0].color=0xffffffffu;
 int submitted=ssx3_command_bank_submit(r,banks,&command->base,state)!=NULL;
 --r->current_draw_state;
 if(!submitted){ssx3_renderer_native_fail(r);return -1;}
 return (int32_t)id;
}
