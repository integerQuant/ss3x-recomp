#include "native_scene_light_base.h"
/* Original 152480 tests the first physical byte before checking whether the
 * two-word value is already resolved; any index with low byte zero falls back. */
static unsigned first_byte(const struct ssx3_scene_setting_name *name)
{
 return name->resolved ? ((uint32_t)name->palette_index & 0xffu) : name->bytes[0];
}
const struct ssx3_quadratic_lighting *ssx3_scene_light_base_select(
 const struct ssx3_scene_light_palette *palette,struct ssx3_scene_lighting_setting *setting,
 int32_t default_index)
{
 struct ssx3_scene_setting_name *name=&setting->current[3];
 if(!first_byte(name)) {
  name=&setting->current[0];
  if(!first_byte(name))return ssx3_scene_light_palette_index(palette,default_index);
 }
 return ssx3_scene_light_palette_resolve(palette,name);
}
const struct ssx3_quadratic_lighting *ssx3_scene_light_base_configured(
 const struct ssx3_scene_light_palette *palette,struct ssx3_scene_setting_name *name,
 int32_t default_index)
{
 return ssx3_scene_light_palette_default(palette,name,default_index);
}
