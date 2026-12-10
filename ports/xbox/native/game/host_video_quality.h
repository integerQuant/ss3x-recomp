#ifndef SSX3_HOST_VIDEO_QUALITY_H
#define SSX3_HOST_VIDEO_QUALITY_H
#include <stdint.h>
struct ssx3_host_video_quality {
 uint32_t anisotropy;
 int32_t mip_bias_quarters;
 uint32_t brightness;
};
static inline struct ssx3_host_video_quality ssx3_host_video_quality_defaults(void)
{return (struct ssx3_host_video_quality){0,0,100};}
static inline int ssx3_host_video_quality_valid(const struct ssx3_host_video_quality *q)
{return q&&(q->anisotropy==0||q->anisotropy==2||q->anisotropy==4||q->anisotropy==8||q->anisotropy==16)&&q->mip_bias_quarters>=-8&&q->mip_bias_quarters<=8&&q->brightness>=50&&q->brightness<=150;}
static inline int ssx3_host_video_quality_equal(const struct ssx3_host_video_quality *a,const struct ssx3_host_video_quality *b)
{return a->anisotropy==b->anisotropy&&a->mip_bias_quarters==b->mip_bias_quarters&&a->brightness==b->brightness;}
#endif
