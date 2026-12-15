#include "services/startup/startup.h"
#include "services/numeric/renderer_numeric.h"
#include "platform/common/video_preferences.h"
#include "media/title_data.h"
#include "platform/common/art.h"
#include "services/errors/abort_font.h"
#include "services/startup/font_load.h"
#include "services/game/game_score_defaults.h"
#include "frontend/mountain/map.h"
#include "services/modes/game_mode_selection.h"
#include "services/game/map_texture_catalog.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t le32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}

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
int ssx3_startup_parse(struct ssx3_startup_options *options, int argc, char **argv, int offline) {
  *options = (struct ssx3_startup_options){.check = offline, .game_arguments = argc};
  for (int i = 1; i < argc; ++i) {
    const char *arg = argv[i];
    if (!offline && !strcmp(arg, "--")) { options->game_arguments = i + 1; break; }
    if (!strcmp(arg, "--portable")) options->portable = 1;
    else if (!strcmp(arg, "--check")) options->check = 1;
    else if (!strcmp(arg, "--classic") || !strcmp(arg, "--remix")) {
      if (options->art_style != SSX3_ART_DEFAULT) {
        fprintf(stderr, "Choose one artwork style\n");
        return EINVAL;
      }
      options->art_style = !strcmp(arg, "--remix") ? SSX3_ART_REMIX : SSX3_ART_CLASSIC;
    } else if (!strcmp(arg, "--help")) {
      printf("usage: %s [--portable] [--classic | --remix] [--check] [GAME.iso | ssx3.pak]%s\n",
             argv[0], offline ? "" : " [-- game arguments]");
      options->help = 1;
      return 0;
    } else if (arg[0] == '-' || options->path) {
      fprintf(stderr, "Unexpected argument %s\n", arg);
      return EINVAL;
    } else options->path = arg;
  }
  return 0;
}

int ssx3_startup_open(const struct ssx3_startup_options *options, struct ssx3_host_install *install,
                      struct ssx3_installation *media, ssx3_native_output_settings *audio) {
  int e = ssx3_host_install_open(install, options->path, options->portable, !options->check);
  if (e) {
    if (e == EBUSY || e == EWOULDBLOCK) fprintf(stderr, "User data is already in use.\n");
    else if (e != ECANCELED) fprintf(stderr, "Cannot open user data or find media. Pass one USA retail XISO or ssx3.pak.\n");
    return e;
  }
  if (options->art_style != SSX3_ART_DEFAULT) install->art_style = options->art_style;
  e = ssx3_installation_open(media, install->media, options->check);
  if (e) {
    fprintf(stderr, "Cannot open USA retail disc or game package: %s\n", install->media);
    return e;
  }
  struct ssx3_title_data data;
  e = ssx3_title_data_open(&data, media->tables, media->bytes);
  if (e) return e;
  uint32_t tail[24];
  for (unsigned i = 0; i < 24; ++i) tail[i] = le32(data.audio + 4*i);
  if (ssx3_native_output_settings_resolve(install->mono, 0, install->mono, 1, tail, 24, audio) != SSX3_OUTPUT_OK)
    return EINVAL;
  return options->check ? 0 : ssx3_host_install_remember(install);
}

int ssx3_startup_close(struct ssx3_host_install *install, struct ssx3_installation *media) {
  int e = ssx3_installation_close(media);
  int closed = ssx3_host_install_close(install);
  return e ? e : closed;
}

int ssx3_startup_check(const struct ssx3_startup_options *options) {
  if (!options->check) return EINVAL;
  if (!ssx3_native_numeric_thread_init()) return EIO;
  struct ssx3_host_install install = {.root = SSX3_HOST_CLOSED, .lock = SSX3_HOST_CLOSED, .saves = SSX3_HOST_CLOSED};
  struct ssx3_installation media = {0};
  ssx3_native_output_settings audio;
  int e = ssx3_startup_open(options, &install, &media, &audio);
  struct ssx3_host_video_preferences video;
  unsigned loaded = 0;
  if (!e) e = ssx3_host_video_preferences_load(&video, &loaded);
  if (!e) e = check_data(&media);
  int packaged = media.packaged, portable = install.portable;
  enum ssx3_art_style style = install.art_style;
  int closed = ssx3_startup_close(&install, &media);
  if (!e) e = closed;
  if (!e) printf("Verified USA %s, native tables and %s configuration.\n",
                 packaged ? "package" : "disc", portable ? "portable" : "user");
  if (!e && style != SSX3_ART_DEFAULT)
    printf("Interface style: %s\n", style == SSX3_ART_REMIX ? "Remix" : "Classic");
  return e;
}
