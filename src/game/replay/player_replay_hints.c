#include "replay/player_replay_hints.h"
#include "player/player_owner.h"
#include "player/player_lifecycle.h"
#include "player/player_manager.h"
#include "gameplay/gameplay_owner.h"
#include "gameplay/gameplay_world.h"
#include "rendering/renderer_grid_cache.h"
#include "replay/replay_frames.h"
#include <errno.h>
#include <string.h>

static struct ssx3_renderer_grid_patch *lookup(struct ssx3_gameplay_world *w,uint32_t key)
{
 struct ssx3_grid_world *g=&w->parent.grid.world;unsigned category=key&255u;uint32_t index=key>>8;
 struct ssx3_world_resource_collection *c=category==255u?g->shared:category<g->category_count?g->categories[category]:NULL;
 return c&&c->slots[1]&&index<c->count[1]?c->slots[1][index].object:NULL;
}
static int owner(struct ssx3_player *p,struct ssx3_gameplay_world *w,struct ssx3_replay_frame *f)
{
 if(!p||!w||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 struct ssx3_player_script *s=NULL;int e=ssx3_player_script_owned(p,&s);if(e)return e;
 if(!p->manager_owner||!p->manager_owner->gameplay||p->manager_owner->gameplay->players!=p->manager_owner||p->manager_owner->gameplay->world!=w)return ENODATA;
 if(!w->constructing||!w->parent.constructed||!w->render)return ENODATA;
 if(w->closing)return EBUSY;
 return p->intersect_hints.line&&p->intersect_hints.wall?0:ENODATA;
}
static int hint_write(struct ssx3_player_intersect_hint *h,struct ssx3_gameplay_world *w,struct ssx3_replay_frame *f)
{
 uint32_t key=UINT32_MAX;if(h->patch){key=h->patch->resource_key;if(lookup(w,key)!=h->patch)return ENODATA;}
 int e=ssx3_replay_frame_write(f,&key,4);if(e)return e;
 unsigned char bytes[16]={0};memcpy(bytes+4,&h->row,2);memcpy(bytes+6,&h->column,2);bytes[8]=h->valid;memcpy(bytes+12,&h->detail,4);
 return ssx3_replay_frame_write(f,bytes,16);
}
static int hint_restore(struct ssx3_player_intersect_hint *h,struct ssx3_gameplay_world *w,struct ssx3_replay_frame *f)
{
 uint32_t key;int e=ssx3_replay_frame_read(f,&key,4);if(e)return e;
 unsigned char bytes[16];e=ssx3_replay_frame_read(f,bytes,16);if(e)return e;
 uint16_t row,column;int32_t detail;memcpy(&row,bytes+4,2);memcpy(&column,bytes+6,2);memcpy(&detail,bytes+12,4);
 struct ssx3_renderer_grid_patch *patch=key==UINT32_MAX?NULL:lookup(w,key);
 ssx3_player_intersect_hint_clear(h);
 if(patch)ssx3_player_intersect_hint_set(h,patch,row,column,bytes[8],detail);
 else{h->row=row;h->column=column;h->valid=bytes[8];h->detail=detail;}
 return 0;
}
int ssx3_player_replay_hints_write(struct ssx3_player *p,struct ssx3_gameplay_world *w,struct ssx3_replay_frame *f)
{
 int e=owner(p,w,f);if(e)return e;e=hint_write(p->intersect_hints.line,w,f);if(e)return e;
 return hint_write(p->intersect_hints.wall,w,f);
}
int ssx3_player_replay_hints_restore(struct ssx3_player *p,struct ssx3_gameplay_world *w,struct ssx3_replay_frame *f)
{
 int e=owner(p,w,f);if(e)return e;e=hint_restore(p->intersect_hints.line,w,f);if(e)return e;
 return hint_restore(p->intersect_hints.wall,w,f);
}
