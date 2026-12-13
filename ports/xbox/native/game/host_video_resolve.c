#include "host_video_resolve.h"
#include "host_render_limits.h"
#include "host_video_limits.h"
#include <errno.h>
#include <string.h>

int ssx3_host_video_resolve_rgba(const unsigned char *source,size_t source_bytes,uint32_t width,uint32_t height,unsigned scale,
 unsigned char *output,size_t output_bytes,uint32_t out_width,uint32_t out_height,const uint32_t viewport[4])
{
 if(!source||!output||!viewport||(scale!=1&&scale!=2)||!width||!height||!out_width||!out_height||
    width%scale||height%scale||!viewport[2]||!viewport[3])return EINVAL;
 if(width>SSX3_HOST_RENDER_MAX_AXIS||height>SSX3_HOST_RENDER_MAX_AXIS||
    out_width>SSX3_HOST_VIDEO_OUTPUT_MAX_AXIS||out_height>SSX3_HOST_VIDEO_OUTPUT_MAX_AXIS||
    (uint64_t)width*height*4u>SSX3_HOST_RENDER_MAX_BYTES||
    (uint64_t)out_width*out_height*4u>SSX3_HOST_VIDEO_OUTPUT_MAX_BYTES||
    source_bytes!=(uint64_t)width*height*4u||output_bytes!=(uint64_t)out_width*out_height*4u||
    viewport[0]>out_width||viewport[1]>out_height||viewport[2]>out_width-viewport[0]||viewport[3]>out_height-viewport[1])return ERANGE;
 if(source_bytes>UINTPTR_MAX-(uintptr_t)source||output_bytes>UINTPTR_MAX-(uintptr_t)output)return EOVERFLOW;
 if((uintptr_t)source<(uintptr_t)output+output_bytes&&(uintptr_t)output<(uintptr_t)source+source_bytes)return EINVAL;
 for(size_t i=0;i<output_bytes;i+=4){memset(output+i,0,3);output[i+3]=255;}
 uint32_t logical_width=width/scale,logical_height=height/scale;
 for(uint32_t dy=0;dy<viewport[3];dy++){
  uint32_t sy=(uint32_t)(((2*(uint64_t)dy+1)*logical_height)/(2*(uint64_t)viewport[3]));
  for(uint32_t dx=0;dx<viewport[2];dx++){
   uint32_t sx=(uint32_t)(((2*(uint64_t)dx+1)*logical_width)/(2*(uint64_t)viewport[2]));
   size_t src=((size_t)sy*scale*width+sx*scale)*4,dst=((size_t)(viewport[1]+dy)*out_width+viewport[0]+dx)*4;
   if(scale==1)memcpy(output+dst,source+src,3);
   else for(unsigned channel=0;channel<3;channel++){
    unsigned sum=source[src+channel]+source[src+4+channel]+source[src+(size_t)width*4+channel]+source[src+(size_t)width*4+4+channel];
    unsigned q=sum>>2,remainder=sum&3u;
    output[dst+channel]=(unsigned char)(q+(remainder>2u||(remainder==2u&&(q&1u))));
   }
  }
 }
 return 0;
}
