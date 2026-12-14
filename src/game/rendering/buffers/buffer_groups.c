#include "rendering/buffers/buffer_groups.h"
#include <stdlib.h>
#include <string.h>

/* 1BBA40 constructs one or three real backing allocations in the first
 * available wrapper group. Vulkan draws consume distinct fence-owned copies. */
int ssx3_renderer_buffer_group_open(struct ssx3_renderer *r,size_t bytes,
                                    unsigned triple,uint32_t *id)
{
 if(!r || !r->buffer_groups || !id || !bytes)return 0;
 uint32_t selected=0;
 while(selected<512 && (r->buffer_groups[selected].owned ||
                         r->buffer_groups[selected].slots[0].backing))selected++;
 if(selected==512)return 0;
 *id=selected;
 uint32_t live=++r->buffer_groups_live;
 int32_t signed_live,signed_peak;
 memcpy(&signed_live,&live,4);memcpy(&signed_peak,&r->buffer_groups_peak,4);
 if(signed_live>signed_peak)r->buffer_groups_peak=live;
 struct ssx3_native_buffer_group *group=&r->buffer_groups[selected];
 group->owned=1;
 unsigned count=triple?3u:1u;
 for(unsigned i=0;i<count;i++) {
  struct ssx3_native_stream *stream=malloc(sizeof *stream);
  if(!stream){ssx3_renderer_native_fail(r);return 0;}
  stream->bytes=malloc(bytes);
  if(!stream->bytes){free(stream);ssx3_renderer_native_fail(r);return 0;}
  stream->size=bytes;group->slots[i].backing=stream;
 }
 return 1;
}
int ssx3_renderer_buffer_group_close(struct ssx3_renderer *r,uint32_t id)
{
 if(!r || !r->buffer_groups || id>=512 || !r->buffer_groups[id].owned)return 0;
 struct ssx3_native_buffer_group *group=&r->buffer_groups[id];
 for(unsigned i=0;i<3;i++) {
  struct ssx3_native_stream *stream=group->slots[i].backing;
  if(stream){free(stream->bytes);free(stream);group->slots[i].backing=NULL;}
 }
 --r->buffer_groups_live;
 group->owned=0;
 return 1;
}
