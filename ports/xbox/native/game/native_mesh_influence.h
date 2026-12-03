#ifndef SSX3_NATIVE_MESH_INFLUENCE_H
#define SSX3_NATIVE_MESH_INFLUENCE_H
#include <stddef.h>
#include <stdint.h>
/* Native semantic form of one source influence. The remapped palette byte
 * and source group byte are game values, not resource addresses. */
struct __attribute__((packed,may_alias)) ssx3_mesh_influence { int16_t value;uint8_t palette,group; };
struct ssx3_mesh_influence_view {
 int32_t count;const struct ssx3_mesh_influence *values;size_t admitted_count;
};
enum ssx3_mesh_influence_match { SSX3_MESH_INFLUENCE_INVALID=-1,
 SSX3_MESH_INFLUENCE_DIFFERENT=0,SSX3_MESH_INFLUENCE_EQUAL=1 };
/* Original 1B2C60 can read beyond nominal count after its early exact-match
 * branches; admitted_count describes actual initialized native backing, not
 * a manufactured zero extension. Thresholds are the source signed integers. */
enum ssx3_mesh_influence_match ssx3_mesh_influence_compare(
 const struct ssx3_mesh_influence_view *,const struct ssx3_mesh_influence_view *,
 int32_t,int32_t,int32_t);
#endif
