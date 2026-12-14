#include "scene/settings/setting_decode.h"
#include <string.h>
void ssx3_scene_setting_name_decode(struct ssx3_scene_setting_name *out,const uint8_t packed[8])
{
 uint32_t value=(uint32_t)packed[0]|(uint32_t)packed[1]<<8|
  (uint32_t)packed[2]<<16|(uint32_t)packed[3]<<24;
 uint32_t tag=(uint32_t)packed[4]|(uint32_t)packed[5]<<8|
  (uint32_t)packed[6]<<16|(uint32_t)packed[7]<<24;
 out->resolved=tag==0x00123400u;
 memcpy(&out->palette_index,&value,sizeof value);
 memcpy(out->bytes,packed,sizeof out->bytes);
}
