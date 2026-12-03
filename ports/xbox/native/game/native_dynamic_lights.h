#ifndef SSX3_NATIVE_DYNAMIC_LIGHTS_H
#define SSX3_NATIVE_DYNAMIC_LIGHTS_H
#include <stdint.h>
#include <stddef.h>

/* Process-owned light records replace the original provider's backing. The
 * kind controls which actual fields are initialized and consumed. */
struct ssx3_dynamic_light {
 float direction[3];
 int32_t kind;
 float position[3],range;
 float color[4];
 int32_t attenuation;
 float cone,exponent;
};
struct ssx3_dynamic_lights {
 struct ssx3_dynamic_light *items;
 size_t count;
 int32_t baseline,cursor,peak;
};
struct ssx3_dynamic_light_rig {uint32_t selectors[4];};
/* One real process owner; initially only each light's kind is initialized. */
int ssx3_dynamic_lights_open(struct ssx3_dynamic_lights *,int32_t baseline);
void ssx3_dynamic_lights_close(struct ssx3_dynamic_lights *);
/* 1B8FD0 and 1B8FB0: index admission happens at the ownership boundary. */
int ssx3_dynamic_lights_allocate(struct ssx3_dynamic_lights *,int32_t *index);
struct ssx3_dynamic_light *ssx3_dynamic_lights_admit(struct ssx3_dynamic_lights *,int32_t index);
void ssx3_dynamic_lights_reset_cursor(struct ssx3_dynamic_lights *);
/* Original typed light writers. Inputs must be disjoint from the destination. */
void ssx3_dynamic_light_ambient(struct ssx3_dynamic_light *,const float color[4],float scale);
void ssx3_dynamic_light_directional(struct ssx3_dynamic_light *,const float color[4],const float direction[3]);
void ssx3_dynamic_light_point(struct ssx3_dynamic_light *,const float color[4],const float position[3],float range,int32_t attenuation);
void ssx3_dynamic_light_spot(struct ssx3_dynamic_light *,const float color[4],const float position[3],const float direction[3],float cone,float range,int32_t attenuation,float exponent);
/* 1B94C0 allocates all four process slots before publishing the rig. */
int ssx3_dynamic_light_rig_create(struct ssx3_dynamic_lights *,struct ssx3_dynamic_light_rig *,
 const float ambient[4],const float direction1[3],const float color1[4],
 const float direction2[3],const float color2[4],const float direction3[3],const float color3[4]);
#endif
