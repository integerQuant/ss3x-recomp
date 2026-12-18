#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "services/saves/save_publication.h"
#include <stdio.h>
#include <stdatomic.h>
#include <time.h>
#include <errno.h>
#include <dirent.h>
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/types.h>
#include <unistd.h>

struct ssx3_native_save_directory {int fd;size_t children;struct ssx3_native_save_directory *parent;};
struct ssx3_native_save_file {int fd;struct ssx3_native_save_directory *directory;};
static int valid_name(const char *name)
{return name&&*name&&strcmp(name,".")&&strcmp(name,"..")&&!strchr(name,'/');}
static int publish_directory(struct ssx3_native_save_directory **out,int fd,
 struct ssx3_native_save_directory *parent)
{
 struct ssx3_native_save_directory *directory=malloc(sizeof *directory);
 if(!directory){close(fd);return ENOMEM;}
 *directory=(struct ssx3_native_save_directory){.fd=fd,.parent=parent};
 if(parent)parent->children++;
 *out=directory;return 0;
}
int ssx3_native_save_directory_open(struct ssx3_native_save_directory **out,int root_fd)
{
 if(!out||*out||root_fd<0)return EINVAL;
 int fd=fcntl(root_fd,F_DUPFD_CLOEXEC,0);if(fd<0)return errno;
 struct stat st;if(fstat(fd,&st)){int e=errno;close(fd);return e;}
 if(!S_ISDIR(st.st_mode)){close(fd);return ENOTDIR;}
 return publish_directory(out,fd,NULL);
}
int ssx3_native_save_directory_child(struct ssx3_native_save_directory **out,
 struct ssx3_native_save_directory *parent,const char *name,int create,int *created)
{
 if(created)*created=0;
 if(!out||*out||!parent||!valid_name(name)||!created||(create!=0&&create!=1))return EINVAL;
 if(create) {
  if(!mkdirat(parent->fd,name,0700))*created=1;
  else if(errno!=EEXIST)return errno;
 }
 int fd=openat(parent->fd,name,O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
 if(fd<0)return errno;
 return publish_directory(out,fd,parent);
}
int ssx3_native_save_directory_enumerate(struct ssx3_native_save_directory *directory,
 ssx3_native_save_directory_entry_fn callback,void *context)
{
 if(!directory||!callback)return EINVAL;
 /* A separate open file description preserves the owner's enumeration offset. */
 int fd=openat(directory->fd,".",O_RDONLY|O_DIRECTORY|O_CLOEXEC);if(fd<0)return errno;
 DIR *stream=fdopendir(fd);if(!stream){int e=errno;close(fd);return e;}
 int error=0;
 for(;;){errno=0;struct dirent *entry=readdir(stream);
  if(!entry){error=errno;break;}
  if(!strcmp(entry->d_name,".")||!strcmp(entry->d_name,".."))continue;
  error=callback(context,entry->d_name);if(error)break;
 }
 if(closedir(stream)&&!error)error=errno;
 return error;
}
int ssx3_native_save_directory_url(struct ssx3_native_save_directory *directory,char *url,size_t capacity)
{
 if(!directory||!url||capacity<8)return EINVAL;
 char link[64],path[PATH_MAX+1];
 snprintf(link,sizeof link,"/proc/self/fd/%d",directory->fd);
 ssize_t n=readlink(link,path,sizeof path);
 if(n<0)return errno;
 if((size_t)n>=sizeof path)return ENAMETOOLONG;
 if(!n||path[0]!='/')return EINVAL;
 path[n]=0;
 struct stat opened,current;
 if(fstat(directory->fd,&opened)||stat(path,&current))return errno;
 if(opened.st_dev!=current.st_dev||opened.st_ino!=current.st_ino)return ESTALE;
 static const char hex[]="0123456789ABCDEF";
 memcpy(url,"file://",7);size_t used=7;
 for(ssize_t i=0;i<n;i++){
  unsigned char c=path[i];
  if((c>='0'&&c<='9')||(c>='A'&&c<='Z')||(c>='a'&&c<='z')||strchr("/-._~",c)){
   if(capacity-used<2)return ENAMETOOLONG;
   url[used++]=(char)c;
  }else{
   if(capacity-used<4)return ENAMETOOLONG;
   url[used++]='%';url[used++]=hex[c>>4];url[used++]=hex[c&15];
  }
 }
 url[used]=0;return 0;
}
int ssx3_native_save_directory_capacity(struct ssx3_native_save_directory *directory,
 uint64_t *unit_bytes,uint64_t *available_units)
{
 if(!directory||!unit_bytes||!available_units)return EINVAL;
 struct statvfs st;if(fstatvfs(directory->fd,&st))return errno;
 *unit_bytes=st.f_frsize?st.f_frsize:st.f_bsize;
 *available_units=st.f_bavail;return 0;
}
int ssx3_native_save_directory_last_write(struct ssx3_native_save_directory *directory,uint64_t *timestamp)
{
 if(!directory||!timestamp)return EINVAL;
 struct stat st;if(fstat(directory->fd,&st))return errno;
 const int64_t epoch=INT64_C(11644473600);
 int64_t seconds=(int64_t)st.st_mtim.tv_sec;
 if(seconds < -epoch||seconds>INT64_MAX-epoch||st.st_mtim.tv_nsec<0||st.st_mtim.tv_nsec>=1000000000L)return EOVERFLOW;
 uint64_t shifted=(uint64_t)(seconds+epoch),fraction=(uint64_t)st.st_mtim.tv_nsec/100u;
 if(shifted>(UINT64_MAX-fraction)/UINT64_C(10000000))return EOVERFLOW;
 *timestamp=shifted*UINT64_C(10000000)+fraction;return 0;
}
int ssx3_native_save_directory_inspect_file(struct ssx3_native_save_directory *directory,
 const char *name,unsigned *regular,uint64_t *size)
{
 if(!directory||!valid_name(name)||!regular||!size)return EINVAL;
 struct stat st;if(fstatat(directory->fd,name,&st,AT_SYMLINK_NOFOLLOW))return errno;
 if(st.st_size<0)return EOVERFLOW;
 *regular=S_ISREG(st.st_mode)?1u:0u;*size=(uint64_t)st.st_size;return 0;
}
int ssx3_native_save_directory_remove(struct ssx3_native_save_directory *directory,
 const char *name,int is_directory)
{
 if(!directory||!valid_name(name)||(is_directory!=0&&is_directory!=1))return EINVAL;
 if(unlinkat(directory->fd,name,is_directory?AT_REMOVEDIR:0))return errno;
 return 0;
}
static int remove_tree_fd(int parent,const char *name)
{
 int fd=openat(parent,name,O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
 if(fd<0)return errno;
 DIR *stream=fdopendir(fd);if(!stream){int e=errno;close(fd);return e;}
 int error=0;
 for(;;){errno=0;struct dirent *entry=readdir(stream);
  if(!entry){error=errno;break;}
  if(!strcmp(entry->d_name,".")||!strcmp(entry->d_name,".."))continue;
  struct stat st;if(fstatat(fd,entry->d_name,&st,AT_SYMLINK_NOFOLLOW)){error=errno;break;}
  if(S_ISDIR(st.st_mode))error=remove_tree_fd(fd,entry->d_name);
  else if(unlinkat(fd,entry->d_name,0))error=errno;
  if(error)break;
 }
 if(closedir(stream)&&!error)error=errno;
 if(!error&&unlinkat(parent,name,AT_REMOVEDIR))error=errno;
 return error;
}
int ssx3_native_save_directory_remove_tree(struct ssx3_native_save_directory *directory,const char *name)
{
 if(!directory||!valid_name(name))return EINVAL;
 if(directory->children)return EBUSY;
 return remove_tree_fd(directory->fd,name);
}
int ssx3_native_save_directory_close(struct ssx3_native_save_directory **slot)
{
 if(!slot||!*slot)return EINVAL;
 struct ssx3_native_save_directory *directory=*slot;
 if(directory->children)return EBUSY;
 int result=close(directory->fd),error=result?errno:0;
 if(directory->parent)--directory->parent->children;
 free(directory);*slot=NULL;return error;
}
int ssx3_native_save_file_open(struct ssx3_native_save_file **out,
 struct ssx3_native_save_directory *directory,const char *name,
 enum ssx3_native_save_access access,enum ssx3_native_save_create create,unsigned *effects)
{
 if(effects)*effects=0;
 if(!out||*out||!directory||!valid_name(name)||!effects||access>SSX3_SAVE_READ_WRITE||
    create>SSX3_SAVE_REPLACE||access<SSX3_SAVE_READ||create<SSX3_SAVE_OPEN_EXISTING)return EINVAL;
 if(access==SSX3_SAVE_READ&&create!=SSX3_SAVE_OPEN_EXISTING)return EINVAL;
 int flags=(access==SSX3_SAVE_READ?O_RDONLY:access==SSX3_SAVE_WRITE?O_WRONLY:O_RDWR)|O_NONBLOCK;
 struct ssx3_native_save_file *file=malloc(sizeof *file);if(!file)return ENOMEM;
 int fd;
 if(create==SSX3_SAVE_CREATE_NEW||create==SSX3_SAVE_OPEN_OR_CREATE||create==SSX3_SAVE_REPLACE) {
  fd=openat(directory->fd,name,flags|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600);
  if(fd>=0)*effects|=SSX3_SAVE_EFFECT_CREATED;
  else if(errno==EEXIST&&create!=SSX3_SAVE_CREATE_NEW) {
   fd=openat(directory->fd,name,flags|O_CLOEXEC|O_NOFOLLOW|
             (create==SSX3_SAVE_REPLACE?O_TRUNC:0));
   if(fd>=0&&create==SSX3_SAVE_REPLACE)*effects|=SSX3_SAVE_EFFECT_TRUNCATED;
  }
 } else fd=openat(directory->fd,name,flags|O_CLOEXEC|O_NOFOLLOW);
 if(fd<0){int e=errno;free(file);return e;}
 struct stat st;if(fstat(fd,&st)){int e=errno;close(fd);free(file);return e;}
 if(!S_ISREG(st.st_mode)){close(fd);free(file);return EINVAL;}
 *file=(struct ssx3_native_save_file){.fd=fd,.directory=directory};
 directory->children++;*out=file;return 0;
}
static int validate_io(struct ssx3_native_save_file *file,uint64_t offset,const void *bytes,size_t size,size_t *done)
{
 if(done)*done=0;
 if(!file||!done||(!bytes&&size)||size>SSIZE_MAX||offset>INT64_MAX||size>(uint64_t)INT64_MAX-offset)return EINVAL;
 return 0;
}
int ssx3_native_save_file_read(struct ssx3_native_save_file *file,uint64_t offset,void *bytes,size_t size,size_t *done)
{
 int e=validate_io(file,offset,bytes,size,done);if(e)return e;
 ssize_t count=pread(file->fd,bytes,size,(off_t)offset);if(count<0)return errno;
 *done=(size_t)count;return 0;
}
int ssx3_native_save_file_write(struct ssx3_native_save_file *file,uint64_t offset,const void *bytes,size_t size,size_t *done)
{
 int e=validate_io(file,offset,bytes,size,done);if(e)return e;
 ssize_t count=pwrite(file->fd,bytes,size,(off_t)offset);if(count<0)return errno;
 *done=(size_t)count;return 0;
}
int ssx3_native_save_file_size(struct ssx3_native_save_file *file,uint64_t *size)
{
 if(!file||!size)return EINVAL;struct stat st;if(fstat(file->fd,&st))return errno;
 if(st.st_size<0)return EOVERFLOW;*size=(uint64_t)st.st_size;return 0;
}
int ssx3_native_save_file_close(struct ssx3_native_save_file **slot)
{
 if(!slot||!*slot)return EINVAL;struct ssx3_native_save_file *file=*slot;
 int result=close(file->fd),error=result?errno:0;
 --file->directory->children;free(file);*slot=NULL;return error;
}

int ssx3_native_save_directory_archive(struct ssx3_native_save_directory *d,const char *slot)
{
 if(!d||!valid_name(slot)||d->children)return EINVAL;
 if(mkdirat(d->fd,".recovery",0700)&&errno!=EEXIST)return errno;
 int fd=openat(d->fd,".recovery",O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
 if(fd<0)return errno;
 struct timespec now;int error=clock_gettime(CLOCK_REALTIME,&now)?errno:0;
 char name[256];int n=error?0:snprintf(name,sizeof name,"%s.%lld.%09ld",slot,(long long)now.tv_sec,now.tv_nsec);
 if(n<0||n>=(int)sizeof name)error=ENAMETOOLONG;
 if(!error&&renameat2(d->fd,slot,fd,name,RENAME_NOREPLACE))error=errno;
 if(!error&&(fsync(fd)||fsync(d->fd)))error=errno;
 if(close(fd)&&!error)error=errno;
 return error;
}
int ssx3_native_save_file_stage(struct ssx3_native_save_file **file,struct ssx3_native_save_directory *d,char name[64])
{
 if(!name)return EINVAL;
 static _Atomic unsigned serial;
 for(unsigned attempt=0;attempt<64;attempt++){
  snprintf(name,64,".pending.%ld.%u",(long)getpid(),atomic_fetch_add(&serial,1));
  unsigned effects=0;
  int e=ssx3_native_save_file_open(file,d,name,SSX3_SAVE_WRITE,SSX3_SAVE_CREATE_NEW,&effects);
  if(e!=EEXIST)return e;
 }
 return EEXIST;
}
int ssx3_native_save_file_flush(struct ssx3_native_save_file *file)
{
 if(!file)return EINVAL;
 while(fsync(file->fd))if(errno!=EINTR)return errno;
 return 0;
}
int ssx3_save_copy(struct ssx3_native_save_file *old,struct ssx3_native_save_file *copy,uint64_t length)
{
 if(length>INT64_MAX)return EOVERFLOW;
 if(!ioctl(copy->fd,FICLONE,old->fd))return 0;
 off64_t source=0,destination=0;
 while((uint64_t)source<length){
  uint64_t remaining=length-source;
  ssize_t n=copy_file_range(old->fd,&source,copy->fd,&destination,remaining>1048576?1048576:(size_t)remaining,0);
  if(n>0)continue;
  if(n==0)return EIO;
  if(errno==EINTR)continue;
  if(errno!=EXDEV&&errno!=EOPNOTSUPP&&errno!=ENOSYS&&errno!=EINVAL&&errno!=EPERM)return errno;
  return ssx3_save_copy_buffered(old,copy,source,length);
 }
 return 0;
}
int ssx3_save_rotate(struct ssx3_native_save_directory *d,const char *src,const char *dst)
{
 if(renameat(d->fd,src,d->fd,dst))return errno;
 return 0;
}
int ssx3_save_finish(struct ssx3_native_save_file **slot,const char *temp,const char *name,int publish,unsigned *published)
{
 struct ssx3_native_save_directory *d=(*slot)->directory;
 int e=ssx3_native_save_file_close(slot);
 if(!e&&publish){
  int result=publish==SSX3_SAVE_PUBLISH_NEW?renameat2(d->fd,temp,d->fd,name,RENAME_NOREPLACE):renameat(d->fd,temp,d->fd,name);
  if(result)e=errno;
 }
 if(e||!publish){if(unlinkat(d->fd,temp,0)&&!e)e=errno;}
 else {*published=1;if(fsync(d->fd))e=errno;}
 return e;
}
int ssx3_native_save_file_publish(struct ssx3_native_save_file **slot,const char *temp,const char *name,unsigned backups,int publish,unsigned *published)
{
 if(!slot||!*slot||!valid_name(temp)||!valid_name(name)||backups>32||!published)return EINVAL;
 return ssx3_save_publish(slot,(*slot)->directory,temp,name,backups,publish,published);
}
