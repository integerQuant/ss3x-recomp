#define _POSIX_C_SOURCE 200809L
#include "lifecycle_host.h"
#include "media/media.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <openssl/crypto.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include "platform/windows/path.h"
#include <initguid.h>
#include <cfgmgr32.h>
#include <devpkey.h>
#include <openssl/rand.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

int ssx3_test_open_root(const char *path,ssx3_host_directory *out)
{
#ifdef _WIN32
 wchar_t *wide=NULL;int e=ssx3_windows_path(path,&wide);if(e)return e;
 HANDLE file=CreateFileW(wide,FILE_LIST_DIRECTORY|FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
  NULL,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,NULL);
 if(file==INVALID_HANDLE_VALUE)e=ssx3_windows_error(GetLastError());
 free(wide);if(e)return e;
 BY_HANDLE_FILE_INFORMATION info;
 if(!GetFileInformationByHandle(file,&info))e=ssx3_windows_error(GetLastError());
 else if(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)e=ELOOP;
 else if(!(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))e=ENOTDIR;
 if(e)CloseHandle(file);else *out=file;
 return e;
#else
 int fd=open(path,O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
 if(fd<0)return errno;
 *out=fd;return 0;
#endif
}

static int close_directory(struct ssx3_native_save_directory **dir,int error)
{
 int e=*dir?ssx3_native_save_directory_close(dir):0;
 return error?error:e;
}

static int found(void *context,const char *name)
{
 (void)context;(void)name;return ENOTEMPTY;
}

int ssx3_test_empty_root(ssx3_host_directory root)
{
 struct ssx3_native_save_directory *dir=NULL;
 int e=ssx3_native_save_directory_open(&dir,root);
 if(!e)e=ssx3_native_save_directory_enumerate(dir,found,NULL);
 return close_directory(&dir,e);
}

#ifdef _WIN32
static int make_root(const char *path,int remove)
{
 wchar_t *wide=NULL;int e=ssx3_windows_path(path,&wide);
 if(!e&&!(remove?RemoveDirectoryW(wide):CreateDirectoryW(wide,NULL)))e=ssx3_windows_error(GetLastError());
 free(wide);return e;
}

int ssx3_test_portable(struct ssx3_host_install *host,const char *media)
{
 char *base=NULL,*root=NULL;
 int e=ssx3_host_base(&base);
 if(!e)e=ssx3_host_join(&root,base,"userdata");
 if(!e)e=make_root(root,0);
 if(!e)e=ssx3_host_install_open(host,media,1,0);
 free(base);free(root);return e;
}
#endif

int ssx3_test_temp_open(struct ssx3_test_temp *temp)
{
 temp->root=SSX3_HOST_CLOSED;
#ifdef _WIN32
 wchar_t wide[32768];DWORD n=GetTempPathW(32768,wide);
 if(!n)return ssx3_windows_error(GetLastError());
 if(n>=32768)return ENAMETOOLONG;
 unsigned char random[16];if(RAND_bytes(random,sizeof random)!=1)return EIO;
 char leaf[40]="ssx3-";
 for(unsigned i=0;i<16;i++)snprintf(leaf+5+i*2,3,"%02x",random[i]);
 char *base=NULL;int e=ssx3_windows_utf8(wide,&base);
 if(!e)e=ssx3_host_join(&temp->path,base,leaf);
 free(base);
 if(!e)e=make_root(temp->path,0);
#else
 temp->path=strdup("/tmp/ssx3-lifecycle-XXXXXX");
 int e=!temp->path?ENOMEM:mkdtemp(temp->path)?0:errno;
#endif
 if(e){free(temp->path);temp->path=NULL;return e;}
 return ssx3_test_open_root(temp->path,&temp->root);
}

static int remove_slot(void *context,const char *name)
{
 return ssx3_native_save_directory_remove_tree(context,name);
}

int ssx3_test_temp_close(struct ssx3_test_temp *temp)
{
 if(!temp->path)return 0;
 int e=0;
 if(ssx3_host_directory_valid(temp->root)){
  struct ssx3_native_save_directory *dir=NULL,*cleanup=NULL;
  e=ssx3_native_save_directory_open(&dir,temp->root);
  if(!e)e=ssx3_native_save_directory_open(&cleanup,temp->root);
  if(!e)e=ssx3_native_save_directory_enumerate(dir,remove_slot,cleanup);
  e=close_directory(&cleanup,e);
  e=close_directory(&dir,e);
  int c=ssx3_host_close_handle(temp->root);if(!e)e=c;
  temp->root=SSX3_HOST_CLOSED;
 }
#ifdef _WIN32
 if(!e)e=make_root(temp->path,1);
#else
 if(!e&&rmdir(temp->path))e=errno;
#endif
 free(temp->path);temp->path=NULL;return e;
}

static int slot_io(ssx3_host_directory root,const char *slot,const char *name,uint64_t offset,
 void *read_buffer,const void *write_buffer,size_t size,int exact,enum ssx3_native_save_create mode)
{
 struct ssx3_native_save_directory *dir=NULL,*child=NULL;
 struct ssx3_native_save_file *file=NULL;
 int created=0;unsigned effects=0;
 int e=ssx3_native_save_directory_open(&dir,root);
 if(!e&&slot)e=ssx3_native_save_directory_child(&child,dir,slot,0,&created);
 if(!e)e=ssx3_native_save_file_open(&file,slot?child:dir,name,write_buffer?SSX3_SAVE_WRITE:SSX3_SAVE_READ,mode,&effects);
 if(!e&&exact){
  uint64_t bytes=0;e=ssx3_native_save_file_size(file,&bytes);
  if(!e&&bytes!=size)e=EILSEQ;
 }
 size_t at=0;
 while(!e&&at<size){
  size_t done=0;
  if(write_buffer)e=ssx3_native_save_file_write(file,offset+at,(const unsigned char *)write_buffer+at,size-at,&done);
  else e=ssx3_native_save_file_read(file,offset+at,(unsigned char *)read_buffer+at,size-at,&done);
  if(e==EINTR){e=0;continue;}
  if(!e&&!done)e=EIO;
  at+=done;
 }
 if(file){int c=ssx3_native_save_file_close(&file);if(!e)e=c;}
 e=close_directory(&child,e);return close_directory(&dir,e);
}

int ssx3_test_save_read(ssx3_host_directory root,const char *slot,const char *file,uint64_t offset,void *data,size_t size,int exact)
{
 return slot_io(root,slot,file,offset,data,NULL,size,exact,SSX3_SAVE_OPEN_EXISTING);
}

int ssx3_test_save_write(ssx3_host_directory root,const char *slot,const char *file,uint64_t offset,const void *data,size_t size,enum ssx3_native_save_create mode)
{
 return slot_io(root,slot,file,offset,NULL,data,size,0,mode);
}

int ssx3_test_recovered(ssx3_host_directory root,const char *name)
{
 struct ssx3_native_save_directory *dir=NULL,*child=NULL;int created=0;
 int e=ssx3_native_save_directory_open(&dir,root);
 if(!e){
  e=ssx3_native_save_directory_child(&child,dir,name,0,&created);
  if(!e)e=EEXIST;
  else if(e==ENOENT)e=ssx3_native_save_directory_child(&child,dir,".recovery",0,&created);
 }
 e=close_directory(&child,e);return close_directory(&dir,e);
}

int ssx3_test_mkdir(ssx3_host_directory root,const char *slot,const char *name)
{
 struct ssx3_native_save_directory *dir=NULL,*parent=NULL,*child=NULL;int created=0;
 int e=ssx3_native_save_directory_open(&dir,root);
 if(!e&&slot)e=ssx3_native_save_directory_child(&parent,dir,slot,0,&created);
 if(!e)e=ssx3_native_save_directory_child(&child,slot?parent:dir,name,1,&created);
 if(!e&&!created)e=EEXIST;
 e=close_directory(&child,e);e=close_directory(&parent,e);return close_directory(&dir,e);
}

int ssx3_test_duplicate_entry(ssx3_host_directory root,const char *from,const char *source,const char *to,const char *target)
{
#ifdef _WIN32
 wchar_t *a=NULL,*b=NULL,*src=NULL,*dst=NULL;
 ssx3_host_directory dirs[2]={NULL,NULL};char *first=NULL,*second=NULL;
 int e=ssx3_windows_child_path(root,from,&a);
 if(!e)e=ssx3_windows_child_path(root,to,&b);
 if(!e)e=ssx3_windows_utf8(a,&first);
 if(!e)e=ssx3_windows_utf8(b,&second);
 if(!e)e=ssx3_test_open_root(first,&dirs[0]);
 if(!e)e=ssx3_test_open_root(second,&dirs[1]);
 if(!e)e=ssx3_windows_child_path(dirs[0],source,&src);
 if(!e)e=ssx3_windows_child_path(dirs[1],target,&dst);
 if(!e&&!CopyFileW(src,dst,TRUE))e=ssx3_windows_error(GetLastError());
 for(unsigned i=0;i<2;i++)if(dirs[i]){int c=ssx3_host_close_handle(dirs[i]);if(!e)e=c;}
 free(first);free(second);free(a);free(b);free(src);free(dst);return e;
#else
 char *a=NULL,*b=NULL;int e=ssx3_host_join(&a,from,source);
 if(!e)e=ssx3_host_join(&b,to,target);
 if(!e&&linkat(root,a,root,b,0))e=errno;
 free(a);free(b);return e;
#endif
}

#ifdef _WIN32
static char **paths;

void ssx3_test_paths_close(void)
{
 if(paths)for(size_t i=0;paths[i];i++)free(paths[i]);
 free(paths);paths=NULL;
}

int ssx3_test_paths_open(void)
{
 wchar_t *block=GetEnvironmentStringsW();if(!block)return ssx3_windows_error(GetLastError());
 size_t count=0;
 for(wchar_t *p=block;*p;p+=wcslen(p)+1)if(!_wcsnicmp(p,L"SSX3_NATIVE_TEST_",17))count++;
 paths=calloc(count+1,sizeof *paths);
 int e=paths?0:ENOMEM;size_t index=0;
 for(wchar_t *p=block;!e&&*p;p+=wcslen(p)+1)
  if(!_wcsnicmp(p,L"SSX3_NATIVE_TEST_",17))e=ssx3_windows_utf8(p,&paths[index++]);
 FreeEnvironmentStringsW(block);
 if(e)ssx3_test_paths_close();
 return e;
}
#endif

const char *ssx3_test_path(const char *name)
{
#ifdef _WIN32
 size_t size=strlen(name);
 for(size_t i=0;paths&&paths[i];i++)
  if(!_strnicmp(paths[i],name,size)&&paths[i][size]=='=')return paths[i]+size+1;
 return NULL;
#else
 return getenv(name);
#endif
}

int ssx3_test_input_file(const char *path,size_t minimum,size_t maximum,void **out,size_t *size)
{
 ssx3_media_handle file=SSX3_MEDIA_INVALID;
 struct ssx3_media_identity before,after;
 int e=ssx3_media_open(path,&file);if(e)return e;
 e=ssx3_media_identity(file,&before);
 if(!e&&(before.bytes<minimum||before.bytes>maximum))e=minimum==maximum?EINVAL:ERANGE;
 void *data=NULL;size_t done=0;
 if(!e&&!(data=malloc(before.bytes?before.bytes:1)))e=ENOMEM;
 if(!e&&before.bytes)e=ssx3_media_read(file,0,data,before.bytes,&done);
 if(!e)e=ssx3_media_identity(file,&after);
 if(!e&&(!ssx3_media_matches(&before,&after)||done!=before.bytes))e=ESTALE;
 int c=ssx3_media_close(file);if(!e)e=c;
 if(e){if(data)OPENSSL_cleanse(data,before.bytes);free(data);}
 else {*out=data;*size=done;}
 return e;
}

FILE *ssx3_test_capture(const char *path,int exclusive)
{
#ifdef _WIN32
 wchar_t *wide=NULL;int e=ssx3_windows_path(path,&wide);
 if(e){errno=e;return NULL;}
 FILE *file=_wfopen(wide,exclusive?L"wbx":L"wb");free(wide);return file;
#else
 return fopen(path,exclusive?"wbx":"wb");
#endif
}

int ssx3_test_cpu_time(struct timespec *time)
{
#ifdef _WIN32
 FILETIME start,end,kernel,user;
 if(!GetThreadTimes(GetCurrentThread(),&start,&end,&kernel,&user))return ssx3_windows_error(GetLastError());
 uint64_t ticks=(((uint64_t)kernel.dwHighDateTime<<32)|kernel.dwLowDateTime)+
                (((uint64_t)user.dwHighDateTime<<32)|user.dwLowDateTime);
 time->tv_sec=ticks/10000000;time->tv_nsec=(long)(ticks%10000000)*100;
 return 0;
#else
 return clock_gettime(CLOCK_THREAD_CPUTIME_ID,time)?errno:0;
#endif
}

#ifdef _WIN32
int ssx3_test_controller(const char *path,unsigned *bus,char *resolved,size_t capacity)
{
 if(!path||!*path)return ENODEV;
 wchar_t wide[32768],id[MAX_DEVICE_ID_LEN]={0};
 if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path,-1,wide,32768))return EILSEQ;
 ULONG bytes=sizeof id;DEVPROPTYPE type=0;
 if(CM_Get_Device_Interface_PropertyW(wide,&DEVPKEY_Device_InstanceId,&type,(PBYTE)id,&bytes,0)!=CR_SUCCESS||
    type!=DEVPROP_TYPE_STRING||!bytes||bytes>sizeof id||id[MAX_DEVICE_ID_LEN-1])return ENODEV;
 DEVINST node;
 if(CM_Locate_DevNodeW(&node,id,CM_LOCATE_DEVNODE_NORMAL)!=CR_SUCCESS)return ENODEV;
 char *text=NULL;int e=ssx3_windows_utf8(id,&text);if(e)return e;
 if(strlen(text)>=capacity)e=ENAMETOOLONG;else strcpy(resolved,text);
 free(text);if(e||!bus)return e;
 unsigned transport=0;
 for(unsigned depth=0;depth<64;depth++){
  if(CM_Get_Device_IDW(node,id,MAX_DEVICE_ID_LEN,0)!=CR_SUCCESS)return ENODEV;
  if(!_wcsnicmp(id,L"ROOT\\",5)||!_wcsnicmp(id,L"SWD\\",4))return ENOTSUP;
  if(!_wcsnicmp(id,L"BTHENUM\\",8)||!_wcsnicmp(id,L"BTHLEDEVICE\\",12))transport=5;
  if(!transport&&!_wcsnicmp(id,L"USB\\VID_",8))transport=3;
  if(!_wcsnicmp(id,L"PCI\\",4)&&transport){*bus=transport;return 0;}
  DEVINST parent;if(CM_Get_Parent(&parent,node,0)!=CR_SUCCESS)return ENOTSUP;
  node=parent;
 }
 return ELOOP;
}
#endif
