#ifndef SSX3_HOST_VIDEO_QUALITY_H
#define SSX3_HOST_VIDEO_QUALITY_H
#include <stdint.h>
enum ssx3_host_terrain_detail {SSX3_HOST_TERRAIN_ORIGINAL,SSX3_HOST_TERRAIN_LOW,SSX3_HOST_TERRAIN_HIGH,SSX3_HOST_TERRAIN_MAXIMUM,SSX3_HOST_TERRAIN_COUNT};
enum ssx3_host_antialiasing {SSX3_HOST_AA_OFF,SSX3_HOST_AA_SSAA_2X,SSX3_HOST_AA_FXAA,SSX3_HOST_AA_SMAA,SSX3_HOST_AA_MSAA_2X,SSX3_HOST_AA_MSAA_4X,SSX3_HOST_AA_COUNT};
struct ssx3_host_video_quality {
 uint32_t anisotropy;
 int32_t mip_bias_quarters;
 uint32_t brightness;
 enum ssx3_host_terrain_detail terrain_detail;
 enum ssx3_host_antialiasing antialiasing;
};
static inline struct ssx3_host_video_quality ssx3_host_video_quality_defaults(void)
{return (struct ssx3_host_video_quality){0,0,100,SSX3_HOST_TERRAIN_ORIGINAL,SSX3_HOST_AA_OFF};}
static inline int ssx3_host_video_quality_valid(const struct ssx3_host_video_quality *q)
{return q&&(q->anisotropy==0||q->anisotropy==2||q->anisotropy==4||q->anisotropy==8||q->anisotropy==16)&&q->mip_bias_quarters>=-8&&q->mip_bias_quarters<=8&&q->brightness>=50&&q->brightness<=150&&(unsigned)q->terrain_detail<SSX3_HOST_TERRAIN_COUNT&&(unsigned)q->antialiasing<SSX3_HOST_AA_COUNT;}
static inline int ssx3_host_video_quality_equal(const struct ssx3_host_video_quality *a,const struct ssx3_host_video_quality *b)
{return a->anisotropy==b->anisotropy&&a->mip_bias_quarters==b->mip_bias_quarters&&a->brightness==b->brightness&&a->terrain_detail==b->terrain_detail&&a->antialiasing==b->antialiasing;}
#endif
