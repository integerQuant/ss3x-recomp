#include "host_install.h"
#include "host_video_preferences.h"
#include <SDL.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

static const char filename[]="video.conf";
static _Atomic unsigned long sequence;

void ssx3_host_video_preferences_defaults(struct ssx3_host_video_preferences *p)
{if(p){memset(p,0,sizeof *p);p->version=11;p->physics_hz=p->frame_limit=60;p->quality=ssx3_host_video_quality_defaults();p->render_width=1280;p->render_height=960;p->width=p->window_width=1280;p->height=p->window_height=960;}}
void ssx3_host_video_preferences_defaults_geometry(struct ssx3_host_video_preferences *p,uint32_t w,uint32_t h)
{if(p){ssx3_host_video_preferences_defaults(p);p->width=p->window_width=w;p->height=p->window_height=h;}}
static int extent(uint32_t w,uint32_t h)
{return w&&h&&w<=SSX3_HOST_VIDEO_OUTPUT_MAX_AXIS&&h<=SSX3_HOST_VIDEO_OUTPUT_MAX_AXIS&&(uint64_t)w*h*4u<=SSX3_HOST_VIDEO_OUTPUT_MAX_BYTES;}
int ssx3_host_video_render_extent(const struct ssx3_host_video_preferences *p,uint32_t *width,uint32_t *height)
{
 if(!p||!width||!height)return EINVAL;
 if((unsigned)p->quality.antialiasing>=SSX3_HOST_AA_COUNT)return EINVAL;
 uint64_t scale=p->quality.antialiasing==SSX3_HOST_AA_SSAA_2X?2u:1u;
 uint64_t w=(uint64_t)p->render_width*scale,h=(uint64_t)p->render_height*scale;
 if(!w||!h||w>SSX3_HOST_RENDER_MAX_AXIS||h>SSX3_HOST_RENDER_MAX_AXIS||w*h*4u>SSX3_HOST_RENDER_MAX_BYTES)return ERANGE;
 *width=(uint32_t)w;*height=(uint32_t)h;return 0;
}
const uint32_t ssx3_host_video_frame_limits[SSX3_FRAME_LIMIT_COUNT]={60,90,120,144,165,180,240,400};
int ssx3_host_video_frame_limit_valid(uint32_t fps)
{
 for(unsigned i=0;i<SSX3_FRAME_LIMIT_COUNT;i++)if(fps==ssx3_host_video_frame_limits[i])return 1;
 return 0;
}
int ssx3_host_video_preferences_validate(const struct ssx3_host_video_preferences *p)
{
 if(!p)return EINVAL;if(p->version!=11)return ENOTSUP;
 if(!ssx3_host_video_quality_valid(&p->quality))return ERANGE;
 if((p->physics_hz!=60&&p->physics_hz!=90)||!ssx3_host_video_frame_limit_valid(p->frame_limit))return ERANGE;
 if(!extent(p->width,p->height)||!extent(p->window_width,p->window_height))return ERANGE;
 if(p->render_width<640||p->render_height<480||p->render_width>SSX3_HOST_RENDER_MAX_AXIS||p->render_height>SSX3_HOST_RENDER_MAX_AXIS||
    (uint64_t)p->render_width*p->render_height*4u>SSX3_HOST_RENDER_MAX_BYTES||
    (unsigned)p->aspect>=SSX3_HOST_VIDEO_ASPECT_COUNT||
    ssx3_host_video_aspect_extent(p->render_width,p->render_height)!=p->aspect)return ERANGE;
 uint32_t render_width,render_height;int render_error=ssx3_host_video_render_extent(p,&render_width,&render_height);if(render_error)return render_error;
 if((unsigned)p->mode>SSX3_HOST_VIDEO_FULLSCREEN||(unsigned)p->presentation>=SSX3_HOST_VIDEO_PRESENT_COUNT||p->window_positioned>1)return EINVAL;
 if(!memchr(p->display.name,0,sizeof p->display.name))return EINVAL;
 if(p->mode==SSX3_HOST_VIDEO_FULLSCREEN){if(!p->format||!p->refresh)return EINVAL;}
 else if(p->format||p->refresh)return EINVAL;
 if(p->display.name_hash&&(!p->display.name[0]||!p->display.width||!p->display.height))return EINVAL;
 if(!p->display.name_hash&&p->display.name[0])return EINVAL;
 return 0;
}
int ssx3_host_video_preferences_equal(const struct ssx3_host_video_preferences *a,const struct ssx3_host_video_preferences *b)
{
 if(!a||!b)return 0;
 return a->physics_hz==b->physics_hz&&a->frame_limit==b->frame_limit&&ssx3_host_video_quality_equal(&a->quality,&b->quality)&&a->aspect==b->aspect&&a->render_width==b->render_width&&a->render_height==b->render_height&&a->presentation==b->presentation&&a->mode==b->mode&&a->width==b->width&&a->height==b->height&&a->refresh==b->refresh&&a->format==b->format&&
 a->display.name_hash==b->display.name_hash&&!strncmp(a->display.name,b->display.name,sizeof a->display.name)&&
 a->display.x==b->display.x&&a->display.y==b->display.y&&a->display.width==b->display.width&&a->display.height==b->display.height;
}
static int directory_open(int *out)
{
 const struct ssx3_host_install *install=ssx3_host_install_current();
 if(install){
  int fd=fcntl(install->root,F_DUPFD_CLOEXEC,0);if(fd<0)return errno;
  *out=fd;return 0;
 }
 char *path=SDL_GetPrefPath("ssx3-recomp","ssx3");if(!path)return EIO;
 size_t length=strlen(path);while(length>1&&path[length-1]=='/')path[--length]=0;
 int fd=open(path,O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);int e=fd<0?errno:0;
 SDL_free(path);if(e)return e;*out=fd;return 0;
}
static int sync_fd(int fd)
{while(fsync(fd)<0){if(errno!=EINTR)return errno;}return 0;}
static int close_fd(int fd)
{return close(fd)<0?errno:0;}
static int emit(const struct ssx3_host_video_preferences *p,char *buf,size_t capacity,size_t *length,unsigned version)
{
 char name[511];static const char digits[]="0123456789abcdef";size_t count=strlen(p->display.name);
 for(size_t i=0;i<count;i++){unsigned c=(unsigned char)p->display.name[i];name[2*i]=digits[c>>4];name[2*i+1]=digits[c&15];}name[2*count]=0;
 char presentation[384]={0};if(version>=3){int n=snprintf(presentation,sizeof presentation,"\npresentation %u",(unsigned)p->presentation);if(n<0||(size_t)n>=sizeof presentation)return EOVERFLOW;
  if(version>=4){int k=snprintf(presentation+n,sizeof presentation-(size_t)n,"\nrender_width %" PRIu32 "\nrender_height %" PRIu32,p->render_width,p->render_height);if(k<0||(size_t)k>=sizeof presentation-(size_t)n)return EOVERFLOW;n+=k;
   if(version>=5){k=snprintf(presentation+n,sizeof presentation-(size_t)n,"\naspect %u",(unsigned)p->aspect);if(k<0||(size_t)k>=sizeof presentation-(size_t)n)return EOVERFLOW;n+=k;
    if(version>=6){k=snprintf(presentation+n,sizeof presentation-(size_t)n,"\nanisotropy %" PRIu32 "\nmip_bias_quarters %" PRId32 "\nbrightness %" PRIu32,p->quality.anisotropy,p->quality.mip_bias_quarters,p->quality.brightness);if(k<0||(size_t)k>=sizeof presentation-(size_t)n)return EOVERFLOW;n+=k;
     if(version>=7){k=snprintf(presentation+n,sizeof presentation-(size_t)n,"\nterrain_detail %u",(unsigned)p->quality.terrain_detail);if(k<0||(size_t)k>=sizeof presentation-(size_t)n)return EOVERFLOW;n+=k;
      if(version>=8){k=snprintf(presentation+n,sizeof presentation-(size_t)n,"\nantialiasing %u",(unsigned)p->quality.antialiasing);if(k<0||(size_t)k>=sizeof presentation-(size_t)n)return EOVERFLOW;n+=k;
       if(version>=11){k=snprintf(presentation+n,sizeof presentation-(size_t)n,"\nphysics_hz %" PRIu32 "\nframe_limit %" PRIu32,p->physics_hz,p->frame_limit);if(k<0||(size_t)k>=sizeof presentation-(size_t)n)return EOVERFLOW;}}}}}}}
 int n=snprintf(buf,capacity,"SSX3_VIDEO %u\nwidth %" PRIu32 "\nheight %" PRIu32 "\nmode %u%s\nrefresh %" PRIu32 "\nformat %" PRIu32 "\nhash %" PRIu64 "\nname %s\nx %" PRId32 "\ny %" PRId32 "\nbounds_width %" PRIu32 "\nbounds_height %" PRIu32 "\nordinal %" PRIu32 "\nwindow_x %" PRId32 "\nwindow_y %" PRId32 "\nwindow_width %" PRIu32 "\nwindow_height %" PRIu32 "\nwindow_positioned %" PRIu32 "\n",version,p->width,p->height,(unsigned)p->mode,presentation,p->refresh,p->format,p->display.name_hash,name,p->display.x,p->display.y,p->display.width,p->display.height,p->display.ordinal,p->window_x,p->window_y,p->window_width,p->window_height,p->window_positioned);
 if(n<0||(size_t)n>=capacity)return EOVERFLOW;*length=(size_t)n;return 0;
}
static int number(char **cursor,const char *label,int is_signed,uint64_t maximum,int64_t *out)
{
 size_t n=strlen(label);if(strncmp(*cursor,label,n))return EINVAL;char *p=*cursor+n,*end;
 if(is_signed&&*p=='-')p++;if(*p<'0'||*p>'9')return EINVAL;
 errno=0;if(is_signed){intmax_t value=strtoimax(*cursor+n,&end,10);if(errno==ERANGE||value<INT32_MIN||value>INT32_MAX)return ERANGE;*out=(int64_t)value;}
 else {uintmax_t value=strtoumax(*cursor+n,&end,10);if(errno==ERANGE||value>maximum)return ERANGE;uint64_t bits=(uint64_t)value;memcpy(out,&bits,sizeof bits);}
 *cursor=end;return 0;
}
static int read_file(int dir,struct ssx3_host_video_preferences *out,unsigned *found)
{
 *found=0;int fd=openat(dir,filename,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
 if(fd<0)return errno==ENOENT?0:errno;
 struct stat st;int e=0;char buf[2049];size_t used=0;
 if(fstat(fd,&st)<0)e=errno;else if(!S_ISREG(st.st_mode))e=EINVAL;else if(st.st_size<0||st.st_size>2048)e=EFBIG;
 while(!e&&used<sizeof buf){ssize_t n=read(fd,buf+used,sizeof buf-used);if(n<0){if(errno==EINTR)continue;e=errno;break;}if(!n)break;used+=(size_t)n;}
 if(!e&&used>2048)e=EFBIG;int c=close_fd(fd);if(!e)e=c;if(e)return e;buf[used]=0;
 struct ssx3_host_video_preferences p;ssx3_host_video_preferences_defaults(&p);char *cur=buf;int64_t value=0;
 e=number(&cur,"SSX3_VIDEO ",0,UINT32_MAX,&value);if(e)return e;uint32_t version=(uint32_t)value;
 if(version!=1&&version!=2&&version!=3&&version!=4&&version!=5&&version!=6&&version!=7&&version!=8&&version!=9&&version!=10&&version!=11)return ENOTSUP;
 #define U(label,dest) do{e=number(&cur,label,0,UINT32_MAX,&value);if(e)return e;(dest)=(uint32_t)value;}while(0)
 #define S(label,dest) do{e=number(&cur,label,1,0,&value);if(e)return e;(dest)=(int32_t)value;}while(0)
 U("\nwidth ",p.width);U("\nheight ",p.height);
 if(version==1){if(!p.width||!p.height||p.width>2048||p.height>2048||(uint64_t)p.width*p.height*4u>UINT64_C(16777216))return ERANGE;p.window_width=p.width;p.window_height=p.height;}
 else {uint32_t m;U("\nmode ",m);p.mode=(enum ssx3_host_video_mode_kind)m;if(version>=3){U("\npresentation ",m);p.presentation=(enum ssx3_host_video_presentation)m;}if(version>=4){U("\nrender_width ",p.render_width);U("\nrender_height ",p.render_height);}if(version>=5){U("\naspect ",m);p.aspect=(enum ssx3_host_video_aspect)m;}if(version>=6){U("\nanisotropy ",p.quality.anisotropy);S("\nmip_bias_quarters ",p.quality.mip_bias_quarters);U("\nbrightness ",p.quality.brightness);}if(version>=7){U("\nterrain_detail ",m);p.quality.terrain_detail=(enum ssx3_host_terrain_detail)m;}if(version>=8){U("\nantialiasing ",m);p.quality.antialiasing=(enum ssx3_host_antialiasing)m;}if(version>=11){U("\nphysics_hz ",p.physics_hz);U("\nframe_limit ",p.frame_limit);}U("\nrefresh ",p.refresh);U("\nformat ",p.format);
  e=number(&cur,"\nhash ",0,UINT64_MAX,&value);if(e)return e;memcpy(&p.display.name_hash,&value,sizeof value);
  if(strncmp(cur,"\nname ",6))return EINVAL;cur+=6;size_t i=0;
  while(*cur&&*cur!='\n'){if(i>=255||!cur[1])return EINVAL;int a=cur[0]>='0'&&cur[0]<='9'?cur[0]-'0':cur[0]>='a'&&cur[0]<='f'?cur[0]-'a'+10:-1;
   int b=cur[1]>='0'&&cur[1]<='9'?cur[1]-'0':cur[1]>='a'&&cur[1]<='f'?cur[1]-'a'+10:-1;if(a<0||b<0||!(a|b))return EINVAL;p.display.name[i++]=(char)((a<<4)|b);cur+=2;}p.display.name[i]=0;
  S("\nx ",p.display.x);S("\ny ",p.display.y);U("\nbounds_width ",p.display.width);U("\nbounds_height ",p.display.height);U("\nordinal ",p.display.ordinal);
  S("\nwindow_x ",p.window_x);S("\nwindow_y ",p.window_y);U("\nwindow_width ",p.window_width);U("\nwindow_height ",p.window_height);U("\nwindow_positioned ",p.window_positioned);}
 #undef U
 #undef S
 if(version==8&&(unsigned)p.quality.antialiasing>SSX3_HOST_AA_SSAA_2X)return EINVAL;
 if(version==9&&(unsigned)p.quality.antialiasing>SSX3_HOST_AA_SMAA)return EINVAL;
 if(cur[0]!='\n'||cur[1]||((size_t)(cur+1-buf))!=used)return EINVAL;
 e=ssx3_host_video_preferences_validate(&p);if(e)return e;
 char canonical[2049];size_t length=0;
 if(version==1){int n=snprintf(canonical,sizeof canonical,"SSX3_VIDEO 1\nwidth %" PRIu32 "\nheight %" PRIu32 "\n",p.width,p.height);if(n<0||(size_t)n>=sizeof canonical)return EOVERFLOW;length=(size_t)n;}
 else {e=emit(&p,canonical,sizeof canonical,&length,version);if(e)return e;}
 if(length!=used||memcmp(buf,canonical,used))return EINVAL;*out=p;*found=1;return 0;
}
int ssx3_host_video_preferences_load(struct ssx3_host_video_preferences *p,unsigned *loaded)
{
 if(!p||!loaded)return EINVAL;ssx3_host_video_preferences_defaults(p);*loaded=0;
 int dir,e=directory_open(&dir);if(e)return e;
 struct ssx3_host_video_preferences candidate;unsigned found=0;
 e=read_file(dir,&candidate,&found);int c=close_fd(dir);if(!e)e=c;
 if(!e&&found){*p=candidate;*loaded=1;}return e;
}
int ssx3_host_video_preferences_save(const struct ssx3_host_video_preferences *p,unsigned *committed)
{
 if(!committed)return EINVAL;*committed=0;int e=ssx3_host_video_preferences_validate(p);if(e)return e;
 int dir;e=directory_open(&dir);if(e)return e;
 struct ssx3_host_video_preferences existing;unsigned found=0;
 e=read_file(dir,&existing,&found);if(e)goto done;
 char name[96];int fd=-1;unsigned created=0;
 for(unsigned attempt=0;attempt<128;attempt++){
  unsigned long id=atomic_fetch_add_explicit(&sequence,1,memory_order_relaxed);
  int n=snprintf(name,sizeof name,".video.%ld.%lu.tmp",(long)getpid(),id);
  if(n<0||(size_t)n>=sizeof name){e=EOVERFLOW;break;}
  fd=openat(dir,name,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600);
  if(fd>=0){created=1;break;}if(errno!=EEXIST){e=errno;break;}
 }
 if(fd<0){if(!e)e=EEXIST;goto done;}
 char data[2049];size_t size=0;e=emit(p,data,sizeof data,&size,11);
 for(size_t at=0;!e&&at<size;){ssize_t n=write(fd,data+at,size-at);
  if(n<0){if(errno==EINTR)continue;e=errno;}else if(!n)e=EIO;else at+=(size_t)n;}
 if(!e)e=sync_fd(fd);int c=close_fd(fd);if(!e)e=c;
 if(!e){struct ssx3_host_video_preferences again;unsigned present=0;e=read_file(dir,&again,&present);}
 if(!e){if(renameat(dir,name,dir,filename)<0)e=errno;else {created=0;*committed=1;e=sync_fd(dir);}}
 if(created&&unlinkat(dir,name,0)<0&&!e)e=errno;
 done:
 {int c=close_fd(dir);if(!e)e=c;}return e;
}
