#include "replay/player_replay_hints.h"
#include "gameplay/world/world.h"
#include "rendering/renderer/grid_cache.h"
#include "scene/spatial/spatial_classify.h"
#include "physics/triggers/placement_shape.h"
#include "physics/world/world_patch_contact.h"
#include "physics/world/world_contact.h"
#include "physics/world/world_surface_cache.h"
#include <math.h>

struct replay41_hints_cleanup {
 struct ssx3_player *player;
 struct ssx3_gameplay_world *world;
 struct ssx3_replay_frame baseline,frame,after,short_frame;
 int baseline_valid;
};
static int replay41_hints_retire(struct replay41_hints_cleanup *c)
{
 if(c->baseline_valid){ssx3_replay_frame_rewind_read(&c->baseline);int e=ssx3_player_replay_hints_restore(c->player,c->world,&c->baseline);if(e)return e;c->baseline_valid=0;}
 int e=ssx3_replay_frame_close(&c->short_frame);if(e)return e;
 e=ssx3_replay_frame_close(&c->after);if(e)return e;
 e=ssx3_replay_frame_close(&c->frame);if(e)return e;
 return ssx3_replay_frame_close(&c->baseline);
}
static int replay41_hints_contact(struct player_speech_fixture *f,struct ssx3_renderer_grid_patch **selected,struct ssx3_world_contact *contact)
{
 struct ssx3_grid_world *g=&f->world.parent.grid.world;
 struct ssx3_world_surface_cache cache={0};int e=ssx3_world_surface_cache_open(&cache);if(e)return e;
 *selected=NULL;unsigned patches=0,eligible=0,queries=0;
 for(size_t category=0;category<=g->category_count&&!*selected;category++){
  struct ssx3_world_resource_collection *c=category==g->category_count?g->shared:g->categories[category];if(!c||!c->slots[1])continue;
  for(size_t index=0;index<c->count[1]&&!*selected;index++){
   struct ssx3_renderer_grid_patch *patch=c->slots[1][index].object;
   if(!patch)continue;++patches;
   if(patch->actor_stopped||((patch->spatial.kind>>16)&0x41u)!=0x41u)continue;++eligible;
   struct ssx3_world_surface_entry *surface=NULL;e=ssx3_world_surface_cache_get(&cache,patch,&surface);if(e)goto out;
   for(unsigned i=0;i<9&&!*selected;i++)for(unsigned j=0;j<9&&!*selected;j++)for(unsigned t=0;t<2&&!*selected;t++){
    const float *v00=surface->vertices[i][j],*v01=surface->vertices[i][j+1],*v10=surface->vertices[i+1][j],*v11=surface->vertices[i+1][j+1];
    const float *a=t?v01:v11,*b=v10,*d=t?v00:v01;
    float normal[4]={1.0e10f,0,0,0};ssx3_world_surface_cell_plane(normal,a,b,d);
    if(!isfinite(normal[0])||!isfinite(normal[1])||!isfinite(normal[2])||fabsf(normal[0])>2.0f||fabsf(normal[1])>2.0f||fabsf(normal[2])>2.0f)continue;
    float start[4]={0,0,0,1},end[4]={0,0,0,1};for(unsigned axis=0;axis<3;axis++){float center=(a[axis]+b[axis]+d[axis])/3.0f;start[axis]=center-normal[axis]*100.0f;end[axis]=center+normal[axis]*200.0f;}
    struct ssx3_player_placement_shape shape;e=ssx3_player_placement_shape_init(&shape,start,end,0.5f,2);if(e)goto out;
    struct ssx3_scene_spatial_box box;memcpy(box.minimum,shape.minimum,sizeof box.minimum);memcpy(box.maximum,shape.maximum,sizeof box.maximum);
    struct ssx3_world_contact contacts[32];size_t count=0;
    ++queries;e=ssx3_world_patch_placement_collect_player_hint(&cache,patch,&shape,&box,f->world.render->zero_vector,contacts,32,&count,f->game.players->players[0]->intersect_hints.line);if(e)goto out;
    if(count){*selected=patch;if(contact)*contact=contacts[0];}
   }
  }
 }
 if(!*selected){e=ENODATA;fprintf(stderr,"REPLAY41_HINTS_QUERY_STOP patches=%u eligible=%u queries=%u error=%d\n",patches,eligible,queries,e);}
out:ssx3_world_surface_cache_close(&cache);return e;
}
static int player_replay41_hints_probe(struct shared_fixture *s,struct replay41_hints_cleanup *c,struct ssx3_world_contact *contact)
{
 struct player_speech_fixture *f=s->f;int e=0;
 c->player=f->game.players->players[0];c->world=&f->world;
 #define RH41(x) do{if(!(x)){e=EIO;fprintf(stderr,"REPLAY41_HINTS_STOP line=%d frame=%u short=%u error=%d\n",__LINE__,c->frame.bytes,c->short_frame.bytes,e);goto out;}}while(0)
 s->stage="Replay41 actual terrain contact caches";
 e=ssx3_replay_frame_allocate(&c->baseline,40);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->frame,40);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->after,40);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->short_frame,24);if(e)goto out;
 e=ssx3_player_replay_hints_write(c->player,c->world,&c->baseline);if(e)goto out;c->baseline_valid=1;
 s->stage="Replay41 real terrain placement query";
 struct ssx3_renderer_grid_patch *patch=NULL;e=replay41_hints_contact(f,&patch,contact);if(e)goto out;
 RH41(patch&&c->player->intersect_hints.line->patch==patch);
 s->stage="Replay41 terrain key encoding";
 e=ssx3_player_replay_hints_write(c->player,c->world,&c->frame);if(e)goto out;RH41(c->frame.bytes==40);
 uint32_t key;memcpy(&key,c->frame.payload,4);RH41(key==patch->resource_key);
 for(unsigned cycle=0;cycle<2;cycle++){
  ssx3_player_intersect_hints_reset(&c->player->intersect_hints);RH41(!c->player->intersect_hints.line->patch);
  ssx3_replay_frame_rewind_read(&c->frame);e=ssx3_player_replay_hints_restore(c->player,c->world,&c->frame);if(e)goto out;
  RH41(c->player->intersect_hints.line->patch==patch&&c->frame.read_cursor==c->frame.payload+40);
  e=ssx3_replay_frame_rewind_write(&c->after);if(e)goto out;e=ssx3_player_replay_hints_write(c->player,c->world,&c->after);if(e)goto out;
  RH41(!memcmp(c->after.payload,c->frame.payload,40));
  e=ssx3_replay_frame_rewind_write(&c->short_frame);if(e)goto out;
  RH41(ssx3_player_replay_hints_write(c->player,c->world,&c->short_frame)==ENOSPC&&c->short_frame.bytes==24);
  ssx3_player_intersect_hints_reset(&c->player->intersect_hints);ssx3_replay_frame_rewind_read(&c->short_frame);
  RH41(ssx3_player_replay_hints_restore(c->player,c->world,&c->short_frame)==ENODATA&&c->short_frame.read_cursor==c->short_frame.payload+24);
  RH41(c->player->intersect_hints.line->patch==patch&&!c->player->intersect_hints.wall->patch);
 }
 fprintf(stderr,"REPLAY41_HINTS_PASS actual_authored_terrain_query_key_lookup_weak_link_restore_partial_recovery_reuse=2 bytes=40\n");
out:
 if(e){fprintf(stderr,"REPLAY41_HINTS_ERROR error=%d constructed=%u parent=%u closing=%u baseline=%u frame=%u short=%u\n",e,c->world->constructing,c->world->parent.constructed,c->world->closing,c->baseline.bytes,c->frame.bytes,c->short_frame.bytes);shared_fixture_fail(s,e);}
 {int cleanup=replay41_hints_retire(c);if(!e)e=cleanup;}
 #undef RH41
 return e;
}
