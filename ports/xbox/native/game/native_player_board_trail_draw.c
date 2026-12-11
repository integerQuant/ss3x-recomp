#include "native_player_board_trail.h"
#include "native_indexed_producer.h"
#include "native_command_banks.h"
#include "native_renderer_owner.h"
#include <errno.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

struct trail_snapshot {
 atomic_size_t refs;
 float positions[6][64][3];
 uint32_t colors[6][64];
 uint16_t coordinates[6][64][2];
 uint16_t strip[132],wide[910],seams[294];
};
static void trail_snapshot_release(struct trail_snapshot *s)
{if(s&&atomic_fetch_sub_explicit(&s->refs,1,memory_order_acq_rel)==1)free(s);}
struct trail_command {
 struct ssx3_indexed_strip_command indexed;
 struct trail_snapshot *snapshot;
 struct ssx3_native_stream streams[4];
 struct ssx3_native_buffer buffers[4];
};
static void trail_command_destroy(struct ssx3_command *command)
{
 struct trail_command *c=(struct trail_command *)command;
 trail_snapshot_release(c->snapshot);free(c);
}
static int trail_submit(struct trail_snapshot *snapshot,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const struct ssx3_render_state *state,
 const uint16_t *indices,uint32_t count,float parameter)
{
 if(!count||count>910)return EINVAL;
 struct trail_command *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 atomic_fetch_add_explicit(&snapshot->refs,1,memory_order_relaxed);c->snapshot=snapshot;
 c->streams[0]=(struct ssx3_native_stream){.bytes=(unsigned char *)snapshot->positions,.size=sizeof snapshot->positions};
 c->streams[1]=(struct ssx3_native_stream){.bytes=(unsigned char *)snapshot->colors,.size=sizeof snapshot->colors};
 c->streams[2]=(struct ssx3_native_stream){.bytes=(unsigned char *)snapshot->coordinates,.size=sizeof snapshot->coordinates};
 c->streams[3]=(struct ssx3_native_stream){.bytes=(unsigned char *)indices,.size=(size_t)count*2};
 for(unsigned i=0;i<4;i++)c->buffers[i].backing=&c->streams[i];
 c->indexed.base.ops=&ssx3_indexed_strip_command_ops;
 c->indexed.index_count=count;c->indexed.indices=indices;c->indexed.index_owner=&c->buffers[3];
 for(unsigned i=0;i<3;i++)c->indexed.streams[i]=(struct ssx3_buffer_slice){&c->buffers[i],0,c->streams[i].size};
 ssx3_renderer_set_snapshot_parameter(r,parameter);
 struct ssx3_command_record *record=ssx3_command_bank_reserve(r,banks,state);
 if(!record){trail_command_destroy(&c->indexed.base);return ENOMEM;}
 if(!ssx3_command_record_attach_owned(record,&c->indexed.base,trail_command_destroy)){trail_command_destroy(&c->indexed.base);return ENOMEM;}
 unsigned slot=ssx3_renderer_select_state_snapshot(r);
 if(ssx3_renderer_has_error(r))return EIO;
 c->indexed.scale=ssx3_renderer_snapshot_parameter(r,slot);
 return 0;
}
int ssx3_player_board_trail_draw(struct ssx3_player_board_trail *o,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const struct ssx3_player_board_trail_draw_inputs *in)
{
 if(!o||!r||!banks||!in)return EINVAL;
 if(in->disabled||o->used<2)return 0;
 if(!ssx3_player_board_trail_storage_matches(o)||in->fade_count==INT32_MAX)return EINVAL;
 if(!ssx3_renderer_state_scope_available(r))return ENOSPC;
 ssx3_player_board_trail_fade(o,in->fade_count);
 struct ssx3_player_board_trail_indices index;
 int e=ssx3_player_board_trail_indices(o,in->history_limit,&index);if(e)return e;
 if(!index.wide_count)return 0;
 if(index.strip_count>132||index.wide_count>910||index.seam_count>294)return EINVAL;
 struct trail_snapshot *snapshot=malloc(sizeof *snapshot);if(!snapshot)return ENOMEM;
 atomic_init(&snapshot->refs,1);
 memcpy(snapshot->positions,o->positions,sizeof snapshot->positions);
 memcpy(snapshot->colors,o->colors,sizeof snapshot->colors);
 memcpy(snapshot->coordinates,o->coordinates,sizeof snapshot->coordinates);
 memcpy(snapshot->strip,index.strip,(size_t)index.strip_count*sizeof *index.strip);
 memcpy(snapshot->wide,index.wide,(size_t)index.wide_count*sizeof *index.wide);
 if(index.seam_count)memcpy(snapshot->seams,index.seams,(size_t)index.seam_count*sizeof *index.seams);
 index.strip=snapshot->strip;index.wide=snapshot->wide;index.seams=snapshot->seams;
 struct ssx3_render_state s=*ssx3_renderer_default_state(r);
 s.raster|=0x20000u;s.raster=(s.raster&0xffffff8fu)|0xcu;
 s.flags=(s.flags&0xfc7fffffu)|0x100u;s.flags=(s.flags&0xffc07fffu)|0x4000u;
 s.sort_mode=(s.sort_mode&0x03ffffffu)|0x0c000000u;
 s.sort_mode=(s.sort_mode&0xfeffffffu)|0x02000000u;s.sort_mode&=0xff00001fu;
 s.raster=(s.raster&0xfff3ffffu)|0x100000u;s.raster&=0xfffe7fffu;s.raster&=0xffff807fu;
 s.flags&=0xffffc7ffu;
 e=trail_submit(snapshot,r,banks,&s,index.strip,index.strip_count,0.0f);if(e)goto done;
 s.sort_mode=(s.sort_mode&0xfeffffffu)|0x02000000u;
 s.sort_mode=(s.sort_mode&0xff00029fu)|0x280u;
 s.raster=(s.raster&0xffe7ffffu)|0x40000u;s.raster&=0xfffe7fffu;s.raster&=0xffff807fu;
 s.flags=(s.flags&0xfffff7ffu)|0x3000u;
 e=trail_submit(snapshot,r,banks,&s,index.strip,index.strip_count,0.0f);if(e)goto done;
 s.sort_mode=(s.sort_mode&0xfeffffffu)|0x02000000u;
 s.sort_mode=(s.sort_mode&0xff00079fu)|0x780u;s.raster&=0xfffdffffu;
 s.raster=(s.raster&0xfff3ffffu)|0x100000u;s.raster&=0xfffe7fffu;s.raster&=0xffff807fu;
 s.flags=(s.flags&0xfffffbffu)|0x200u;s.flags&=0xffffc7ffu;
 e=trail_submit(snapshot,r,banks,&s,index.strip,index.strip_count,in->pass_parameter);if(e)goto done;
 s=*ssx3_renderer_default_state(r);s.sort_mode=(s.sort_mode&0x03ffffffu)|0x0c000000u;
 s.sort_mode=(s.sort_mode&0xfeffffffu)|0x02000000u;s.sort_mode=(s.sort_mode&0xff000a1fu)|0xa00u;
 s.texture_id[0]=in->texture_selector;s.raster=(s.raster&0xffffff97u)|0x14u;
 s.raster=(s.raster&0xffe7ffffu)|0x40000u;s.raster&=0xfffe7fffu;s.raster&=0xffff807fu;
 s.flags&=0xffffc7ffu;
 e=trail_submit(snapshot,r,banks,&s,index.wide,index.wide_count,0.0f);if(e)goto done;
 if(index.seam_count){s.sort_mode=(s.sort_mode&0xfeffffffu)|0x02000000u;
  s.sort_mode=(s.sort_mode&0xff000c9fu)|0xc80u;s.raster=(s.raster&0xffffff8fu)|0xcu;
  e=trail_submit(snapshot,r,banks,&s,index.seams,index.seam_count,0.0f);}
done:
 trail_snapshot_release(snapshot);return e;
}
