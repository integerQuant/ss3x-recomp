#include "scripts/sound/script_sound_bank.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
int ssx3_sound_effect_buffer_retain(struct ssx3_sound_effect_buffer *b)
{if(!b)return EINVAL;size_t n=atomic_load_explicit(&b->references,memory_order_acquire);
 for(;;){if(!n)return EINVAL;if(n==SIZE_MAX)return EOVERFLOW;
  if(atomic_compare_exchange_weak_explicit(&b->references,&n,n+1,memory_order_acq_rel,memory_order_acquire))return 0;}}
void ssx3_sound_effect_buffer_release(struct ssx3_sound_effect_buffer **p)
{if(p&&*p){struct ssx3_sound_effect_buffer *b=*p;*p=NULL;if(atomic_fetch_sub_explicit(&b->references,1,memory_order_acq_rel)==1)free(b);}}
static uint32_t read32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void clear_instrument(struct ssx3_script_sound_instrument *instrument)
{
 for(size_t i=0;i<instrument->ranges.count;i++)free(instrument->ranges.layers[i].envelope);
 free(instrument->ranges.layers);memset(&instrument->ranges,0,sizeof instrument->ranges);
 memset(&instrument->sample,0,sizeof instrument->sample);instrument->decoded=0;
}
int ssx3_script_sound_bank_close(struct ssx3_script_sound_bank *bank)
{
 if(!bank||bank->voice_uses||bank->operation_uses||bank->slot_owned)return 0;
 for(size_t i=0;bank->instruments&&i<bank->count;i++)clear_instrument(&bank->instruments[i]);
 free(bank->instruments);ssx3_native_owned_archive_release(&bank->archive);free(bank->owned_file_bytes);ssx3_sound_effect_buffer_release(&bank->borrowed_buffer);memset(bank,0,sizeof *bank);return 1;
}
int ssx3_script_sound_bank_voice_retain(struct ssx3_script_sound_bank *bank)
{if(!bank||(!bank->archive&&!bank->owned_file_bytes&&!bank->borrowed_buffer)||bank->voice_uses==SIZE_MAX)return 0;++bank->voice_uses;return 1;}
static void dispose_detached(struct ssx3_script_sound_bank *bank)
{if(bank&&bank->heap_owned&&!bank->slot_owned&&!bank->voice_uses&&!bank->operation_uses){if(ssx3_script_sound_bank_close(bank))free(bank);}}
int ssx3_script_sound_bank_voice_release(struct ssx3_script_sound_bank *bank)
{if(!bank||!bank->voice_uses)return 0;--bank->voice_uses;dispose_detached(bank);return 1;}
int ssx3_script_sound_bank_operation_retain(struct ssx3_script_sound_bank *bank)
{if(!bank||(!bank->archive&&!bank->owned_file_bytes&&!bank->borrowed_buffer)||bank->operation_uses==SIZE_MAX)return 0;++bank->operation_uses;return 1;}
void ssx3_script_sound_bank_operation_release(struct ssx3_script_sound_bank *bank)
{if(bank&&bank->operation_uses){--bank->operation_uses;dispose_detached(bank);}}
void ssx3_script_sound_bank_detach_slot(struct ssx3_script_sound_bank *bank)
{if(bank){bank->slot_owned=0;dispose_detached(bank);}}
/* Static decoder 19B720/19E550 reads from the source pointer, independently
 * of the BIG member length. Record the real archive allocation extent once;
 * metadata and semantic decoder reads stay within bytes_count. Only the
 * terminal, unused bitreader preload may inspect the following owned byte. */
size_t ssx3_script_sound_bank_sample_backing(const struct ssx3_script_sound_bank *bank)
{
 /* Some direct, non-owning test banks initialize only their leaf extent. */
 return bank?(bank->sample_backing_count?bank->sample_backing_count:bank->bytes_count):0;
}
int ssx3_script_sound_bank_open(struct ssx3_script_sound_bank *bank,struct ssx3_native_owned_archive *archive,const struct ssx3_native_archive_node *node,int *error)
{
 if(!bank||bank->archive||bank->owned_file_bytes||bank->borrowed_buffer||!archive||!node||!error)return 0;*error=0;
 const struct ssx3_native_archive_node *root=ssx3_native_owned_archive_root(archive);
 if(!root||!root->bytes||!node->bytes){*error=EINVAL;return 0;}
 uintptr_t base=(uintptr_t)root->bytes,at=(uintptr_t)node->bytes;
 if(at<base||at-base>root->size||node->size>root->size-(at-base)){*error=EINVAL;return 0;}
 size_t backing=root->size-(size_t)(at-base);
 int e=ssx3_native_owned_archive_retain(archive);if(e){*error=e;return 0;}
 bank->archive=archive;bank->bytes=node->bytes;bank->bytes_count=node->size;
 bank->sample_backing_count=backing;return 1;
}
int ssx3_script_sound_bank_prepare(struct ssx3_script_sound_bank *bank,int *error)
{
 if(!bank||(!bank->archive&&!bank->owned_file_bytes&&!bank->borrowed_buffer)||!error)return 0;*error=0;if(bank->directory_ready)return 1;
 const unsigned char *bytes=bank->bytes;size_t length=bank->bytes_count;
 if(length<20){*error=EINVAL;return 0;}
 size_t count=(size_t)bytes[6]|(size_t)bytes[7]<<8;
 if(count>(length-20)/4||count>SIZE_MAX/sizeof *bank->instruments){*error=EINVAL;return 0;}
 struct ssx3_script_sound_instrument *entries=count?calloc(count,sizeof *entries):NULL;
 if(count&&!entries){*error=ENOMEM;return 0;}
 for(size_t i=0;i<count;i++){
  size_t position=20+i*4;uint32_t relative=read32(bytes+position);if(!relative)continue;
  if(relative>=length-position){entries[i].invalid=1;continue;}
  size_t target=position+(size_t)relative;
  entries[i].encoded=bytes+target;entries[i].encoded_bytes=length-target;
 }
 bank->instruments=entries;bank->count=count;bank->directory_ready=1;return 1;
}
struct ssx3_script_sound_instrument *ssx3_script_sound_bank_instrument(struct ssx3_script_sound_bank *bank,size_t index,int *error)
{
 if(!bank||(!bank->archive&&!bank->owned_file_bytes&&!bank->borrowed_buffer)||!error)return NULL;*error=0;
 if(!bank->directory_ready){
  /* 191610 returns on an out-of-range selector before touching entries. */
  if(bank->bytes_count<8){*error=EINVAL;return NULL;}
  size_t count=(size_t)bank->bytes[6]|(size_t)bank->bytes[7]<<8;
  if(index>=count)return NULL;
 }
 if(!ssx3_script_sound_bank_prepare(bank,error))return NULL;
 if(index>=bank->count)return NULL;
 struct ssx3_script_sound_instrument *instrument=&bank->instruments[index];
 if(instrument->invalid){*error=EINVAL;return NULL;}
 if(!instrument->encoded)return NULL;if(instrument->decoded)return instrument;
 int e=ssx3_audio_instrument_ranges_decode(&instrument->ranges,bank->bytes,bank->bytes_count,instrument->encoded);
 if(e){*error=e;return NULL;}
 if(!ssx3_audio_pt07_decode(&instrument->sample,bank->bytes,bank->bytes_count,instrument->encoded)){
  clear_instrument(instrument);*error=ENOTSUP;return NULL;
 }
 instrument->decoded=1;return instrument;
}
int ssx3_script_sound_registry_open(struct ssx3_script_sound_registry *registry,struct ssx3_audio_channel_actor *actor,size_t capacity,int *error)
{
 if(!registry||registry->actor||registry->slots||!actor||!error)return 0;*error=0;
 if(capacity>UINT16_MAX||capacity>SIZE_MAX/sizeof *registry->slots){*error=EOVERFLOW;return 0;}
 struct ssx3_script_sound_bank_slot *slots=capacity?calloc(capacity,sizeof *slots):NULL;
 if(capacity&&!slots){*error=ENOMEM;return 0;}
 registry->actor=actor;registry->slots=slots;registry->capacity=capacity;return 1;
}
int ssx3_script_sound_registry_register(struct ssx3_script_sound_registry *registry,struct ssx3_native_owned_archive *archive,const struct ssx3_native_archive_node *node,int32_t *slot,int *error)
{
 if(!registry||!registry->actor||!archive||!node||!slot||!error)return 0;*error=0;
 registry->removal_callback_installed=1; /* 18DFF0, before 1915E0. */
 if(registry->native_error){*error=registry->native_error;return 0;}
 size_t i=0;while(i<registry->capacity&&registry->slots[i].bank)++i;
 if(i==registry->capacity){*error=ENOSPC;return 0;}
 struct ssx3_script_sound_bank *bank=calloc(1,sizeof *bank);if(!bank){*error=ENOMEM;return 0;}
 if(!ssx3_script_sound_bank_open(bank,archive,node,error)){free(bank);return 0;}
 bank->slot_owned=1;bank->heap_owned=1;registry->slots[i].bank=bank;registry->slots[i].state=0;*slot=(int32_t)i;return 1;
}
int ssx3_script_sound_registry_register_borrowed(struct ssx3_script_sound_registry *r,struct ssx3_sound_effect_buffer *b,size_t size,int32_t *slot,int *error)
{
 if(!r||!r->actor||!b||!size||size>b->size||!slot||!error)return 0;*error=0;
 r->removal_callback_installed=1;if(r->native_error){*error=r->native_error;return 0;}
 size_t i=0;while(i<r->capacity&&r->slots[i].bank)++i;
 if(i==r->capacity){*error=ENOSPC;return 0;}
 struct ssx3_script_sound_bank *bank=calloc(1,sizeof *bank);if(!bank){*error=ENOMEM;return 0;}
 int e=ssx3_sound_effect_buffer_retain(b);if(e){free(bank);*error=e;return 0;}
 bank->borrowed_buffer=b;bank->bytes=b->bytes;bank->bytes_count=size;bank->sample_backing_count=size;bank->slot_owned=1;bank->heap_owned=1;
 r->slots[i].bank=bank;r->slots[i].state=0;*slot=(int32_t)i;return 1;
}
int ssx3_script_sound_registry_register_file(struct ssx3_script_sound_registry *registry,unsigned char **bytes,size_t size,int32_t *slot,int *error)
{
 if(!registry||!registry->actor||!bytes||!*bytes||!size||!slot||!error)return 0;*error=0;
 registry->removal_callback_installed=1; /* 18DFF0, before 1915E0. */
 if(registry->native_error){*error=registry->native_error;return 0;}
 size_t i=0;while(i<registry->capacity&&registry->slots[i].bank)++i;
 if(i==registry->capacity){*error=ENOSPC;return 0;}
 struct ssx3_script_sound_bank *bank=calloc(1,sizeof *bank);if(!bank){*error=ENOMEM;return 0;}
 bank->owned_file_bytes=*bytes;bank->bytes=*bytes;bank->bytes_count=size;bank->sample_backing_count=size;bank->slot_owned=1;bank->heap_owned=1;
 registry->slots[i].bank=bank;registry->slots[i].state=0;*bytes=NULL;*slot=(int32_t)i;return 1;
}
int ssx3_script_sound_registry_close(struct ssx3_script_sound_registry *registry,int *error)
{
 if(!registry||!registry->actor||!error)return 0;*error=0;
 if(registry->active_removals||registry->active_events){*error=EBUSY;return 0;}
 for(size_t i=0;i<registry->capacity;i++)if(registry->slots[i].bank){*error=EBUSY;return 0;}
 free(registry->slots);memset(registry,0,sizeof *registry);return 1;
}
