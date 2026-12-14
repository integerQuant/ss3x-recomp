#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "host_thread.h"
#include "host_install.h"
#include "host_art.h"
#include "native_abort_font.h"
#include "native_font_load.h"
#include "native_game_score_defaults.h"
#include "native_frontend_map.h"
#include "native_game_mode_selection.h"
#include "native_map_textures.h"
#include "native_package.h"
#include "native_title_data.h"
#include "native_title_entry.h"
#include "host_video_preferences.h"
#include "native_save_signing.h"
#include "native_system_timezone.h"
#include "startup_file.h"
#include <openssl/evp.h>
#include <openssl/crypto.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static uint32_t le32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}

/* Decode immutable bytes and the zero-filled section tail at load time. */
static int xbe_bytes(const unsigned char *p,size_t n,uint32_t address,void *out,size_t bytes)
{
 if(n<0x124||memcmp(p,"XBEH",4))return 0;
 uint32_t base=le32(p+0x104),count=le32(p+0x11c),table=le32(p+0x120);
 if(!count||count>96||table<base||(uint64_t)(table-base)+(uint64_t)count*56>n)return 0;
 unsigned found=0;
 for(uint32_t i=0;i<count;i++){
  const unsigned char *h=p+(size_t)(table-base)+(size_t)i*56;
  uint32_t va=le32(h+4),vsize=le32(h+8),raw=le32(h+12),size=le32(h+16);
  if((uint64_t)va+vsize>UINT64_C(0x100000000)||(uint64_t)raw+size>n)return 0;
  if(address<va||(uint64_t)address+bytes>(uint64_t)va+vsize)continue;
  if(found++)return 0;
  size_t offset=address-va,available=offset<size?size-offset:0;
  if(available>bytes)available=bytes;
  if(available)memcpy(out,p+raw+offset,available);
  memset((unsigned char *)out+available,0,bytes-available);
 }
 return found==1;
}

static int read_file(const char *path,unsigned char **out,size_t *bytes)
{
 int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW);if(fd<0)return errno;
 struct stat st;int error=0;unsigned char *p=NULL;
 if(fstat(fd,&st))error=errno;
 else if(!S_ISREG(st.st_mode)||st.st_size<=0||(uint64_t)st.st_size>SIZE_MAX)error=EINVAL;
 if(!error){p=malloc((size_t)st.st_size);if(!p)error=ENOMEM;}
 size_t at=0;
 while(!error&&at<(size_t)st.st_size){ssize_t got=read(fd,p+at,(size_t)st.st_size-at);
  if(got<0&&errno==EINTR)continue;
  if(got<=0){error=got<0?errno:EIO;break;}at+=(size_t)got;}
 if(close(fd)&&!error)error=errno;
 if(error){free(p);return error;}*out=p;*bytes=at;return 0;
}

static int read_key(const char *path,unsigned char **out,size_t *bytes)
{
 if(!path||!*path||!out||*out||!bytes)return EINVAL;
 int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW);if(fd<0)return errno;
 unsigned char raw[17];size_t at=0;struct stat st;int error=0;
 if(fstat(fd,&st))error=errno;else if(!S_ISREG(st.st_mode)||st.st_size!=16)error=EINVAL;
 while(!error&&at<sizeof raw){ssize_t got=read(fd,raw+at,sizeof raw-at);
  if(got<0&&errno==EINTR)continue;
  if(got<0){error=errno;break;}if(!got)break;at+=(size_t)got;
 }
 if(!error&&at!=16)error=EINVAL;
 if(close(fd)&&!error)error=errno;
 if(!error){unsigned char *key=malloc(16);if(!key)error=ENOMEM;else{memcpy(key,raw,16);*out=key;*bytes=16;}}
 OPENSSL_cleanse(raw,sizeof raw);return error;
}
static int title_audio(const unsigned char *xbe,size_t xbe_size,
 const unsigned char *settings,size_t settings_size,ssx3_native_output_settings *out)
{
 unsigned char raw[96],override[4];uint32_t tail[24];
 if(!xbe_bytes(xbe,xbe_size,0x389ea0,raw,sizeof raw)||
    !xbe_bytes(xbe,xbe_size,0x273b30,override,sizeof override))return EINVAL;
 for(unsigned i=0;i<24;i++)tail[i]=le32(raw+4*i);
 struct ssx3_native_system_preferences_owner preferences;
 int error=ssx3_native_system_preferences_decode(&preferences,settings,settings_size,1,NULL,NULL);
 if(error)return error;
 uint32_t flags=preferences.timezone.settings_available?le32(settings+0x98):0;
 unsigned erased=1;for(size_t i=0;i<settings_size;i++)if(settings[i]!=0xff){erased=0;break;}
 uint32_t status_bits=erased?UINT32_C(0xc0000184):
  preferences.timezone.settings_available?0:UINT32_C(0xc000009c);
 int32_t query_status;memcpy(&query_status,&status_bits,sizeof query_status);
 /* Native output is the analog host route; the game-visible mono/stereo
  * choice remains the actual EEPROM result. Digital-only modes refuse. */
 int result=ssx3_native_output_settings_resolve(le32(override),query_status,flags,1,tail,24,out);
 return result==SSX3_OUTPUT_OK?0:result==SSX3_OUTPUT_UNSUPPORTED?ENOTSUP:EINVAL;
}

static int check_font(const struct ssx3_installation *in,const char *key,const char *path)
{
 unsigned char *data=NULL,*pixels=NULL;size_t bytes=0;
 int e=ssx3_host_art_read("fonts",key,"ffn",&data,&bytes);
 if(e==ENOENT){
  ssx3_image_fs_entry entry;
  if(ssx3_image_fs_lookup(in->fs,(const unsigned char *)path,strlen(path),&entry).code||
     entry.directory||!entry.size||entry.size>64*1024*1024)return EBADMSG;
  data=malloc(entry.size);if(!data)return ENOMEM;
  e=ssx3_image_fs_read_at(in->fs,&entry,0,data,entry.size,&bytes).code||bytes!=entry.size?EIO:0;
 }
 struct ssx3_loaded_font font={0};
 if(!e&&ssx3_native_font_load(&font,data,bytes)!=SSX3_FONT_LOADED)e=EBADMSG;
 if(!e){
  unsigned size=font.atlas_size;
  e=ssx3_host_font_png(key,data,bytes,&pixels,&size);
  if(e==ENOENT)e=0;
  if(!e)printf("%s atlas %u x %u (logical %u)\n",key,size,size,font.atlas_size);
 }
 free(data);free(pixels);ssx3_native_font_close(&font);return e;
}
static int check_data(const struct ssx3_installation *in)
{
 struct ssx3_game_score_defaults scores;
 struct ssx3_frontend_map_catalog map;
 struct ssx3_map_texture_catalog textures;
 struct ssx3_game_mode_title_data modes;
 struct ssx3_native_abort_font error_font={0};
 if(!ssx3_game_score_defaults_decode_executable(&scores,in->tables,in->bytes)||
    ssx3_frontend_map_catalog_decode(&map,in->tables,in->bytes)||
    ssx3_map_texture_catalog_decode(&textures,in->tables,in->bytes)||
    ssx3_game_mode_title_decode(&modes,in->tables,in->bytes))return EBADMSG;
 if(ssx3_native_abort_font_load_executable(&error_font,in->tables,in->bytes)!=SSX3_ABORT_FONT_OK)return EBADMSG;
 printf("error atlas %u x %u (logical %u)\n",error_font.texture_size,error_font.texture_size,error_font.atlas_size);
 ssx3_native_abort_font_close(&error_font);
 int e=check_font(in,"fefont","data/fonts/fefont.ffn");
 if(!e)e=check_font(in,"hudfont","data/fonts/hudfont.ffn");
 if(e)return e;
 static const char *const names[]={"load","eng0","fre0","ger0","spa0"};
 for(unsigned i=0;i<5;i++){
  unsigned size=0;unsigned char *pixels=NULL;
  e=ssx3_host_art_png("startup",names[i],i?128:32,&pixels,&size);
  if(e==ENOENT)continue;
  if(e)return e;
  free(pixels);printf("startup/%s.png %u x %u\n",names[i],size,size);
 }
 return 0;
}
int main(int argc,char **argv)
{
 if(!ssx3_host_register_main_thread())return 1;
 int legacy=argc>=5&&argv[1][0]!='-'&&argv[2][0]!='-'&&argv[3][0]!='-';
 enum ssx3_art_style art_style=SSX3_ART_DEFAULT;
 int portable=0,check=0,game_arguments=1;
 const char *path=NULL;
 if(!legacy)for(;game_arguments<argc;game_arguments++){
  const char *arg=argv[game_arguments];
  if(!strcmp(arg,"--")){game_arguments++;break;}
  if(!strcmp(arg,"--portable"))portable=1;
  else if(!strcmp(arg,"--check"))check=1;
  else if(!strcmp(arg,"--classic")||!strcmp(arg,"--remix")){
   if(art_style!=SSX3_ART_DEFAULT){fprintf(stderr,"Choose one artwork style\n");return 2;}
   art_style=!strcmp(arg,"--remix")?SSX3_ART_REMIX:SSX3_ART_CLASSIC;
  }
  else if(!strcmp(arg,"--help")){
   printf("usage: %s [--portable] [--classic | --remix] [--check] [GAME.iso | ssx3.pak] [-- game arguments]\n",argv[0]);return 0;
  }else if(arg[0]=='-'||path){fprintf(stderr,"Unexpected argument %s\n",arg);return 2;}
  else path=arg;
 }
 struct ssx3_host_install install={.lock=-1,.root=-1,.saves=-1};
 struct ssx3_installation media={0};
 int error=0,fd=-1,save_fd=-1,exit_code=1;size_t xbe_size=0,settings_size=0,save_key_size=0,platform_key_size=0;
 unsigned char *xbe=NULL,*settings=NULL,*save_key=NULL,*platform_key=NULL;ssx3_startup_file *volume=NULL;
 const char **title_argv=NULL;
 ssx3_image_fs *fs=NULL;struct ssx3_native_title_entry *title=NULL;
 struct stat st;ssx3_native_output_settings audio;
 if(!legacy){
  error=ssx3_host_install_open(&install,path,portable,!check);
  if(error){fprintf(stderr,"Cannot open user data or find media. Pass one USA retail XISO or ssx3.pak.\n");goto done;}
  install.art_style=art_style;
  error=ssx3_installation_open(&media,install.media,check);
  if(error){fprintf(stderr,"Cannot open USA retail disc or game package: %s\n",install.media);goto done;}
  struct ssx3_title_data data;
  error=ssx3_title_data_open(&data,media.tables,media.bytes);if(error)goto done;
  uint32_t tail[24];for(unsigned i=0;i<24;i++)tail[i]=le32(data.audio+4*i);
  if(ssx3_native_output_settings_resolve(install.mono,0,install.mono,1,tail,24,&audio)!=SSX3_OUTPUT_OK){error=EINVAL;goto done;}
  if(!check&&(error=ssx3_host_install_remember(&install)))goto done;
  if(check){
   error=check_data(&media);if(error)goto done;
   printf("Verified USA %s, native tables and %s configuration.\n",media.packaged?"package":"disc",install.portable?"portable":"user");
   goto done;
  }
 }else{
 error=read_file(argv[2],&xbe,&xbe_size);if(error)goto done;
 error=ssx3_native_title_executable_authenticate(xbe,xbe_size);if(error)goto done;
 error=read_file(argv[3],&settings,&settings_size);if(error)goto done;
 error=title_audio(xbe,xbe_size,settings,settings_size,&audio);if(error)goto done;
 /* An absent signing capability is not a startup failure. The real save
  * operation admits it before any signed I/O; a supplied key must be valid. */
 game_arguments=5;
 if(game_arguments<argc&&strcmp(argv[game_arguments],"--save-platform-key")){
  if(!strncmp(argv[game_arguments],"--save-platform-key",19)){error=EINVAL;goto done;}
  if(strcmp(argv[game_arguments],"-")){error=read_key(argv[game_arguments],&save_key,&save_key_size);if(error)goto done;}
  ++game_arguments;
 }
 if(game_arguments<argc&&!strcmp(argv[game_arguments],"--save-platform-key")){
  if(game_arguments+1>=argc||!argv[game_arguments+1][0]||argv[game_arguments+1][0]=='-'){error=EINVAL;goto done;}
  error=read_key(argv[game_arguments+1],&platform_key,&platform_key_size);if(error)goto done;
  game_arguments+=2;
 }
 for(int i=game_arguments;i<argc;i++)if(!strncmp(argv[i],"--save-platform-key",19)){error=EINVAL;goto done;}
 save_fd=open(argv[4],O_RDONLY|O_DIRECTORY|O_CLOEXEC);if(save_fd<0){error=errno;goto done;}
 fd=open(argv[1],O_RDONLY|O_CLOEXEC|O_NOFOLLOW);if(fd<0){error=errno;goto done;}
 if(fstat(fd,&st)){error=errno;goto done;}
 if(!S_ISREG(st.st_mode)||st.st_size<=0){error=EINVAL;goto done;}
 ssx3_startup_file_prepared prepared={.version=SSX3_STARTUP_FILE_XP18_V1,.readonly_image_fd=fd,.image_bytes=(uint64_t)st.st_size};
 ssx3_startup_file_outcome file=ssx3_startup_file_init_runtime(&volume,&prepared);
 if(file.code){error=file.native_error?file.native_error:EIO;goto done;}
 if(close(fd)){fd=-1;error=errno;goto done;}fd=-1;
 ssx3_image_fs_outcome image=ssx3_image_fs_init_runtime(&fs,volume);
 if(image.code){error=image.native_error?image.native_error:EIO;goto done;}
 }
 int title_argc=1+argc-game_arguments;
 title_argv=calloc((size_t)title_argc+1,sizeof *title_argv);if(!title_argv){error=ENOMEM;goto done;}
 title_argv[0]=legacy?argv[2]:argv[0];for(int i=game_arguments;i<argc;i++)title_argv[1+i-game_arguments]=argv[i];
 struct ssx3_host_video_preferences video_preferences;unsigned video_loaded=0;
 int video_error=ssx3_host_video_preferences_load(&video_preferences,&video_loaded);
 if(video_error)fprintf(stderr,"NATIVE_VIDEO_PREFERENCES_DEFAULTS error=%d\n",video_error);
 unsigned saved_video=video_loaded;
 ssx3_host_install_video(&video_preferences,&video_loaded);
 uint32_t initial_width=1280,initial_height=960;
 if(video_loaded&&!saved_video&&video_preferences.quality.antialiasing==SSX3_HOST_AA_OFF){
  initial_width=video_preferences.render_width;initial_height=video_preferences.render_height;
 }
 struct ssx3_native_title_inputs in={0};
 in.video_preferences=video_preferences;in.video_preferences_loaded=video_loaded;
 in.filesystem=fs;in.executable=xbe;in.executable_bytes=xbe_size;in.settings=settings;in.settings_bytes=settings_size;
 in.save_dir_fd=save_fd;in.save_signature_key=save_key;in.save_signature_key_bytes=save_key_size;
 in.save_platform_key=platform_key;in.save_platform_key_bytes=platform_key_size;
 if(!legacy){
  in.filesystem=media.fs;in.executable=media.tables;in.executable_bytes=media.bytes;
  in.save_dir_fd=install.saves;
 }
 in.audio=&audio;in.geometry_slots=1500;
 /* Host rumble refresh and request lifetime, in milliseconds. */
 in.refresh=16;in.duration=100;
 in.argc=title_argc;in.argv=title_argv;
 in.initial_display=(struct ssx3_host_graphics_configuration){initial_width,initial_height,VK_FORMAT_R8G8B8A8_UNORM,VK_FORMAT_D32_SFLOAT_S8_UINT,VK_SAMPLE_COUNT_1_BIT};
 in.graphics.version=SSX3_STARTUP_NATIVE_GRAPHICS_V1;in.graphics.wait_ms=50;
 in.graphics.native.version=SSX3_NATIVE_GPU_WINDOW_V1;in.graphics.native.close_mode=SSX3_GRAPHICS_STOP_DRAIN;
 in.graphics.native.service.version=1;
 in.graphics.native.service.queue=(ssx3_graphics_jobs_limits){1,8,2,4,SSX3_HOST_RENDER_MAX_BYTES,UINT64_C(8)*SSX3_HOST_RENDER_MAX_BYTES};
 in.graphics.native.service.factory=(struct ssx3_host_graphics_options){1,SSX3_GPU_GL_AUTO,1,2,SSX3_HOST_RENDER_GPU_BUDGET,SSX3_HOST_RENDER_READBACK_BUDGET,initial_width,initial_height};
 ssx3_frame_clock_prepared pace={1,SSX3_FRAME_CLOCK_MONOTONIC_ABSOLUTE_V1,SSX3_FRAME_CLOCK_RATE,video_preferences.frame_limit,1};
 in.graphics.native.window=(struct ssx3_native_window_options){.version=1,.flags=SSX3_NATIVE_WINDOW_FIT_LINEAR_OPAQUE,
  .event_capacity=32,.width=video_preferences.window_width,.height=video_preferences.window_height,.maximum_readback_bytes=SSX3_HOST_VIDEO_OUTPUT_MAX_BYTES,.pacing=pace,
  .source_width=initial_width,.source_height=initial_height,.maximum_source_bytes=SSX3_HOST_RENDER_MAX_BYTES,.maximum_staging_bytes=SSX3_HOST_VIDEO_OUTPUT_MAX_BYTES,
  .startup_fallback_width=640,.startup_fallback_height=480};
 if(!ssx3_native_title_entry_open(&title,&in,&error))goto done;
 unsigned graphics_failure_reported=0;
 for(;;){
  struct ssx3_native_title_status status;uint64_t work_sequence;
  if(!ssx3_native_title_entry_work_sequence(title,&work_sequence,&error))break;
  if(!ssx3_native_title_entry_pump(title,&status,&error))break;
  if(status.graphics_error.code&&!graphics_failure_reported){
   const ssx3_native_graphics_outcome *g=&status.graphics_error;
   const struct ssx3_frame_present_error *f=&g->window_cause.inner;
   const struct ssx3_vk_error *v=g->has_native_image_error?&g->native_image_error:&f->native_error;
   fprintf(stderr,"NATIVE_TITLE_GRAPHICS_FAILURE code=%u native=%d cleanup=%d queue=%u result=%u window=%u window_cause=%u session=%u events=%u frame_code=%u frame_stage=%u frame_source=%u input_host=%u input_rumble=%u input_map=%u input_absent=%u input_cleanup=%u input_errno=%d input_samples=%u vk_status=%u vk_result=%d vk_has_result=%u vk_operation=%s vk_detail=\"%s\" sdk=\"%s\"\n",
    g->code,g->native_error,g->cleanup_error,g->queue.code,g->native_result.code,g->window.code,
    g->window_cause.code,g->window_cause.session,g->window_cause.events,f->code,f->stage,f->source,
    g->window.input.host,g->window.input.rumble,g->window.input.map,g->window.input.absent_reason,g->window.input.cleanup,g->window.input.native_error,g->window.input.sample_count,
    v->status,v->result,v->has_result,v->operation,v->detail,f->sdk_error);
   graphics_failure_reported=1;
  }
  if(status.graphics_retirement_error.code){
   fprintf(stderr,"graphics retirement retained: %u/%d\n",status.graphics_retirement_error.code,status.graphics_retirement_error.native_error);
   error=status.graphics_retirement_error.native_error?status.graphics_retirement_error.native_error:EIO;break;
  }
  if(status.cleanup_error){
   if(status.cleanup_error!=EAGAIN){error=status.cleanup_error;break;}
   if(!ssx3_native_title_entry_retry_cleanup(title,&error)&&error!=EBUSY)break;
  }
  if(status.source_finished){error=status.source_error;
   if(status.host_cancelled&&error==ECANCELED)error=0;
   if(!error&&status.graphics_error.code)error=status.graphics_error.native_error?status.graphics_error.native_error:EIO;
   break;}
  if(!ssx3_native_title_entry_idle_wait(title,work_sequence,&error))break;
 }
done:
 if(title){int close_error=0;if(!ssx3_native_title_entry_close(&title,&close_error)){
   fprintf(stderr,"title cleanup retained: %d\n",close_error);
   /* Source still owns every borrowed object; process exit retires OS handles. */
   return 1;
  }}
 if(!legacy){
  int cleanup=ssx3_installation_close(&media);if(!error)error=cleanup;
  ssx3_host_install_close(&install);
 }
 if(fs){ssx3_image_fs_outcome o=ssx3_image_fs_destroy(&fs);if(o.code&&!error)error=o.native_error?o.native_error:EIO;}
 if(volume){ssx3_startup_file_outcome o=ssx3_startup_file_destroy(&volume);if(o.code&&!error)error=o.native_error?o.native_error:EIO;}
 if(fd>=0&&close(fd)&&!error)error=errno;
 if(save_fd>=0&&close(save_fd)&&!error)error=errno;
 if(save_key)OPENSSL_cleanse(save_key,save_key_size);
 if(platform_key)OPENSSL_cleanse(platform_key,platform_key_size);
 free(platform_key);free(save_key);free(title_argv);free(settings);free(xbe);
 if(error)fprintf(stderr,"native title error: %s (%d)\n",strerror(error),error);else exit_code=0;
 return exit_code;
}
