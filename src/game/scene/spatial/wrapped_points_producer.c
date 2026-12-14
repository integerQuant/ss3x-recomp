#include "scene/spatial/wrapped_points_producer.h"
#include <stdlib.h>
#include <string.h>
int ssx3_renderer_wrapped_points_pools_open(struct ssx3_renderer *r)
{
 if (r->wrapped_points_pools[0] || r->wrapped_points_pools[1]) return 0;
 struct ssx3_wrapped_points_command *p=calloc(20,sizeof *p);if (!p) return 0;
 for (unsigned i=0;i<20;i++) p[i].base.ops=&ssx3_wrapped_points_command_ops;
 r->wrapped_points_pools[0]=p;r->wrapped_points_pools[1]=p+10;return 1;
}
void ssx3_renderer_wrapped_points_pools_close(struct ssx3_renderer *r)
{
 free(r->wrapped_points_pools[0]);r->wrapped_points_pools[0]=r->wrapped_points_pools[1]=NULL;
 r->wrapped_points_cursor=NULL;
}
void ssx3_renderer_wrapped_points_pool_reset(struct ssx3_renderer *r,unsigned bank)
{ r->wrapped_points_cursor=r->wrapped_points_pools[bank]; }
void ssx3_native_produce_wrapped_points(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_wrapped_points_input *input)
{
 /* 1BFD50 copies the draw state before allocation, and replaces its fourth
  * texture selector with the first. Pool admission establishes real backing. */
 struct ssx3_render_state state=*r->current_draw_state;
 state.texture_id[3]=state.texture_id[0];
 if (r->wrapped_points_cursor>=r->wrapped_points_pools[0]+20) {ssx3_renderer_native_fail(r);return;}
 struct ssx3_wrapped_points_command *cmd=r->wrapped_points_cursor++;
 memcpy(cmd->offset,input->offset,sizeof cmd->offset);
 memcpy(cmd->color,input->color,sizeof cmd->color);
 cmd->point_count=input->point_count;cmd->first_word=input->first_word;
 memcpy(cmd->lower_bound_size,input->lower_bound_size,sizeof cmd->lower_bound_size);
 memcpy(cmd->upper_bound,input->upper_bound,sizeof cmd->upper_bound);
 memcpy(cmd->local_transform,input->local_transform,sizeof cmd->local_transform);
 if (!ssx3_command_bank_submit(r,banks,&cmd->base,&state)) ssx3_renderer_native_fail(r);
}
