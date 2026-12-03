#include "native_player_board_trail.h"
#include "native_indexed_producer.h"
#include "native_command_banks.h"
#include "native_renderer_owner.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

struct trail_command {
 struct ssx3_indexed_strip_command indexed;
 struct ssx3_player_board_trail_storage *storage;
 struct ssx3_native_stream streams[4];
 struct ssx3_native_buffer buffers[4];
};
static void trail_command_destroy(struct ssx3_command *command)
{
 struct trail_command *c=(struct trail_command *)command;
 ssx3_player_board_trail_storage_release(c->storage);free(c);
}
static int trail_submit(struct ssx3_player_board_trail *o,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const struct ssx3_render_state *state,
 const uint16_t *indices,uint32_t count,float parameter)
{
 if(!count||count>910)return EINVAL;
 struct trail_command *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 if(!ssx3_player_board_trail_storage_retain(o->storage)){free(c);return EINVAL;}
 c->storage=o->storage;
 c->streams[0]=(struct ssx3_native_stream){.bytes=(unsigned char *)o->positions,.size=6*sizeof *o->positions};
 c->streams[1]=(struct ssx3_native_stream){.bytes=(unsigned char *)o->colors,.size=6*sizeof *o->colors};
 c->streams[2]=(struct ssx3_native_stream){.bytes=(unsigned char *)o->coordinates,.size=6*sizeof *o->coordinates};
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
 struct ssx3_render_state s=*ssx3_renderer_default_state(r);
 s.raster|=0x20000u;s.raster=(s.raster&0xffffff8fu)|0xcu;
 s.flags=(s.flags&0xfc7fffffu)|0x100u;s.flags=(s.flags&0xffc07fffu)|0x4000u;
 s.sort_mode=(s.sort_mode&0x03ffffffu)|0x0c000000u;
 s.sort_mode=(s.sort_mode&0xfeffffffu)|0x02000000u;s.sort_mode&=0xff00001fu;
 s.raster=(s.raster&0xfff3ffffu)|0x100000u;s.raster&=0xfffe7fffu;s.raster&=0xffff807fu;
 s.flags&=0xffffc7ffu;
 e=trail_submit(o,r,banks,&s,index.strip,index.strip_count,0.0f);if(e)return e;
 s.sort_mode=(s.sort_mode&0xfeffffffu)|0x02000000u;
 s.sort_mode=(s.sort_mode&0xff00029fu)|0x280u;
 s.raster=(s.raster&0xffe7ffffu)|0x40000u;s.raster&=0xfffe7fffu;s.raster&=0xffff807fu;
 s.flags=(s.flags&0xfffff7ffu)|0x3000u;
 e=trail_submit(o,r,banks,&s,index.strip,index.strip_count,0.0f);if(e)return e;
 s.sort_mode=(s.sort_mode&0xfeffffffu)|0x02000000u;
 s.sort_mode=(s.sort_mode&0xff00079fu)|0x780u;s.raster&=0xfffdffffu;
 s.raster=(s.raster&0xfff3ffffu)|0x100000u;s.raster&=0xfffe7fffu;s.raster&=0xffff807fu;
 s.flags=(s.flags&0xfffffbffu)|0x200u;s.flags&=0xffffc7ffu;
 e=trail_submit(o,r,banks,&s,index.strip,index.strip_count,in->pass_parameter);if(e)return e;
 s=*ssx3_renderer_default_state(r);s.sort_mode=(s.sort_mode&0x03ffffffu)|0x0c000000u;
 s.sort_mode=(s.sort_mode&0xfeffffffu)|0x02000000u;s.sort_mode=(s.sort_mode&0xff000a1fu)|0xa00u;
 s.texture_id[0]=in->texture_selector;s.raster=(s.raster&0xffffff97u)|0x14u;
 s.raster=(s.raster&0xffe7ffffu)|0x40000u;s.raster&=0xfffe7fffu;s.raster&=0xffff807fu;
 s.flags&=0xffffc7ffu;
 e=trail_submit(o,r,banks,&s,index.wide,index.wide_count,0.0f);if(e)return e;
 if(index.seam_count){s.sort_mode=(s.sort_mode&0xfeffffffu)|0x02000000u;
  s.sort_mode=(s.sort_mode&0xff000c9fu)|0xc80u;s.raster=(s.raster&0xffffff8fu)|0xcu;
  e=trail_submit(o,r,banks,&s,index.seams,index.seam_count,0.0f);}
 return e;
}
