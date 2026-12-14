#include "rendering/commands/indexed_producer.h"
#include <stdlib.h>

int ssx3_renderer_indexed_pools_open(struct ssx3_renderer *r)
{
 if (r->indexed_strip_pools[0] || r->indexed_strip_pools[1]) return 0;
 struct ssx3_indexed_strip_command *a=calloc(0x80u,sizeof *a);
 if (!a) return 0;
 struct ssx3_indexed_strip_command *b=a+0x40u;
 for (unsigned i=0;i<0x40u;i++) {
  a[i].base.ops=&ssx3_indexed_strip_command_ops;
  b[i].base.ops=&ssx3_indexed_strip_command_ops;
 }
 r->indexed_strip_pools[0]=a;r->indexed_strip_pools[1]=b;
 
 return 1;
}
void ssx3_renderer_indexed_pools_close(struct ssx3_renderer *r)
{
 free(r->indexed_strip_pools[0]);
 r->indexed_strip_pools[0]=r->indexed_strip_pools[1]=NULL;
 r->indexed_strip_cursor=NULL;
}
void ssx3_renderer_indexed_pool_reset(struct ssx3_renderer *r,unsigned bank)
{ r->indexed_strip_cursor=r->indexed_strip_pools[bank]; }
int ssx3_renderer_indexed_backing_available(struct ssx3_renderer *r)
{ return r->indexed_strip_cursor<r->indexed_strip_pools[0]+0x80u; }
struct ssx3_indexed_strip_command *ssx3_renderer_reserve_indexed(struct ssx3_renderer *r)
{
 return r->indexed_strip_cursor++;
}
float ssx3_renderer_snapshot_parameter(struct ssx3_renderer *r,unsigned slot)
{ return r->matrix_banks[(unsigned)(r->frame_number%2)][slot].snapshot_parameter; }
void ssx3_native_produce_indexed_strip(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
                                     const struct ssx3_native_indexed_strip_input *input)
{
 /* The owner validates input ranges, backing lifetime and actual pool space
  * at operation admission, before entering this original producer sequence. */
 if (!ssx3_renderer_indexed_backing_available(r)) {ssx3_renderer_native_fail(r);return;}
 struct ssx3_indexed_strip_command *cmd=ssx3_renderer_reserve_indexed(r);
 struct ssx3_render_state state=*ssx3_renderer_default_state(r);
 if (!ssx3_command_bank_submit(r,banks,&cmd->base,&state)) { ssx3_renderer_native_fail(r);return; }
 cmd->index_count=input->index_count;cmd->index_owner=input->index_owner;cmd->indices=input->indices;
 unsigned slot=ssx3_renderer_select_state_snapshot(r);
 if (ssx3_renderer_has_error(r)) return;
 cmd->scale=ssx3_renderer_snapshot_parameter(r,slot);
 cmd->streams[0]=input->streams[0];cmd->streams[1]=input->streams[1];cmd->streams[2]=input->streams[2];
}
