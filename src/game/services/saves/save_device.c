#include "platform/common/install.h"
#include <stdio.h>
#include "services/saves/save_device.h"
#include "services/saves/save_storage.h"
#include "services/saves/save_container.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <pthread.h>
#include <string.h>
#include <openssl/hmac.h>
#include <openssl/crypto.h>
struct ssx3_native_save_device {
 struct ssx3_native_save_directory *directory,*alternate;
 unsigned local,replays,backups,convert;
 unsigned char conversion_token[20];
 uint64_t original_time,unit_bytes;
 pthread_mutex_t mutex;
 pthread_cond_t progress_cond;
 unsigned cond_live;
 size_t published,delivered,read_request;
 unsigned read_admission,read_terminal;
 unsigned write_stage_ready,write_finish_requested;
 int progress_error,range_terminal,cancel_requested,suppress_callbacks,committed;
 ssx3_native_save_read_progress progress;
 void *progress_context;
 pthread_t worker;
 unsigned active,done,notified,notifying,key_set,image,enumerating;
 unsigned char key[16];
 int close_error,close_operation_error,retire_error;unsigned retire_running,close_running,close_started;
 enum ssx3_native_save_direction direction;
 char name[256];
 uint16_t *profile_name;
 unsigned char *snapshot;
 void *header,*payload;
 size_t length;
 struct ssx3_native_save_result result;
 ssx3_native_save_completion callback;
 void *context;
};
int ssx3_native_save_device_open(struct ssx3_native_save_device **out,ssx3_host_directory save_dir_fd)
{
 if(!out||*out)return EINVAL;
 if(save_dir_fd!=SSX3_HOST_CLOSED&&!ssx3_host_directory_valid(save_dir_fd))return EINVAL;
 struct ssx3_native_save_device *device=calloc(1,sizeof *device);
 if(!device)return ENOMEM;
 int error=pthread_mutex_init(&device->mutex,NULL);
 if(error){free(device);return error;}
 error=pthread_cond_init(&device->progress_cond,NULL);
 if(error){pthread_mutex_destroy(&device->mutex);free(device);return error;}
 device->cond_live=1;
 if(save_dir_fd!=SSX3_HOST_CLOSED){int error=ssx3_native_save_directory_open(&device->directory,save_dir_fd);
  if(error){pthread_cond_destroy(&device->progress_cond);pthread_mutex_destroy(&device->mutex);free(device);return error;}}
 const struct ssx3_host_install *host=ssx3_host_install_current();
 if(host&&save_dir_fd==host->saves){
  ssx3_host_directory fd=SSX3_HOST_CLOSED;
  error=ssx3_host_open_child(host->root,"replays",&fd);
  if(!error)error=ssx3_native_save_directory_open(&device->alternate,fd);
  int closed=ssx3_host_close_handle(fd);if(!error)error=closed;
  if(error){ssx3_native_save_device_close(&device);return error;}
  device->local=1;device->backups=host->backups;
 }
 *out=device;return 0;
}
int ssx3_native_save_device_close_continue(struct ssx3_native_save_device **slot,struct ssx3_native_save_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_save_retirement){0};if(!slot||!*slot)return EINVAL;
 struct ssx3_native_save_device *device=*slot;
 if(device->enumerating||device->close_running)return EBUSY;device->close_running=device->close_started=1;int error=0;
 if(device->active){struct ssx3_native_save_result result={0};struct ssx3_native_save_retirement child={0};
  error=ssx3_native_save_device_retire_continue(device,&result,&child);
  if(child.operation_error&&!device->close_operation_error)device->close_operation_error=child.operation_error;
  if(child.cleanup_error&&!device->close_error)device->close_error=child.cleanup_error;if(!child.completed)goto pending;}
 if(device->directory){error=ssx3_native_save_directory_close(&device->directory);
  if(!device->directory&&error&&!device->close_error)device->close_error=error;if(device->directory&&error)goto pending;}
 if(device->alternate){error=ssx3_native_save_directory_close(&device->alternate);
  if(!device->alternate&&error&&!device->close_error)device->close_error=error;if(device->alternate&&error)goto pending;}
 if(device->cond_live){error=pthread_cond_destroy(&device->progress_cond);if(error){if(!device->close_error)device->close_error=error;goto pending;}device->cond_live=0;}
 error=pthread_mutex_destroy(&device->mutex);if(error){if(!device->close_error)device->close_error=error;goto pending;}
 out->completed=1;out->operation_error=device->close_operation_error;out->cleanup_error=device->close_error;
 OPENSSL_cleanse(device->key,sizeof device->key);free(device);*slot=NULL;return out->cleanup_error;
pending:
 device->close_running=0;out->operation_error=device->close_operation_error;out->cleanup_error=device->close_error;return error?error:EBUSY;
}
int ssx3_native_save_device_close(struct ssx3_native_save_device **slot)
{
 struct ssx3_native_save_retirement out={0};int error=ssx3_native_save_device_close_continue(slot,&out);
 return out.completed&&out.operation_error?out.operation_error:error;
}
int ssx3_native_save_device_busy(const struct ssx3_native_save_device *device)
{return device&&(device->active||device->close_started);}
int ssx3_native_save_device_mounted(const struct ssx3_native_save_device *device,unsigned slot)
{return device&&slot==0&&device->directory!=NULL;}
int ssx3_native_save_device_require_signature(const struct ssx3_native_save_device *device)
{if(!device)return EINVAL;if(!device->directory)return ENODEV;return device->key_set?0:ENOKEY;}
int ssx3_native_save_device_local(const struct ssx3_native_save_device *d){return d&&d->local;}
int ssx3_native_save_device_set_replays(struct ssx3_native_save_device *d,int replays)
{
 if(!d||!d->local||d->replays==!!replays)return 0;
 if(d->active||d->enumerating||d->close_started)return EBUSY;
 struct ssx3_native_save_directory *current=d->directory;d->directory=d->alternate;
 d->alternate=current;d->unit_bytes=0;d->replays=!!replays;return 0;
}
int ssx3_native_save_device_require_integrity(const struct ssx3_native_save_device *d)
{return d&&d->local&&d->directory?0:ssx3_native_save_device_require_signature(d);}
static int integrity(const struct ssx3_native_save_device *d,const void *data,size_t n,unsigned char out[20])
{
 unsigned size=0;
 if(!d->local)return HMAC(EVP_sha1(),d->key,16,data,n,out,&size)&&size==20?0:EIO;
 return ssx3_native_save_local_signature(data,n,out);
}
int ssx3_native_save_local_signature(const void *data,size_t n,unsigned char out[20])
{
 unsigned size=0;
 unsigned char digest[EVP_MAX_MD_SIZE];
 if(!EVP_Digest(data,n,digest,&size,EVP_sha256(),NULL)||size!=32)return EIO;
 memcpy(out,"SSN1",4);memcpy(out+4,digest,16);return 0;
}
int ssx3_native_save_device_set_signature_key(struct ssx3_native_save_device *device,
 const unsigned char key[16])
{
 if(!device||!key||device->local)return EINVAL;
 if(device->active||device->enumerating||device->close_started)return EBUSY;
 memcpy(device->key,key,16);device->key_set=1;return 0;
}
int ssx3_native_save_device_set_read_progress(struct ssx3_native_save_device *device,
 ssx3_native_save_read_progress callback,void *context)
{
 if(!device)return EINVAL;
 if(device->active||device->enumerating||device->close_started)return EBUSY;
 device->progress=callback;device->progress_context=context;return 0;
}
static int inspect_file(struct ssx3_native_save_directory *directory,const char *name,
 unsigned *present,unsigned *regular,uint64_t *size)
{
 uint64_t actual_size=0;
 int error=ssx3_native_save_directory_inspect_file(directory,name,regular,&actual_size);
 if(error==ENOENT)return 0;
 if(error)return error;
 *present=1;if(size)*size=actual_size;return 0;
}
static int inspect_child(struct ssx3_native_save_directory *directory,unsigned local,struct ssx3_native_save_entry_files *files)
{
 *files=(struct ssx3_native_save_entry_files){0};
 int error=ssx3_native_save_directory_last_write(directory,&files->last_write_time);
 if(local&&!error){
  error=inspect_file(directory,SSX3_SAVE_CONTAINER_NAME,&files->data_present,&files->data_regular,&files->data_size);
  if(error||files->data_present){files->modern=files->data_present;return error;}
 }
 if(!error)error=inspect_file(directory,"SaveMeta.xbx",&files->metadata_present,&files->metadata_regular,NULL);
 if(!error&&!local)error=inspect_file(directory,"SaveImage.xbx",&files->image_present,&files->image_regular,&files->image_size);
 if(!error)error=inspect_file(directory,"Data.ssx",&files->data_present,&files->data_regular,&files->data_size);
 return error;
}
static int identity(struct ssx3_native_save_directory *,unsigned,uint16_t [128],unsigned *,uint64_t *);
int ssx3_native_save_device_inspect(struct ssx3_native_save_device *device,const char *name,
 struct ssx3_native_save_entry_files *files)
{
 if(!device||!name||!files)return EINVAL;
 if(!device->directory)return ENODEV;
 if(device->active||device->enumerating||device->close_started)return EBUSY;
 struct ssx3_native_save_directory *directory=NULL;int created=0;
 int error=ssx3_native_save_directory_child(&directory,device->directory,name,0,&created);
 if(error)return error;
 error=inspect_child(directory,device->local,files);
 if(!error&&files->modern&&files->data_regular){
  uint16_t slot[128];unsigned modern=0;uint64_t original_time=0;
  error=identity(directory,1,slot,&modern,&original_time);
  if(!error&&original_time)files->last_write_time=original_time;
 }
 int close_error=ssx3_native_save_directory_close(&directory);
 return error?error:close_error;
}
int ssx3_native_save_device_folder_url(struct ssx3_native_save_device *device,char *url,size_t capacity)
{
 if(!device||!url)return EINVAL;
 if(!device->directory)return ENODEV;
 if(device->active||device->enumerating||device->close_started)return EBUSY;
 return ssx3_native_save_directory_url(device->directory,url,capacity);
}
int ssx3_native_save_device_capacity(struct ssx3_native_save_device *device,
 uint64_t *unit_bytes,uint64_t *available_units)
{
 if(!device||!unit_bytes||!available_units)return EINVAL;
 if(!device->directory)return ENODEV;
 if(device->active||device->enumerating||device->close_started)return EBUSY;
 int e=ssx3_native_save_directory_capacity(device->directory,unit_bytes,available_units);
 if(!e)device->unit_bytes=*unit_bytes;
 return e;
}
/* 17FEB2 searches a 0x8C-code-unit window. When a name or its CRLF
 * spans a window, the source discards the unfinished line. */
static size_t metadata_find(const uint16_t *window,size_t length,const uint16_t *needle,size_t n)
{
 for(size_t i=0;i<length&&window[i];i++){
  size_t j=0;while(j<n&&i+j<length&&window[i+j]&&window[i+j]==needle[j])j++;
  if(j==n)return i;
 }
 return SIZE_MAX;
}
static int metadata_parse_name(const unsigned char *data,size_t size,uint16_t **decoded)
{
 static const uint16_t field[]={'N','a','m','e'};
 static const uint16_t crlf[]={'\r','\n'};
 uint16_t window[140];size_t retained=0,input=0;int discard=0,reuse=0;
 *decoded=NULL;
 for(;;){
  if(!reuse){size_t room=140-retained,remaining=(size-input)/2;
   size_t count=room<remaining?room:remaining;
   if(!count)return EILSEQ;
   for(size_t i=0;i<count;i++)window[retained+i]=(uint16_t)(data[input+2*i]|(uint16_t)data[input+2*i+1]<<8);
   input+=2*count;retained+=count;
  }
  reuse=0;
  if(discard){size_t end=metadata_find(window,retained,crlf,2);
   if(end==SIZE_MAX){retained=0;continue;}
   size_t used=end+2;retained-=used;
   if(retained)memmove(window,window+used,retained*sizeof *window);
   discard=0;continue;
  }
  size_t at=metadata_find(window,retained,field,4);
  if(at==SIZE_MAX||at+4>=retained||window[at+4]!='='){
   discard=1;reuse=1;continue;
  }
  size_t start=at+5;
  size_t end=metadata_find(window+start,retained-start,crlf,2);
  if(end==SIZE_MAX){discard=1;retained=0;continue;}
  if(end>127)end=127;
  uint16_t *name=malloc((end+1)*sizeof *name);if(!name)return ENOMEM;
  memcpy(name,window+start,end*sizeof *name);name[end]=0;*decoded=name;return 0;
 }
}
static int read_metadata(struct ssx3_native_save_directory *directory,uint16_t **decoded)
{
 struct ssx3_native_save_file *file=NULL;unsigned effects=0;uint64_t length=0;
 *decoded=NULL;
 int error=ssx3_native_save_file_open(&file,directory,"SaveMeta.xbx",SSX3_SAVE_READ,
  SSX3_SAVE_OPEN_EXISTING,&effects);
 if(error)return error;
 error=ssx3_native_save_file_size(file,&length);
 if(!error&&(length>SIZE_MAX||length<2||length%2))error=EILSEQ;
 unsigned char *data=NULL;
 if(!error){data=malloc((size_t)length);if(!data)error=ENOMEM;}
 size_t offset=0;
 while(!error&&offset<(size_t)length){size_t got=0;
  error=ssx3_native_save_file_read(file,offset,data+offset,(size_t)length-offset,&got);
  offset+=got;if(!error&&!got)error=EIO;
 }
 int close_error=ssx3_native_save_file_close(&file);if(!error)error=close_error;
 if(!error)error=metadata_parse_name(data,(size_t)length,decoded);
 free(data);return error;
}
static int identity(struct ssx3_native_save_directory *directory,unsigned local,
 uint16_t name[128],unsigned *modern,uint64_t *original_time)
{
 *modern=0;
 if(local){
  struct ssx3_native_save_file *file=NULL;
  unsigned effects=0;
  int error=ssx3_native_save_file_open(&file,directory,SSX3_SAVE_CONTAINER_NAME,SSX3_SAVE_READ,SSX3_SAVE_OPEN_EXISTING,&effects);
  if(!error){
   error=ssx3_save_trailer_name(file,name,original_time);
   int close_error=ssx3_native_save_file_close(&file);
   *modern=1;
   return error?error:close_error;
  }
  if(error!=ENOENT)return error;
 }
 uint16_t *legacy=NULL;
 int error=read_metadata(directory,&legacy);
 if(!error){
  unsigned i=0;
  do {name[i]=legacy[i];}while(legacy[i++]);
  free(legacy);
 }
 return error;
}
static int same_name(const uint16_t *a,const uint16_t *b)
{
 while(*a&&*a==*b){++a;++b;}
 return *a==*b;
}
static int find_profile(struct ssx3_native_save_device *,const uint16_t *,char [256],
 struct ssx3_native_save_directory **,unsigned *,int);
static void slot_name(struct ssx3_native_save_device *d,const uint16_t *name,char out[128])
{
 const uint16_t *original=name;size_t used=0;
 if(d->local){
  while(*name&&used<72){
   uint16_t c=*name++;
   if((c>='0'&&c<='9')||(c>='a'&&c<='z')||(c>='A'&&c<='Z'))out[used++]=(char)c;
   else if(used&&out[used-1]!='-')out[used++]='-';
  }
  if(used&&out[used-1]!='-')out[used++]='-';
 }
 ssx3_native_save_directory_name(original,out+used);
}
int ssx3_native_save_device_delete_profile(struct ssx3_native_save_device *device,const uint16_t *name)
{
 if(!device||!name)return EINVAL;
 if(!device->directory)return ENODEV;
 if(device->active||device->enumerating||device->close_started)return EBUSY;
 char directory_name[128],actual[256];slot_name(device,name,directory_name);
 struct ssx3_native_save_directory *directory=NULL;
 unsigned modern=0;
 int error=find_profile(device,name,actual,&directory,&modern,0);
 if(error)return error;
 error=ssx3_native_save_directory_close(&directory);
 if(error)return error;
 if(strcmp(directory_name,actual))return EILSEQ;
 if(device->local)return ssx3_native_save_directory_archive(device->directory,directory_name);
 return ssx3_native_save_directory_remove_tree(device->directory,directory_name);
}
int ssx3_native_save_device_create_profile(struct ssx3_native_save_device *device,
 const uint16_t *name,int *created)
{
 if(created)*created=0;
 if(!device||!name||!created)return EINVAL;
 if(!device->directory)return ENODEV;
 if(device->active||device->enumerating||device->close_started)return EBUSY;
 size_t bytes=ssx3_native_save_metadata(name,0,NULL,0);
 if(!bytes||bytes>302||(device->local&&(!*name||bytes>270)))return EOVERFLOW;
 unsigned char metadata[302];
 if(!device->local)(void)ssx3_native_save_metadata(name,0,metadata,sizeof metadata);
 char directory_name[128];slot_name(device,name,directory_name);
 struct ssx3_native_save_directory *directory=NULL;
 struct ssx3_native_save_file *file=NULL;unsigned effects=0;
 int error=ssx3_native_save_directory_child(&directory,device->directory,directory_name,1,created);
 if(error){if(*created)(void)ssx3_native_save_directory_remove(device->directory,directory_name,1);return error;}
 if(device->local||!*created){
  if(!*created){
   uint16_t existing[128];unsigned modern=0;
   error=identity(directory,device->local,existing,&modern,NULL);
   if(!error)error=!same_name(existing,name)?EILSEQ:device->local?0:EEXIST;
   else if(device->local&&error==ENOENT){
    struct ssx3_native_save_entry_files files;
    error=inspect_child(directory,1,&files);
    if(!error&&(files.data_present||files.metadata_present))error=EILSEQ;
   }
  }
  int closed=ssx3_native_save_directory_close(&directory);
  return error?error:closed;
 }
 error=ssx3_native_save_file_open(&file,directory,"SaveMeta.xbx",SSX3_SAVE_WRITE,
  SSX3_SAVE_CREATE_NEW,&effects);
 size_t offset=0;
 while(!error&&offset<bytes){size_t done=0;
  error=ssx3_native_save_file_write(file,offset,metadata+offset,bytes-offset,&done);
  offset+=done;if(!error&&!done)error=EIO;
 }
 if(file&&!error)error=ssx3_native_save_file_flush(file);
 if(file){int e=ssx3_native_save_file_close(&file);if(!error)error=e;}
 if(error&&(effects&SSX3_SAVE_EFFECT_CREATED))
  (void)ssx3_native_save_directory_remove(directory,"SaveMeta.xbx",0);
 int e=ssx3_native_save_directory_close(&directory);if(!error)error=e;
 if(error)(void)ssx3_native_save_directory_remove(device->directory,directory_name,1);
 return error;
}
struct profile_scan {
 struct ssx3_native_save_device *device;
 ssx3_native_save_profile_fn callback;
 ssx3_native_save_inspected_profile_fn inspect;
 void *context;
 const uint16_t *wanted;
 const char *empty_slot;
 char *actual;
 struct ssx3_native_save_directory *found;
 unsigned modern;
};
static int scan_profile(void *opaque,const char *entry)
{
 struct profile_scan *scan=opaque;
 struct ssx3_native_save_directory *child=NULL;int created=0;
 int error=ssx3_native_save_directory_child(&child,scan->device->directory,entry,0,&created);
 if(error==ENOTDIR||error==ELOOP||error==ENOENT)return 0;
 if(error)return error;
 uint16_t name[128];unsigned modern=0;
 uint64_t original_time=0;
 error=identity(child,scan->device->local,name,&modern,&original_time);
 int empty=0;
 if(error==ENOENT&&scan->empty_slot&&!strcmp(scan->empty_slot,entry)){
  struct ssx3_native_save_entry_files files;
  error=inspect_child(child,1,&files);
  if(!error&&(files.data_present||files.metadata_present))error=EILSEQ;
  empty=!error;
 }
 int skip=error==EILSEQ||error==ENOENT;
 if(skip)error=0;
 if(!error&&!skip){
  if(scan->wanted){
   if(empty||same_name(scan->wanted,name)){
    if(scan->found)error=EEXIST;
    else if(strlen(entry)>=256)error=ENAMETOOLONG;
    else{
     strcpy(scan->actual,entry);
     scan->found=child;scan->modern=modern;
     return 0;
    }
   }
  }else if(scan->inspect){
   struct ssx3_native_save_entry_files files;
   error=inspect_child(child,scan->device->local,&files);
   if(!error&&original_time)files.last_write_time=original_time;
   if(!error)error=scan->inspect(scan->context,name,entry,&files);
  }else error=scan->callback(scan->context,name,entry);
 }
 int closed=ssx3_native_save_directory_close(&child);
 return error?error:closed;
}
static int enumerate_slots(struct profile_scan *scan)
{
 struct ssx3_native_save_device *device=scan->device;
 if(!device||(!scan->callback&&!scan->inspect))return EINVAL;
 if(!device->directory)return ENODEV;
 if(device->active||device->enumerating||device->close_started)return EBUSY;
 device->enumerating=1;
 int error=ssx3_native_save_directory_enumerate(device->directory,scan_profile,scan);
 device->enumerating=0;return error;
}
int ssx3_native_save_device_enumerate(struct ssx3_native_save_device *device,
 ssx3_native_save_profile_fn callback,void *context)
{
 struct profile_scan scan={.device=device,.callback=callback,.context=context};
 return enumerate_slots(&scan);
}
int ssx3_native_save_device_enumerate_inspected(struct ssx3_native_save_device *device,
 ssx3_native_save_inspected_profile_fn callback,void *context)
{
 struct profile_scan scan={.device=device,.inspect=callback,.context=context};
 return enumerate_slots(&scan);
}
static int find_profile(struct ssx3_native_save_device *device,const uint16_t *name,char actual[256],
 struct ssx3_native_save_directory **child,unsigned *modern,int writing)
{
 struct profile_scan scan={.device=device,.wanted=name,.actual=actual};
 char slot[128];
 if(device->local&&writing){slot_name(device,name,slot);scan.empty_slot=slot;}
 int error=ssx3_native_save_directory_enumerate(device->directory,scan_profile,&scan);
 if(error){if(scan.found)(void)ssx3_native_save_directory_close(&scan.found);return error;}
 if(!scan.found)return ENOENT;
 *child=scan.found;*modern=scan.modern;return 0;
}
static uint16_t *copy_profile_name(const uint16_t *name)
{
 size_t length=0;while(name[length]){if(length==SIZE_MAX/sizeof(uint16_t)-1)return NULL;length++;}
 uint16_t *copy=malloc((length+1)*sizeof *copy);if(copy)memcpy(copy,name,(length+1)*sizeof *copy);
 return copy;
}
static int cancellation_requested(struct ssx3_native_save_device *device)
{
 pthread_mutex_lock(&device->mutex);int requested=device->cancel_requested;
 pthread_mutex_unlock(&device->mutex);return requested;
}
static int data_transfer(struct ssx3_native_save_device *device,
 struct ssx3_native_save_file *file,uint64_t offset,void *buffer,size_t bytes,size_t *done)
{
 int error=device->direction==SSX3_SAVE_LOAD_DATA
  ?ssx3_native_save_file_read(file,offset,buffer,bytes,done)
  :ssx3_native_save_file_write(file,offset,buffer,bytes,done);
 return error;
}
static int read_original(struct ssx3_native_save_device *device,struct ssx3_native_save_directory *directory)
{
 struct ssx3_native_save_file *file=NULL;
 unsigned effects=0;
 int error=ssx3_native_save_file_open(&file,directory,"Data.ssx",SSX3_SAVE_READ,SSX3_SAVE_OPEN_EXISTING,&effects);
 if(error)return error;
 uint64_t bytes=0;
 error=ssx3_native_save_file_size(file,&bytes);
 if(!error&&bytes!=device->length+20)error=ESTALE;
 unsigned char stored[20],digest[20];size_t got=0;
 if(!error)error=ssx3_native_save_file_read(file,device->length,stored,sizeof stored,&got);
 if(!error&&(got!=sizeof stored||CRYPTO_memcmp(stored,device->conversion_token,sizeof stored)))error=ESTALE;
 if(!error)error=ssx3_native_save_file_read(file,0,device->snapshot,device->length,&got);
 if(!error&&got!=device->length)error=EIO;
 int closed=ssx3_native_save_file_close(&file);
 if(!error)error=closed;
 if(!error)error=ssx3_native_save_local_signature(device->snapshot,device->length,digest);
 if(!error&&CRYPTO_memcmp(stored,digest,sizeof digest))error=EILSEQ;
 return error;
}
static int transfer_trailer(struct ssx3_native_save_device *device,struct ssx3_native_save_file *file,
 const void *payload,struct ssx3_native_save_result *result)
{
 struct ssx3_save_trailer expected,actual;
 int writing=device->direction==SSX3_SAVE_STORE_DATA;
 if(!writing){
  int e=data_transfer(device,file,device->length,&actual,sizeof actual,&result->header_bytes);
  if(e)return e;
  if(result->header_bytes!=sizeof actual){result->short_io=1;return 0;}
 }
 uint64_t time=writing?device->original_time:ssx3_save_trailer_time(&actual);
 int error=ssx3_save_trailer_build(&expected,device->profile_name,payload,device->length,time);
 if(error)return error;
 if(writing){
  error=data_transfer(device,file,device->length,&expected,sizeof expected,&result->header_bytes);
  if(error)return error;
  if(result->header_bytes!=sizeof expected){result->short_io=1;return 0;}
 }
 result->signature_checked=1;
 result->signature_valid=writing||!CRYPTO_memcmp(&actual,&expected,sizeof expected);
 ssx3_save_trailer_token(writing?&expected:&actual,device->header);
 return 0;
}
static void *data_worker(void *opaque)
{
 struct ssx3_native_save_device *device=opaque;
 struct ssx3_native_save_directory *directory=NULL;
 struct ssx3_native_save_file *file=NULL;
 struct ssx3_native_save_result result={0};
 unsigned effects=0,modern=0;
 int error=ssx3_native_numeric_thread_init()?0:EIO;
 if(!error&&cancellation_requested(device))result.consumer_cancelled=1;
 int staged=device->local&&device->direction==SSX3_SAVE_STORE_DATA;
 if(!error&&!result.consumer_cancelled)
  error=find_profile(device,device->profile_name,device->name,&directory,&modern,staged&&!device->convert);
 if(!error&&!result.consumer_cancelled&&cancellation_requested(device))result.consumer_cancelled=1;
 if(!error&&!result.consumer_cancelled&&device->convert)
  error=modern?EEXIST:read_original(device,directory);
 device->original_time=0;
 if(!error&&!result.consumer_cancelled&&device->convert)
  error=ssx3_native_save_directory_last_write(directory,&device->original_time);
 if(staged)modern=1;
 char temp[64];const char *target=device->image?"SaveImage.xbx":modern?SSX3_SAVE_CONTAINER_NAME:"Data.ssx";
 if(!error&&!result.consumer_cancelled&&staged)error=ssx3_native_save_file_stage(&file,directory,temp);
 else if(!error&&!result.consumer_cancelled)error=ssx3_native_save_file_open(&file,directory,target,
  device->direction==SSX3_SAVE_LOAD_DATA?SSX3_SAVE_READ:SSX3_SAVE_WRITE,
  device->direction==SSX3_SAVE_LOAD_DATA?SSX3_SAVE_OPEN_EXISTING:SSX3_SAVE_REPLACE,&effects);
 if(!error&&!result.consumer_cancelled&&cancellation_requested(device))result.consumer_cancelled=1;
 if(!error&&!result.consumer_cancelled&&device->local&&device->direction==SSX3_SAVE_LOAD_DATA){
  uint64_t size=0;
  error=ssx3_native_save_file_size(file,&size);
  if(!error&&size!=device->length+(modern?SSX3_SAVE_TRAILER_BYTES:20u))error=EILSEQ;
 }
 if(!error&&!result.consumer_cancelled&&device->image){size_t done=0;
  error=data_transfer(device,file,0,device->snapshot,device->length,&done);
  result.payload_bytes=done;if(!error&&done!=device->length)result.short_io=1;
 }
 while(!error&&!result.consumer_cancelled&&!device->image&&!result.short_io&&result.payload_bytes<device->length){
  size_t count;
  if(device->direction==SSX3_SAVE_LOAD_DATA){
   pthread_mutex_lock(&device->mutex);
   while(!device->read_admission&&!device->cancel_requested){
    int e=pthread_cond_wait(&device->progress_cond,&device->mutex);if(e){error=e;break;}
   }
   if(device->cancel_requested&&!error)result.consumer_cancelled=1;
   count=device->read_request;
   pthread_mutex_unlock(&device->mutex);
   if(error||result.consumer_cancelled)break;
  }else{
   if(cancellation_requested(device)){result.consumer_cancelled=1;break;}
   count=device->length-result.payload_bytes;
   if(count<0x10000)break;
   count=0x10000;
  }
  size_t done=0;
  unsigned char *bytes=device->direction==SSX3_SAVE_LOAD_DATA?device->payload:device->snapshot;
  error=data_transfer(device,file,result.payload_bytes,bytes+result.payload_bytes,count,&done);
  result.payload_bytes+=done;
  if(!error&&done!=count)result.short_io=1;
  if(device->direction==SSX3_SAVE_LOAD_DATA){
   pthread_mutex_lock(&device->mutex);
   device->published=result.payload_bytes;
   device->read_admission=done?2:0;
   device->read_terminal=error||result.short_io;
   pthread_cond_broadcast(&device->progress_cond);
   while(device->read_admission==2&&!device->progress_error&&!device->cancel_requested){
    int e=pthread_cond_wait(&device->progress_cond,&device->mutex);if(e){error=e;break;}
   }
   result.progress_error=device->progress_error;
   if(device->cancel_requested&&!error&&!result.short_io&&!result.progress_error)result.consumer_cancelled=1;
   pthread_mutex_unlock(&device->mutex);
   if(result.progress_error||result.consumer_cancelled)break;
  }
 }
 if(!error&&!result.short_io&&!result.progress_error&&!result.consumer_cancelled&&!device->image){
  if(cancellation_requested(device))result.consumer_cancelled=1;
 }
 if(!error&&!result.short_io&&!result.progress_error&&!result.consumer_cancelled&&
    !device->image&&device->direction==SSX3_SAVE_STORE_DATA){
  int lock_error=pthread_mutex_lock(&device->mutex);
  if(lock_error)error=lock_error;
  else {
   device->write_stage_ready=1;pthread_cond_broadcast(&device->progress_cond);
   while(!device->write_finish_requested&&!device->cancel_requested){
    int e=pthread_cond_wait(&device->progress_cond,&device->mutex);if(e){error=e;break;}
   }
   if(device->cancel_requested&&!error)result.consumer_cancelled=1;
   int e=pthread_mutex_unlock(&device->mutex);if(!error)error=e;
  }
  if(!error&&!result.consumer_cancelled){
   size_t count=device->length-result.payload_bytes,done=0;
   if(count){
    error=data_transfer(device,file,result.payload_bytes,device->snapshot+result.payload_bytes,count,&done);
    result.payload_bytes+=done;if(!error&&done!=count)result.short_io=1;
   }
  }
 }
 if(!error&&!result.short_io&&!result.progress_error&&!result.consumer_cancelled&&!device->image){
  unsigned char signature[20];
  const void *payload=device->direction==SSX3_SAVE_LOAD_DATA?device->payload:device->snapshot;
  if(!payload)payload="";
  if(modern)error=transfer_trailer(device,file,payload,&result);
  else if(integrity(device,payload,device->length,signature))
   error=EIO;
  else if(cancellation_requested(device))result.consumer_cancelled=1;
  else if(device->direction==SSX3_SAVE_STORE_DATA){
   error=data_transfer(device,file,device->length,signature,20,&result.header_bytes);
   if(!error&&result.header_bytes!=20)result.short_io=1;
   if(!error&&!result.short_io){memcpy(device->header,signature,20);result.signature_checked=1;result.signature_valid=1;}
  }else{
   error=data_transfer(device,file,device->length,device->header,20,&result.header_bytes);
   if(!error&&result.header_bytes!=20)result.short_io=1;
   if(!error&&!result.short_io){result.signature_checked=1;
    result.signature_valid=CRYPTO_memcmp(signature,device->header,20)==0;}
  }
 }
 if(device->local&&!modern&&!device->image&&result.signature_valid)result.legacy_port=1;
 pthread_mutex_lock(&device->mutex);
 if(staged&&device->cancel_requested)result.consumer_cancelled=1;
 device->committed=1;
 pthread_mutex_unlock(&device->mutex);
 if(file&&staged){
  int publish=!error&&!result.short_io&&!result.progress_error&&!result.consumer_cancelled;
  if(publish&&device->convert)publish=SSX3_SAVE_PUBLISH_NEW;
  int e=ssx3_native_save_file_publish(&file,temp,target,device->convert?0:device->backups,publish,&result.published);
  if(!error)error=e;
 }
 if(file&&!staged&&!error&&device->direction==SSX3_SAVE_STORE_DATA)
  error=ssx3_native_save_file_flush(file);
 if(file){int e=ssx3_native_save_file_close(&file);if(!error)error=e;}
 if(directory){int e=ssx3_native_save_directory_close(&directory);if(!error)error=e;}
 result.native_error=error;
 pthread_mutex_lock(&device->mutex);device->result=result;device->done=1;
 pthread_cond_broadcast(&device->progress_cond);
 pthread_mutex_unlock(&device->mutex);return NULL;
}
static int begin_data(struct ssx3_native_save_device *device,
 const uint16_t *name,enum ssx3_native_save_direction direction,void *header,void *payload,
 size_t bytes,ssx3_native_save_completion callback,void *context,const unsigned char *convert)
{
 if(!device||!name||!header||(!payload&&bytes&&!convert)||direction<SSX3_SAVE_LOAD_DATA||
    direction>SSX3_SAVE_STORE_DATA||bytes>SIZE_MAX-SSX3_SAVE_TRAILER_BYTES)return EINVAL;

 if(!device->directory)return ENODEV;
 if(!device->local&&!device->key_set)return ENOKEY;
 if(device->active||device->enumerating||device->close_started)return EBUSY;
 unsigned char *snapshot=NULL;
 if(direction==SSX3_SAVE_STORE_DATA){snapshot=malloc(bytes?bytes:1);if(!snapshot)return ENOMEM;
  if(bytes&&!convert)memcpy(snapshot,payload,bytes);}
 device->profile_name=copy_profile_name(name);
 if(!device->profile_name){free(snapshot);return ENOMEM;}
 device->convert=convert!=NULL;
 if(convert)memcpy(device->conversion_token,convert,20);
 device->direction=direction;device->image=0;device->snapshot=snapshot;device->header=header;
 device->payload=payload;device->length=bytes;device->callback=callback;device->context=context;
 device->result=(struct ssx3_native_save_result){0};device->done=device->notified=0;device->retire_error=0;
 device->published=device->delivered=device->read_request=0;device->read_admission=device->read_terminal=0;
 device->write_stage_ready=0;device->write_finish_requested=device->convert;
 device->progress_error=device->range_terminal=0;
 device->cancel_requested=device->suppress_callbacks=device->committed=0;
 device->active=1;
 int error=pthread_create(&device->worker,NULL,data_worker,device);
 if(error){device->active=0;free(snapshot);device->snapshot=NULL;free(device->profile_name);device->profile_name=NULL;return error;}
 return 0;
}
int ssx3_native_save_device_begin_data(struct ssx3_native_save_device *device,
 const uint16_t *name,enum ssx3_native_save_direction direction,void *header,void *payload,
 size_t bytes,ssx3_native_save_completion callback,void *context)
{
 return begin_data(device,name,direction,header,payload,bytes,callback,context,NULL);
}
int ssx3_native_save_device_begin_conversion(struct ssx3_native_save_device *device,
 const uint16_t *name,const unsigned char token[20],size_t bytes)
{
 if(!device||!device->local||!token||memcmp(token,"SSN1",4)||!bytes)return EINVAL;
 return begin_data(device,name,SSX3_SAVE_STORE_DATA,device->conversion_token,NULL,bytes,NULL,NULL,token);
}
int ssx3_native_save_device_begin_image(struct ssx3_native_save_device *device,
 const uint16_t *name,const void *bytes,size_t length,ssx3_native_save_completion callback,void *context)
{
 if(!device||!name||(!bytes&&length))return EINVAL;
 if(device->local)return ENOTSUP;
 if(!device->directory)return ENODEV;
 if(device->active||device->enumerating||device->close_started)return EBUSY;
 unsigned char *snapshot=malloc(length?length:1);if(!snapshot)return ENOMEM;
 if(length)memcpy(snapshot,bytes,length);
 device->profile_name=copy_profile_name(name);
 if(!device->profile_name){free(snapshot);return ENOMEM;}
 device->convert=0;device->direction=SSX3_SAVE_STORE_DATA;device->image=1;device->snapshot=snapshot;
 device->header=NULL;device->payload=NULL;device->length=length;
 device->callback=callback;device->context=context;
 device->result=(struct ssx3_native_save_result){0};device->done=device->notified=0;device->retire_error=0;
 device->published=device->delivered=device->read_request=0;device->read_admission=device->read_terminal=0;
 device->write_stage_ready=device->write_finish_requested=0;
 device->progress_error=device->range_terminal=0;
 device->cancel_requested=device->suppress_callbacks=device->committed=0;
 device->active=1;
 int error=pthread_create(&device->worker,NULL,data_worker,device);
 if(error){device->active=0;free(snapshot);device->snapshot=NULL;free(device->profile_name);device->profile_name=NULL;return error;}
 return 0;
}
static void notify_data(struct ssx3_native_save_device *device,struct ssx3_native_save_result result)
{
 if(!device->notified){device->notified=1;if(!device->suppress_callbacks&&device->callback){device->notifying=1;
  device->callback(device->context,&result);device->notifying=0;}}
}
static int deliver_progress(struct ssx3_native_save_device *device)
{
 if(device->direction!=SSX3_SAVE_LOAD_DATA||device->image)return 0;
 int error=pthread_mutex_lock(&device->mutex);if(error)return error;
 size_t offset=device->delivered,count=device->published-device->delivered;
 int ready=device->read_admission==2&&!device->progress_error&&!device->suppress_callbacks;
 error=pthread_mutex_unlock(&device->mutex);if(error)return error;
 if(!ready)return 0;
 int callback_error=0;
 if(device->progress){device->notifying=1;
  callback_error=device->progress(device->progress_context,offset,
   (const unsigned char *)device->payload+offset,count);
  device->notifying=0;}
 error=pthread_mutex_lock(&device->mutex);if(error)return error;
 device->delivered+=count;device->read_admission=0;
 if(callback_error)device->progress_error=callback_error;
 pthread_cond_broadcast(&device->progress_cond);
 return pthread_mutex_unlock(&device->mutex);
}
int ssx3_native_save_device_admit_read(struct ssx3_native_save_device *device,size_t bytes)
{
 if(!device||!device->active||device->direction!=SSX3_SAVE_LOAD_DATA||device->image||!bytes||bytes>0x10000)return EINVAL;
 if(device->notifying)return EBUSY;
 int error=pthread_mutex_lock(&device->mutex);if(error)return error;
 if(device->done||device->committed||device->cancel_requested||device->progress_error||device->read_terminal)error=EPIPE;
 else if(device->read_admission)error=EBUSY;
 else if(bytes>device->length-device->published)error=EINVAL;
 else {device->read_request=bytes;device->read_admission=1;pthread_cond_broadcast(&device->progress_cond);}
 int unlock_error=pthread_mutex_unlock(&device->mutex);
 return error?error:unlock_error;
}
int ssx3_native_save_device_poll_write_stage(struct ssx3_native_save_device *device,
 int *ready,int *terminal,struct ssx3_native_save_result *result)
{
 if(!device||!ready||!terminal||!result||!device->active||device->image||
    device->direction!=SSX3_SAVE_STORE_DATA)return EINVAL;
 if(device->notifying)return EBUSY;
 int error=pthread_mutex_lock(&device->mutex);if(error)return error;
 *ready=device->write_stage_ready;*terminal=device->done;
 if(*terminal)*result=device->result;
 return pthread_mutex_unlock(&device->mutex);
}
int ssx3_native_save_device_finish_write(struct ssx3_native_save_device *device)
{
 if(!device||!device->active||device->image||device->direction!=SSX3_SAVE_STORE_DATA)return EINVAL;
 if(device->notifying)return EBUSY;
 int error=pthread_mutex_lock(&device->mutex);if(error)return error;
 if(device->done||device->cancel_requested)error=EPIPE;
 else if(!device->write_stage_ready||device->write_finish_requested)error=EBUSY;
 else {device->write_finish_requested=1;pthread_cond_broadcast(&device->progress_cond);}
 int unlock_error=pthread_mutex_unlock(&device->mutex);return error?error:unlock_error;
}
int ssx3_native_save_device_cancel_continue(struct ssx3_native_save_device *device,int *accepted,struct ssx3_native_save_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_save_retirement){0};if(accepted)*accepted=0;
 if(!device||!accepted||!device->active)return EINVAL;if(device->notifying)return EBUSY;
 int error=pthread_mutex_lock(&device->mutex);if(error)return error;
 device->suppress_callbacks=1;
 if(!device->done&&!device->committed&&!device->cancel_requested){device->cancel_requested=1;*accepted=1;
  int wake=pthread_cond_broadcast(&device->progress_cond);if(wake&&!device->retire_error)device->retire_error=wake;}
 out->completed=1;out->operation_error=device->result.native_error?device->result.native_error:device->progress_error;
 int unlock=pthread_mutex_unlock(&device->mutex);if(unlock&&!device->retire_error)device->retire_error=unlock;
 out->cleanup_error=device->retire_error;return out->cleanup_error;
}
int ssx3_native_save_device_cancel(struct ssx3_native_save_device *device,int *accepted)
{struct ssx3_native_save_retirement out={0};return ssx3_native_save_device_cancel_continue(device,accepted,&out);}
int ssx3_native_save_device_poll(struct ssx3_native_save_device *device,int *done,
 struct ssx3_native_save_result *result)
{
 if(!device||!done||!result||!device->active)return EINVAL;
 if(device->notifying)return EBUSY;
 int error=deliver_progress(device);if(error)return error;
 error=pthread_mutex_lock(&device->mutex);if(error)return error;
 *done=device->done;if(*done){*result=device->result;
  if(device->progress_error)result->progress_error=device->progress_error;}
 error=pthread_mutex_unlock(&device->mutex);if(error)return error;
 if(*done)notify_data(device,*result);return 0;
}
int ssx3_native_save_device_retire_continue(struct ssx3_native_save_device *device,struct ssx3_native_save_result *result,struct ssx3_native_save_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_save_retirement){0};if(!device||!result||!device->active)return EINVAL;
 if(device->notifying||device->retire_running)return EBUSY;
 int error=pthread_mutex_lock(&device->mutex);if(error)return error;
 out->operation_error=device->result.native_error?device->result.native_error:device->progress_error;out->cleanup_error=device->retire_error;
 if(!device->done&&!device->cancel_requested&&!device->suppress_callbacks){int unlock=pthread_mutex_unlock(&device->mutex);
  if(unlock&&!device->retire_error)device->retire_error=unlock;out->cleanup_error=device->retire_error;return unlock?unlock:EBUSY;}
 device->retire_running=1;
 while(!device->done){error=pthread_cond_wait(&device->progress_cond,&device->mutex);if(error){if(!device->retire_error)device->retire_error=error;break;}}
 if(!error){*result=device->result;if(device->progress_error)result->progress_error=device->progress_error;}
 {int unlock=pthread_mutex_unlock(&device->mutex);if(unlock){if(!device->retire_error)device->retire_error=unlock;if(!error)error=unlock;}}
 if(!error){notify_data(device,*result);error=pthread_join(device->worker,NULL);if(error&&!device->retire_error)device->retire_error=error;}
 device->retire_running=0;out->operation_error=device->result.native_error?device->result.native_error:device->progress_error;out->cleanup_error=device->retire_error;
 if(error)return error;
 free(device->snapshot);device->snapshot=NULL;free(device->profile_name);device->profile_name=NULL;device->active=0;out->completed=1;device->retire_error=0;return out->cleanup_error;
}
int ssx3_native_save_device_retire(struct ssx3_native_save_device *device,struct ssx3_native_save_result *result)
{struct ssx3_native_save_retirement out={0};return ssx3_native_save_device_retire_continue(device,result,&out);}
int32_t ssx3_native_save_required_blocks(int32_t payload_bytes)
{
 uint32_t bits;memcpy(&bits,&payload_bytes,sizeof bits);bits+=20u;
 int32_t total;memcpy(&total,&bits,sizeof total);
 if(total<=0x4000)return 4;
 return total/0x4000+(total%0x4000?4:3);
}
uint64_t ssx3_native_save_available_blocks(uint64_t unit_bytes,uint64_t units)
{
 __uint128_t blocks=(__uint128_t)unit_bytes*units/0x4000u;
 return blocks>UINT64_MAX?UINT64_MAX:(uint64_t)blocks;
}
uint64_t ssx3_native_save_local_blocks(uint64_t unit,uint32_t payload_bytes,uint64_t previous_bytes)
{
 if(!unit)unit=16384;
 __uint128_t staged=(uint64_t)payload_bytes+SSX3_SAVE_TRAILER_BYTES;
 __uint128_t units=1+(staged+unit-1)/unit+((__uint128_t)previous_bytes+unit-1)/unit;
 return (uint64_t)((units*unit+16383)/16384);
}
uint64_t ssx3_native_save_new_blocks(const struct ssx3_native_save_device *device,uint32_t payload_bytes)
{
 if(device&&device->local)return ssx3_native_save_local_blocks(device->unit_bytes,payload_bytes,0);
 return ssx3_native_save_required_blocks((int32_t)payload_bytes);
}
int ssx3_native_save_device_write_blocks(struct ssx3_native_save_device *device,
 const uint16_t *name,int32_t payload_bytes,uint64_t *blocks)
{
 if(!device||!name||!*name||payload_bytes<=0||payload_bytes>INT32_MAX-20||!blocks)return EINVAL;
 if(!device->directory)return ENODEV;
 if(device->active||device->enumerating||device->close_started)return EBUSY;
 struct ssx3_native_save_entry_files files={0};
 if(device->local&&device->backups){
  char directory[128];slot_name(device,name,directory);
  int e=ssx3_native_save_device_inspect(device,directory,&files);
  if(e&&e!=ENOENT)return e;
  if(files.data_present&&!files.data_regular)return EINVAL;
 }
 if(device->local&&!device->unit_bytes){
  uint64_t unit,available;
  int e=ssx3_native_save_device_capacity(device,&unit,&available);
  if(e)return e;
 }
 *blocks=device->local?ssx3_native_save_local_blocks(device->unit_bytes,payload_bytes,files.modern?files.data_size:0):
  (uint64_t)ssx3_native_save_required_blocks(payload_bytes);
 return 0;
}
/* 17FDD8 / 17FDC4: 48-bit modular accumulation of UTF-16 code units,
 * formatted as twelve uppercase hexadecimal digits. */
void ssx3_native_save_directory_name(const uint16_t *name,char result[13])
{
 static const char hex[]="0123456789ABCDEF";
 uint64_t hash=0;
 while(*name)hash=((hash<<16)+*name++)%UINT64_C(0xffffffffffc5);
 for(unsigned i=0;i<12;i++)result[11-i]=hex[(hash>>(i*4))&15u];
 result[12]='\0';
}

static void put16(unsigned char **out,uint16_t value)
{*(*out)++=(unsigned char)value;*(*out)++=(unsigned char)(value>>8);}
size_t ssx3_native_save_metadata(const uint16_t *name,int no_copy,void *out,size_t capacity)
{
 static const uint16_t prefix[]={0xfeff,'N','a','m','e','='};
 static const uint16_t ending[]={'\r','\n'};
 static const uint16_t copy[]={'N','o','C','o','p','y','=','1','\r','\n'};
 size_t count=0;while(name[count])count++;
 if(count>(SIZE_MAX/2)-(sizeof prefix/sizeof *prefix)-(sizeof ending/sizeof *ending)-(no_copy?sizeof copy/sizeof *copy:0))return 0;
 size_t size=(count+sizeof prefix/sizeof *prefix+sizeof ending/sizeof *ending+(no_copy?sizeof copy/sizeof *copy:0))*2;
 if(!out||capacity<size)return size;
 unsigned char *p=out;
 for(size_t i=0;i<sizeof prefix/sizeof *prefix;i++)put16(&p,prefix[i]);
 for(size_t i=0;i<count;i++)put16(&p,name[i]);
 for(size_t i=0;i<sizeof ending/sizeof *ending;i++)put16(&p,ending[i]);
 if(no_copy)for(size_t i=0;i<sizeof copy/sizeof *copy;i++)put16(&p,copy[i]);
 return size;
}
