#include "rendering/scene/grid_crowd3d.h"
#include "rendering/scene/grid_crowd2d.h"
#include "grid/world/world.h"
#include "frontend/startup/owner.h"
#include "rendering/renderer/owner.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "services/process/game_process_context.h"
#include "rendering/scene/grid_effect_groups.h"
#include "rendering/effects/game_effect_draw.h"
#include "rendering/effects/game_effect_buckets.h"
#include <errno.h>
#include <stdio.h>
#include <limits.h>
#include <stdlib.h>
/* CCBD8..CCBF1 owns the real 1D4C30 singleton; CC77D..CC786 destroys it. */
int ssx3_native_gameplay_open_effect_groups(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process||!g->world||!g->world->constructing||g->world->closing||!g->world->render)return EINVAL;
 if(g->effect_groups||g->process->effect_groups||g->actor_registry)return EBUSY;
 if(g->world->effect_groups_borrowers==UINT_MAX)return EOVERFLOW;
 struct ssx3_grid_effect_groups *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 int e=ssx3_grid_effect_groups_construct(o,&g->world->parent.grid.world,g->world->render,&g->dynamic_objects);if(e){free(o);return e;}
 g->effect_groups=o;g->process->effect_groups=o;++g->world->effect_groups_borrowers;return 0;
}
int ssx3_native_gameplay_close_effect_groups(struct ssx3_native_gameplay_state *g)
{
 if(g&&g->simulation_frame.stage)return EBUSY;
 if(!g||!g->constructed||!g->process)return EINVAL;if(!g->effect_groups)return 0;
 if(g->actor_registry)return EBUSY;
 if(!g->world||!g->world->effect_groups_borrowers||g->process->effect_groups!=g->effect_groups)return EINVAL;
 int e=ssx3_grid_effect_groups_close(g->effect_groups);if(e)return e;
 free(g->effect_groups);g->effect_groups=NULL;g->process->effect_groups=NULL;--g->world->effect_groups_borrowers;return 0;
}

/* CC1D9/CC1E1 and D3B31/D3B36 are explicit GameModule component calls. Their outer
 * scheduler/view traversal remains owned by the caller. */
int ssx3_native_gameplay_frame_effect_groups(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process||!g->effect_groups)return ENODATA;
 if(g->crowd2d){int e=ssx3_grid_crowd2d_frame(g->crowd2d);if(e)return e;}
 if(g->crowd3d){int e=ssx3_grid_crowd3d_frame(g->crowd3d);if(e)return e;}
 return ssx3_grid_effect_groups_frame(g->effect_groups,g->process);
}
int ssx3_native_gameplay_draw_effect_groups(struct ssx3_native_gameplay_state *g,struct ssx3_renderer *r)
{
 if(!g||!g->constructed||!g->effect_groups||!r)return ENODATA;
 return ssx3_grid_effect_groups_draw(g->effect_groups,r);
}

/* D3B1F..D3B39: C9440 precedes the separate CrowdMan3d draw. */
int ssx3_native_gameplay_draw_effect_components(struct ssx3_native_gameplay_state *g,
 const struct ssx3_game_effect_draw_context *context)
{
 if(!g||!g->process||!g->effect_groups||!context||context->gameplay!=g||!context->renderer)return EINVAL;
 int e=ssx3_game_effect_draw_six(&g->process->effect_buckets,context);if(e){fprintf(stderr,"EFFECT_COMPONENT_FAILURE line=%d error=%d\n",__LINE__,e);return e;}
 if(g->crowd2d){e=ssx3_grid_crowd2d_draw(g->crowd2d,context->renderer,context->banks);if(e){fprintf(stderr,"EFFECT_COMPONENT_FAILURE line=%d error=%d\n",__LINE__,e);return e;}}
 if(g->crowd3d){e=ssx3_grid_crowd3d_draw(g->crowd3d,context->renderer,context->world);if(e){fprintf(stderr,"EFFECT_COMPONENT_FAILURE line=%d error=%d\n",__LINE__,e);return e;}}
 e=context->extra?ssx3_grid_effect_groups_sample(g->effect_groups,context->renderer):
  ssx3_native_gameplay_draw_effect_groups(g,context->renderer);if(e)fprintf(stderr,"EFFECT_COMPONENT_FAILURE stage=groups error=%d\n",e);return e;
}

/* CCBBF constructor, CC1D9 frame and CC76F retirement. */
int ssx3_native_gameplay_open_crowd3d(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->world||!g->world->constructing||g->world->closing||!g->process)return EINVAL;
 if(g->crowd3d||g->actor_registry)return EBUSY;if(g->world->effect_groups_borrowers==UINT_MAX)return EOVERFLOW;
 int e=ssx3_grid_crowd3d_open(&g->crowd3d,g);if(!e)++g->world->effect_groups_borrowers;return e;
}
int ssx3_native_gameplay_close_crowd3d(struct ssx3_native_gameplay_state *g)
{
 if(g&&g->simulation_frame.stage)return EBUSY;
 if(!g||!g->constructed)return EINVAL;if(!g->crowd3d)return 0;if(g->actor_registry)return EBUSY;
 if(!g->world||!g->world->effect_groups_borrowers)return EINVAL;
 int e=ssx3_grid_crowd3d_close(&g->crowd3d);if(!e)--g->world->effect_groups_borrowers;return e;
}
int ssx3_native_gameplay_frame_crowd3d(struct ssx3_native_gameplay_state *g)
{return g&&g->crowd3d?ssx3_grid_crowd3d_frame(g->crowd3d):ENODATA;}

/* CC B95, CC1D1, CC758: CrowdMan2d has a distinct owner. */
int ssx3_native_gameplay_open_crowd2d_sound(struct ssx3_native_gameplay_state *g,struct ssx3_native_sound_process *sound)
{
 if(!g||!g->constructed||!g->process||!g->process->frontend||!g->world||!g->world->constructing||g->world->closing||!g->world->render)return EINVAL;
 if(g->crowd2d||g->actor_registry)return EBUSY;
 struct ssx3_native_first_state_process *p=g->process->frontend;
 if(!p->renderer||!p->files||!p->file_priority||!sound)return ENODATA;
 if(g->world->effect_groups_borrowers==UINT_MAX)return EOVERFLOW;
 struct ssx3_grid_crowd2d *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 g->crowd2d=c;++g->world->effect_groups_borrowers;
 return ssx3_grid_crowd2d_open(c,p->renderer,p->files,*p->file_priority,g->process,sound,&g->world->render->random);
}
/* Existing extracted callers use the World-bound Sound owner. CC990 uses
 * the already-published process Sound directly before CC370 binds World. */
int ssx3_native_gameplay_open_crowd2d(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->world)return EINVAL;
 return ssx3_native_gameplay_open_crowd2d_sound(g,g->world->parent.grid.world.sound_process);
}
int ssx3_native_gameplay_frame_crowd2d(struct ssx3_native_gameplay_state *g)
{return g&&g->crowd2d?ssx3_grid_crowd2d_frame(g->crowd2d):ENODATA;}
int ssx3_native_gameplay_close_crowd2d(struct ssx3_native_gameplay_state *g)
{
 if(g&&g->simulation_frame.stage)return EBUSY;
 if(!g||!g->constructed)return EINVAL;if(!g->crowd2d)return 0;if(g->actor_registry)return EBUSY;
 if(!g->world||!g->world->effect_groups_borrowers||!g->process||!g->process->frontend||!g->process->frontend->file_priority)return EINVAL;
 int e=ssx3_grid_crowd2d_close(g->crowd2d,*g->process->frontend->file_priority);if(e)return e;
 free(g->crowd2d);g->crowd2d=NULL;--g->world->effect_groups_borrowers;return 0;
}
