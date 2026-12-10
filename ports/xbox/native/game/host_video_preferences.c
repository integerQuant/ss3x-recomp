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
{if(p)*p=(struct ssx3_host_video_preferences){1,1280,960};}
int ssx3_host_video_preferences_validate(const struct ssx3_host_video_preferences *p)
{
 if(!p)return EINVAL;
 if(p->version!=1)return ENOTSUP;
 if(!p->width||!p->height||p->width>2048||p->height>2048)return ERANGE;
 if((uint64_t)p->width*p->height*4u>UINT64_C(16777216))return ERANGE;
 return 0;
}
static int directory_open(int *out)
{
 char *path=SDL_GetPrefPath("ssx3-recomp","ssx3");if(!path)return EIO;
 size_t length=strlen(path);while(length>1&&path[length-1]=='/')path[--length]=0;
 int fd=open(path,O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);int e=fd<0?errno:0;
 SDL_free(path);if(e)return e;*out=fd;return 0;
}
static int sync_fd(int fd)
{while(fsync(fd)<0){if(errno!=EINTR)return errno;}return 0;}
static int close_fd(int fd)
{return close(fd)<0?errno:0;}
static int read_file(int dir,struct ssx3_host_video_preferences *out,unsigned *found)
{
 *found=0;int fd=openat(dir,filename,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
 if(fd<0)return errno==ENOENT?0:errno;
 struct stat st;int e=0;char buf[129];size_t used=0;
 if(fstat(fd,&st)<0)e=errno;
 else if(!S_ISREG(st.st_mode))e=EINVAL;
 else if(st.st_size<0||st.st_size>128)e=EFBIG;
 while(!e&&used<sizeof buf){ssize_t n=read(fd,buf+used,sizeof buf-used);
  if(n<0){if(errno==EINTR)continue;e=errno;break;}if(!n)break;used+=(size_t)n;}
 if(!e&&used>128)e=EFBIG;
 int c=close_fd(fd);if(!e)e=c;if(e)return e;
 buf[used]=0;
 struct ssx3_host_video_preferences p;uint32_t *fields[]={&p.version,&p.width,&p.height};
 const char *labels[]={"SSX3_VIDEO ","\nwidth ","\nheight "};char *cursor=buf;
 for(unsigned i=0;i<3;i++){
  size_t length=strlen(labels[i]);if(strncmp(cursor,labels[i],length))return EINVAL;cursor+=length;
  if(*cursor<'0'||*cursor>'9')return EINVAL;
  errno=0;char *end;uintmax_t value=strtoumax(cursor,&end,10);
  if(errno==ERANGE||value>UINT32_MAX)return ERANGE;*fields[i]=(uint32_t)value;cursor=end;
 }
 if(cursor[0]!='\n'||cursor[1]!=0||(size_t)(cursor+1-buf)!=used)return EINVAL;
 if((e=ssx3_host_video_preferences_validate(&p)))return e;
 char canonical[129];int n=snprintf(canonical,sizeof canonical,"SSX3_VIDEO %" PRIu32 "\nwidth %" PRIu32 "\nheight %" PRIu32 "\n",p.version,p.width,p.height);
 if(n<0||(size_t)n!=used||memcmp(buf,canonical,used))return EINVAL;
 *out=p;*found=1;return 0;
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
 char data[129];int size=snprintf(data,sizeof data,"SSX3_VIDEO %" PRIu32 "\nwidth %" PRIu32 "\nheight %" PRIu32 "\n",p->version,p->width,p->height);
 if(size<0||(size_t)size>=sizeof data)e=EOVERFLOW;
 for(size_t at=0;!e&&at<(size_t)size;){ssize_t n=write(fd,data+at,(size_t)size-at);
  if(n<0){if(errno==EINTR)continue;e=errno;}else if(!n)e=EIO;else at+=(size_t)n;}
 if(!e)e=sync_fd(fd);int c=close_fd(fd);if(!e)e=c;
 if(!e){struct ssx3_host_video_preferences again;unsigned present=0;e=read_file(dir,&again,&present);}
 if(!e){if(renameat(dir,name,dir,filename)<0)e=errno;else {created=0;*committed=1;e=sync_fd(dir);}}
 if(created&&unlinkat(dir,name,0)<0&&!e)e=errno;
 done:
 {int c=close_fd(dir);if(!e)e=c;}return e;
}
