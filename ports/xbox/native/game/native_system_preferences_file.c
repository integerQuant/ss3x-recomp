#include "native_system_timezone.h"
#include <errno.h>
#include <stdio.h>
int ssx3_native_system_preferences_load(struct ssx3_native_system_preferences_owner *out,
 const char *path,uint32_t boot_video_mode,const struct ssx3_native_game_region_service *region,
 const struct ssx3_native_original_preferences_override *overrides)
{
 if(!out||!path)return EINVAL;
 FILE *file=fopen(path,"rb");if(!file)return errno;
 unsigned char bytes[256];size_t count=fread(bytes,1,sizeof bytes,file);
 int error=0;if(count!=sizeof bytes)error=ferror(file)?(errno?errno:EIO):EINVAL;
 if(!error){int extra=fgetc(file);if(extra!=EOF)error=EINVAL;else if(ferror(file))error=errno?errno:EIO;}
 if(fclose(file)&&!error)error=errno?errno:EIO;
 if(error)return error;
 return ssx3_native_system_preferences_decode(out,bytes,sizeof bytes,boot_video_mode,region,overrides);
}

int ssx3_native_system_preferences_load_production(struct ssx3_native_system_preferences_owner *out,const char *path)
{
 const struct ssx3_native_original_preferences_override policy={0,0,1};
 return ssx3_native_system_preferences_load(out,path,1,NULL,&policy);
}
