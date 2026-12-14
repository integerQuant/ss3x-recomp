#include "scripts/runtime/script_program_asset.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static uint16_t u16(const unsigned char *p){return (uint16_t)((uint16_t)p[0]|(uint16_t)p[1]<<8);}
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
int ssx3_script_program_asset_close(struct ssx3_script_program_asset *asset)
{
 if(!asset||asset->task_uses)return 0;
 for(size_t s=0;s<asset->scopes_decoded;s++){
  struct ssx3_script_program_scope *scope=&asset->scopes[s];
  for(size_t c=0;c<scope->commands_decoded;c++){
   struct ssx3_script_program_command *command=&scope->commands[c];
   for(size_t i=0;i<command->locals_decoded;i++){
    struct ssx3_script_program_local *local=&command->locals[i];int closed;
    if(!local->decoded)continue;
    if(local->kind==0)closed=ssx3_native_script_curve_asset_close(&local->value.curve);
    else if(local->kind<3)closed=ssx3_native_script_event_asset_close(&local->value.event);
    else closed=ssx3_native_script_pulse_asset_close(&local->value.pulse);
    if(!closed)return 0;
   }
   free(command->locals);command->locals=NULL;command->locals_decoded=0;
  }
  free(scope->commands);scope->commands=NULL;scope->commands_decoded=0;
 }
 free(asset->scopes);ssx3_native_owned_archive_release(&asset->archive);memset(asset,0,sizeof *asset);return 1;
}
int ssx3_script_program_asset_task_retain(struct ssx3_script_program_asset *asset)
{if(!asset||!asset->archive||asset->task_uses==SIZE_MAX)return 0;++asset->task_uses;return 1;}
int ssx3_script_program_asset_task_release(struct ssx3_script_program_asset *asset)
{if(!asset||!asset->task_uses)return 0;--asset->task_uses;return 1;}
int ssx3_script_program_local_prepare(struct ssx3_script_program_local *local,int *error)
{
 if(!local||!error)return 0;*error=0;if(local->decoded)return 1;
 if(local->kind>3){*error=ENOTSUP;return 0;}
 int ok=local->kind==0?ssx3_native_script_curve_asset_open(&local->value.curve,local->encoded_payload,local->encoded_bytes,error):
  local->kind<3?ssx3_native_script_event_asset_open(&local->value.event,local->encoded_payload,local->encoded_bytes,local->kind,error):
                ssx3_native_script_pulse_asset_open(&local->value.pulse,local->encoded_payload,local->encoded_bytes,error);
 if(ok)local->decoded=1;return ok;
}
static int decode_command(struct ssx3_script_program_command *command,const unsigned char *block,size_t bytes,size_t offset,int *error)
{
 if(offset>bytes||bytes-offset<8){*error=EINVAL;return 0;}
 const unsigned char *source=block+offset;size_t header=u16(source);
 if(header<8||header>bytes-offset){*error=EINVAL;return 0;}
 command->local_count=source[2];command->observer_key=source[3];command->time=u32(source+4);
 command->encoded_metadata=header>8?source+8:NULL;command->metadata_bytes=header>8?header-8:0;
 if(command->observer_key==5){
  if(command->metadata_bytes<32){*error=EINVAL;return 0;}
  const unsigned char *m=command->encoded_metadata;
  memcpy(&command->rider.target,m,1);
  memcpy(&command->rider.relative_frame,m+1,1);
  uint16_t mask=u16(m+2);memcpy(&command->rider.player_mask,&mask,sizeof mask);
  memcpy(command->rider.flags,m+4,sizeof command->rider.flags);
  for(unsigned i=0;i<3;i++){
   uint32_t v=u32(m+8+i*4);memcpy(&command->rider.translation[i],&v,sizeof v);
   v=u32(m+20+i*4);memcpy(&command->rider.rotation_degrees[i],&v,sizeof v);
  }
 }
 size_t count=command->local_count;
 command->locals=count?calloc(count,sizeof *command->locals):NULL;
 if(count&&!command->locals){*error=ENOMEM;return 0;}
 size_t cursor=offset+header;
 for(size_t i=0;i<count;i++){
  if(cursor>bytes||bytes-cursor<4){*error=EINVAL;return 0;}
  uint16_t kind=u16(block+cursor),length=u16(block+cursor+2);cursor+=4;
  if(length>bytes-cursor){*error=EINVAL;return 0;}
  struct ssx3_script_program_local *local=&command->locals[i];local->kind=kind;
  local->encoded_payload=block+cursor;local->encoded_bytes=length;
  command->locals_decoded=i+1;cursor+=length;
 }
 return 1;
}
int ssx3_script_program_asset_open(struct ssx3_script_program_asset *asset,struct ssx3_native_owned_archive *archive,const struct ssx3_native_archive_node *node,uint32_t source_key,int *error)
{
 if(!asset||asset->archive||!archive||!node||!error)return 0;*error=0;
 const unsigned char *data=node->bytes;size_t bytes=node->size;
 if(bytes<44){*error=EINVAL;return 0;}size_t header=u16(data+2),count=data[1];
 /* F7760 accesses its source extension +18/+1C before publication. */
 if(header<=12||header>bytes){*error=EINVAL;return 0;}
 int e=ssx3_native_owned_archive_retain(archive);if(e){*error=e;return 0;}
 asset->archive=archive;asset->header_word4=u32(data+4);asset->header_word8=u32(data+8);
 asset->resource_id=u32(data+36);asset->source_key=source_key;
 asset->relative_frame_mode=data[12];
 /* F7400 returns ISB+12; F97E0 and F83E0 consume these as signed
  * bytes/shorts. Decode at the archive boundary, retaining the original
  * view for existing metadata consumers. */
 struct ssx3_script_program_transition *transitions[2]={&asset->start_transition,&asset->end_transition};
 for(unsigned i=0;i<2;i++){
  const unsigned char *p=data+20+8*i;
  memcpy(&transitions[i]->type,p,1);memcpy(&transitions[i]->color,p+1,1);
  uint16_t v=u16(p+2);memcpy(&transitions[i]->fade_in,&v,2);
  v=u16(p+4);memcpy(&transitions[i]->hold,&v,2);
  v=u16(p+6);memcpy(&transitions[i]->fade_out,&v,2);
 }
 /* ID and the source-written key are native fields; never expose their
  * stale serialized copies through a future metadata consumer. */
 asset->encoded_header_prefix=data+12;asset->encoded_header_suffix=header>44?data+44:NULL;asset->header_suffix_bytes=header>44?header-44:0;
 asset->scope_count=count;asset->scopes=count?calloc(count,sizeof *asset->scopes):NULL;
 if(count&&!asset->scopes){*error=ENOMEM;goto fail;}
 size_t cursor=header;
 for(size_t s=0;s<count;s++){
  if(cursor>bytes||bytes-cursor<12){*error=EINVAL;goto fail;}
  const unsigned char *block=data+cursor;size_t length=u32(block);uint32_t declared=u32(block+4);
  /* F1C20 always reads the first command offset, even when the separately
   * observable source count is zero. */
  size_t commands=declared?declared:1u;
  if(length<12||length>bytes-cursor||commands>(length-8)/4){*error=EINVAL;goto fail;}
  struct ssx3_script_program_scope *scope=&asset->scopes[s];asset->scopes_decoded=s+1;
  scope->source_command_count=declared;scope->command_count=commands;scope->commands=calloc(commands,sizeof *scope->commands);
  if(!scope->commands){*error=ENOMEM;goto fail;}
  for(size_t c=0;c<commands;c++){
   scope->commands_decoded=c+1;
   if(!decode_command(&scope->commands[c],block,length,u32(block+8+c*4),error))goto fail;
  }
  cursor+=length;
 }
 return 1;
fail:ssx3_script_program_asset_close(asset);return 0;
}
