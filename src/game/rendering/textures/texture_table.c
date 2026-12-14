#include "rendering/textures/texture_table.h"
#include "platform/common/art.h"
#include "rendering/frames/source.h"
#include <errno.h>
#include "rendering/startup/graphics_owner.h"
#include "rendering/renderer/owner.h"
#include <stdio.h>
#include "rendering/textures/texture_decode.h"
#include <stdlib.h>
#include <string.h>

static int texture_call(struct ssx3_renderer *r,struct ssx3_native_image_call *q)
{
 struct ssx3_graphics *g=r->graphics;
 ssx3_native_graphics_outcome o=ssx3_startup_native_graphics_image_call(g->producer,q);
 if(o.code==SSX3_NATIVE_GRAPHICS_OK&&q->status==SSX3_VK_OK)return 1;
 if(!g->failed){g->failed=1;g->first_failure=o;g->first_image_failure=q->native_error;}
 ssx3_renderer_native_fail(r);return 0;
}
void ssx3_renderer_texture_table_initialize(struct ssx3_renderer *r)
{
 struct ssx3_texture_table *t=&r->textures;
 memset(t,0,sizeof *t);
 for(unsigned i=0;i<512;i++){
  t->dynamic_nodes[i].id=(uint16_t)(1536+i);t->dynamic_nodes[i].available=1;
  t->dynamic_nodes[i].next=i+1<512?&t->dynamic_nodes[i+1]:NULL;
 }
 t->free_head=t->dynamic_nodes;
}
int ssx3_renderer_texture_set_source_name(struct ssx3_renderer *r,int32_t id,const char *name)
{
 if(!r||!ssx3_renderer_is_source(r)||id<0||id>=2048||!r->textures.entry[id]||!name)return 0;
 r->textures.entry[id]->source_name=name;return 1;
}
static void texture_marks_reset_source(struct ssx3_renderer *r)
{memset(r->textures.live,0,sizeof r->textures.live);}
static void texture_marks_snapshot_source(struct ssx3_renderer *r)
{memcpy(r->textures.cleanup_snapshot,r->textures.live,sizeof r->textures.live);}
struct ssx3_native_texture *ssx3_renderer_texture_image(const struct ssx3_texture_table *t,unsigned id)
{return id<2048&&t->entry[id]?t->entry[id]->image:NULL;}
static enum ssx3_vk_status allocate_record(struct ssx3_renderer *r,int32_t desired,int32_t *id)
{
 struct ssx3_texture_table *t=&r->textures;
 unsigned selected;
 if(desired<0){
  if(!t->free_head)return SSX3_VK_NOMEM;
  selected=t->free_head->id;
 }else{
  /* Explicit IDs are the original static asset range, separate from the
   * dynamic allocator. Admission prevents overwriting an existing owner. */
  if(desired>=1536)return SSX3_VK_ARGUMENT;selected=(unsigned)desired;
 }
 if(t->entry[selected])return SSX3_VK_BUSY;
 struct ssx3_game_texture *texture=calloc(1,sizeof *texture);
 if(!texture)return SSX3_VK_NOMEM;
 if(desired<0){struct ssx3_texture_free_node *n=t->free_head;t->free_head=n->next;n->next=NULL;n->available=0;t->dynamic_count++;}
 else t->static_count++;
 t->entry[selected]=texture;*id=(int32_t)selected;return SSX3_VK_OK;
}
static int texture_create_rgba(struct ssx3_renderer *r,int32_t desired,
 uint32_t width,uint32_t height,uint32_t levels,enum ssx3_game_texture_kind kind,VkImageUsageFlags usage,
 const struct ssx3_vk_image_level *pixels,int32_t *result_id,struct ssx3_texture_load_outcome *outcome,
 enum ssx3_texture_source_mode source_mode,uint32_t storage_width,uint32_t storage_height)
{
 if(outcome)*outcome=(struct ssx3_texture_load_outcome){.decode=SSX3_IMAGE_DECODED,.native_status=SSX3_VK_ARGUMENT};
 if(!r||!result_id||!width||!height||!levels||levels>14||kind<SSX3_GAME_TEXTURE_RGBA8||kind>SSX3_GAME_TEXTURE_YUY2||r->native_error)return 0;
 enum ssx3_vk_status allocation=allocate_record(r,desired,result_id);
 if(allocation){if(outcome)outcome->native_status=allocation;ssx3_renderer_native_fail(r);return 0;}
 struct ssx3_game_texture *texture=r->textures.entry[*result_id];
 texture->width=width;texture->height=height;texture->level_count=levels;texture->kind=kind;
 texture->source_mode=source_mode;
 r->textures.live[*result_id]=1;
 struct ssx3_native_image_call q={.operation=SSX3_IMAGE_CREATE,.texture_slot=&texture->image,
  .width=storage_width,.height=storage_height,.levels=levels,.usage=usage,.upload_levels=pixels,.status=SSX3_VK_NOT_READY};
 ssx3_native_graphics_outcome service=ssx3_startup_native_graphics_image_call(r->graphics->producer,&q);
 if(outcome){outcome->service=service;outcome->native_status=q.status;outcome->native_error=q.native_error;}
 if(service.code==SSX3_NATIVE_GRAPHICS_OK&&q.status==SSX3_VK_OK)return 1;
 if(!r->graphics->failed){r->graphics->failed=1;r->graphics->first_failure=service;r->graphics->first_image_failure=q.native_error;}
 ssx3_renderer_native_fail(r);return 0;
}
static int texture_create_rgba_source(struct ssx3_renderer *r,int32_t desired,
 uint32_t width,uint32_t height,uint32_t levels,enum ssx3_game_texture_kind kind,VkImageUsageFlags usage,
 const struct ssx3_vk_image_level *pixels,int32_t *result_id,struct ssx3_texture_load_outcome *outcome)
{
 return texture_create_rgba(r,desired,width,height,levels,kind,usage,pixels,result_id,outcome,
                            SSX3_TEXTURE_SOURCE_UNESTABLISHED,width,height);
}
/* Movie frames have real RGBA storage at their full display dimensions.
 * The image owner remains attached for upload at the actual bind/consume. */
int ssx3_renderer_texture_create_movie(struct ssx3_renderer *r,
 struct ssx3_native_movie_image_owner *owner,uint32_t width,uint32_t height,
 int32_t *result_id,struct ssx3_texture_load_outcome *outcome)
{
 if(!r||!owner||!result_id||!width||(width&1u)||!height||!ssx3_renderer_is_source(r))return 0;
 *result_id=-1;
 int ok=texture_create_rgba(r,-1,width,height,1,SSX3_GAME_TEXTURE_RGBA8,
  VK_IMAGE_USAGE_SAMPLED_BIT,NULL,result_id,outcome,SSX3_TEXTURE_SOURCE_BORROWED,width,height);
 /* Publication can precede a native upload/wait error. The exact allocated
  * record still belongs to this movie and must be retired by its close. */
 if(*result_id>=0)r->textures.entry[*result_id]->movie_image=owner;
 return ok;
}
/* The loading caller owns decoding; Source owns table/image publication.
 * Sample storage transfers at the actual allocation, including native failure. */
static int texture_load_decoded_source(struct ssx3_renderer *r,int32_t desired,
 enum ssx3_texture_source_mode mode,struct ssx3_decoded_image *image,
 int32_t *result_id,struct ssx3_texture_load_outcome *outcome)
{
 int32_t allocated=-1;
 int ok=texture_create_rgba(r,desired,image->width,image->height,image->level_count,image->kind,
  VK_IMAGE_USAGE_SAMPLED_BIT,image->levels,&allocated,outcome,mode,image->levels[0].width,image->levels[0].height);
 *result_id=allocated;
 if(allocated>=0){struct ssx3_game_texture *texture=r->textures.entry[allocated];
  texture->sample=(struct ssx3_player_texture_sample_data){image->sample_pixels,image->sample_bytes,image->width,image->height,image->kind};
  image->sample_pixels=NULL;image->sample_bytes=0;
 }
 return ok;
}
int ssx3_renderer_texture_finish(struct ssx3_renderer *r,unsigned id)
{
 if(id>=2048||!r->textures.entry[id])return 0;
 struct ssx3_native_image_call q={.operation=SSX3_IMAGE_FINISH,.texture_slot=&r->textures.entry[id]->image};
 return texture_call(r,&q);
}
int ssx3_renderer_texture_update_level0(struct ssx3_renderer *r,unsigned id,
 const struct ssx3_vk_image_level *pixels)
{
 if(id>=2048||!r->textures.entry[id]||!pixels)return 0;
 struct ssx3_native_image_call q={.operation=SSX3_IMAGE_UPDATE_LEVEL,
  .texture_slot=&r->textures.entry[id]->image,.upload_levels=pixels,.level=0};
 int ok=texture_call(r,&q);
 /* The generic RGBA upload does not provide the native encoded source used
  * by 1D3240. Never expose an obsolete sample after this update. */
 free((void *)r->textures.entry[id]->sample.pixels);
 memset(&r->textures.entry[id]->sample,0,sizeof r->textures.entry[id]->sample);
 return ok;
}
/* Detached selectors retain their actual image until admitted commands finish. */
int ssx3_renderer_texture_reap_retired(struct ssx3_renderer *r)
{
 struct ssx3_game_texture **link=&r->textures.retired;
 while(*link){
  struct ssx3_game_texture *t=*link;
  if(t->command_readers){link=&t->retired_next;continue;}
  if(t->image){if(!ssx3_graphics_evict_cached_texture(r->graphics,t->image))return 0;struct ssx3_native_image_call q={.operation=SSX3_IMAGE_RELEASE,.texture_slot=&t->image};if(!texture_call(r,&q))return 0;}
  *link=t->retired_next;free((void *)t->sample.pixels);free(t);
 }
 return 1;
}
int ssx3_renderer_texture_capture_command(struct ssx3_renderer *r,int32_t id,struct ssx3_game_texture **out)
{
 *out=NULL;if(id>2048)id=0;if(id==2048)return 0;
 if(id<0||!r->textures.entry[id])return 1;
 struct ssx3_game_texture *t=r->textures.entry[id];if(t->command_readers==SIZE_MAX)return 0;
 ++t->command_readers;*out=t;return 1;
}
void ssx3_renderer_texture_release_command(struct ssx3_game_texture **slot)
{if(slot&&*slot){struct ssx3_game_texture *t=*slot;*slot=NULL;--t->command_readers;}}
int ssx3_renderer_texture_remove(struct ssx3_renderer *r,unsigned id)
{
 if(!ssx3_renderer_texture_reap_retired(r))return 0;
 if(id>=2048||!r->textures.entry[id])return 0;
 struct ssx3_texture_table *t=&r->textures;struct ssx3_game_texture *texture=t->entry[id];
 if(texture->queued_readers || (texture->movie_image && texture->command_readers)){
  static const struct ssx3_game_texture *reported;
  if(r->owner&&r->owner->fatal_quiesced&&reported!=texture){reported=texture;
   fprintf(stderr,"FATAL_TEXTURE_RETAINED selector=%u readers=%zu commands=%zu movie=%u\n",id,texture->queued_readers,texture->command_readers,texture->movie_image!=NULL);}
  return 0;
 }
 if(texture->command_readers){texture->retired_next=t->retired;t->retired=texture;}
 else if(texture->image){
  if(!ssx3_graphics_evict_cached_texture(r->graphics,texture->image))return 0;
  struct ssx3_native_image_call q={.operation=SSX3_IMAGE_RELEASE,.texture_slot=&texture->image};
  if(!texture_call(r,&q)){
   static const struct ssx3_game_texture *reported;
   if(r->owner&&r->owner->fatal_quiesced&&reported!=texture){reported=texture;
    fprintf(stderr,"FATAL_TEXTURE_RELEASE_FAILURE selector=%u status=%d vk=%d detail=\"%s\"\n",id,q.status,q.native_error.status,q.native_error.detail);}
   return 0;
  }
 }
 if(!texture->command_readers){free((void *)texture->sample.pixels);free(texture);}t->entry[id]=NULL;
 if(id<1536)t->static_count--;
 else {struct ssx3_texture_free_node *n=&t->dynamic_nodes[id-1536];n->next=t->free_head;n->available=1;t->free_head=n;t->dynamic_count--;}
 t->cleanup_snapshot[id]=0;return 1;
}
static int texture_release_continue(struct ssx3_renderer *r,struct ssx3_game_texture *texture,struct ssx3_sound_cancel_outcome *out)
{
 *out=(struct ssx3_sound_cancel_outcome){.cleanup_error=texture->retirement_error};
 if(!texture->image){out->completed=1;return out->cleanup_error;}
 if(!ssx3_graphics_evict_cached_texture(r->graphics,texture->image)){
  if(r->graphics->failed&&!texture->retirement_error)texture->retirement_error=r->graphics->first_failure.native_error?r->graphics->first_failure.native_error:EIO;
  out->cleanup_error=texture->retirement_error;
  return EBUSY;
 }
 struct ssx3_native_image_call q={.operation=SSX3_IMAGE_RELEASE,.texture_slot=&texture->image,.status=SSX3_VK_NOT_READY};
 ssx3_native_graphics_outcome service=ssx3_startup_native_graphics_image_call(r->graphics->producer,&q);
 int service_failure=service.cleanup_error||(service.code!=SSX3_NATIVE_GRAPHICS_OK&&service.code!=SSX3_NATIVE_GRAPHICS_BUSY);
 int image_failure=q.status!=SSX3_VK_OK&&q.status!=SSX3_VK_BUSY&&q.status!=SSX3_VK_NOT_READY;
 if(service_failure||image_failure){
  if(!r->graphics->failed){r->graphics->failed=1;r->graphics->first_failure=service;r->graphics->first_image_failure=q.native_error;}
  ssx3_renderer_native_fail(r);
  if(!texture->retirement_error)texture->retirement_error=service.cleanup_error?service.cleanup_error:service.native_error?service.native_error:EIO;
 }
 if(q.status==SSX3_VK_OK)out->completed=1;
 out->cleanup_error=texture->retirement_error;
 if(out->completed)return out->cleanup_error;
 return service.native_error?service.native_error:q.status==SSX3_VK_BUSY?EBUSY:q.status==SSX3_VK_NOT_READY?EAGAIN:EIO;
}
int ssx3_renderer_texture_remove_continue(struct ssx3_renderer *r,unsigned id,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!r||!r->graphics||!r->graphics->producer||id>=2048)return EINVAL;
 if(!ssx3_renderer_is_source(r))return EPERM;
 struct ssx3_texture_table *table=&r->textures;struct ssx3_game_texture *selected=table->entry[id];
 if(!selected)return ENODATA;out->cleanup_error=selected->retirement_error;
 struct ssx3_game_texture **link=&r->textures.retired;
 while(*link){struct ssx3_game_texture *texture=*link;
  if(texture->command_readers){link=&texture->retired_next;continue;}
  struct ssx3_sound_cancel_outcome child={0};int e=texture_release_continue(r,texture,&child);
  if(child.cleanup_error&&!selected->retirement_error)selected->retirement_error=child.cleanup_error;
  out->cleanup_error=selected->retirement_error;
  if(!child.completed)return e?e:EBUSY;
  *link=texture->retired_next;free((void *)texture->sample.pixels);free(texture);
 }
 struct ssx3_game_texture *texture=selected;
 if(texture->queued_readers||(texture->movie_image&&texture->command_readers))return EBUSY;
 if(texture->command_readers){texture->retirement_error=0;texture->retired_next=table->retired;table->retired=texture;}
 else{struct ssx3_sound_cancel_outcome child={0};int e=texture_release_continue(r,texture,&child);
  if(child.cleanup_error&&!out->cleanup_error)out->cleanup_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;
  free((void *)texture->sample.pixels);free(texture);
 }
 table->entry[id]=NULL;
 if(id<1536)--table->static_count;
 else{struct ssx3_texture_free_node *node=&table->dynamic_nodes[id-1536];node->next=table->free_head;node->available=1;table->free_head=node;--table->dynamic_count;}
 table->cleanup_snapshot[id]=0;out->completed=1;return out->cleanup_error;
}
struct remove_texture_typed_call {struct ssx3_renderer *renderer;unsigned id,executed;int error;struct ssx3_sound_cancel_outcome outcome;};
static void remove_texture_typed_on_source(void *argument)
{
 struct remove_texture_typed_call *call=argument;call->executed=1;
 call->error=ssx3_renderer_texture_remove_continue(call->renderer,call->id,&call->outcome);
}
int ssx3_renderer_texture_remove_on_source_continue(struct ssx3_renderer *renderer,unsigned id,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!renderer)return EINVAL;
 struct remove_texture_typed_call call={.renderer=renderer,.id=id};int native=0;
 int returned=ssx3_renderer_source_call(renderer,remove_texture_typed_on_source,&call,&native);*out=call.outcome;
 if(!returned&&!out->cleanup_error)out->cleanup_error=native?native:EIO;
 if(out->completed)return out->cleanup_error;
 return !returned?(native?native:EIO):call.executed?(call.error?call.error:EBUSY):EIO;
}
struct remove_texture_call {struct ssx3_renderer *renderer;unsigned id;int result;};
static void remove_texture_on_source(void *context)
{
 struct remove_texture_call *c=context;
 c->result=ssx3_renderer_texture_remove(c->renderer,c->id);
}
int ssx3_renderer_texture_remove_on_source(struct ssx3_renderer *r,unsigned id,int *error)
{
 if(!r||!error){if(error)*error=EINVAL;return 0;}
 struct remove_texture_call call={r,id,0};
 if(!ssx3_renderer_source_call(r,remove_texture_on_source,&call,error))return 0;
 if(!call.result){*error=r->native_error?r->native_error:EBUSY;return 0;}
 *error=0;return 1;
}
int ssx3_renderer_texture_retain_reader(struct ssx3_renderer *r,int32_t id,
 struct ssx3_game_texture **out)
{
 if(!r||!out||*out||id==2048)return 0;
 if(id>2048)id=0;
 if(id<0||!r->textures.entry[id])return 1;
 struct ssx3_game_texture *texture=r->textures.entry[id];
 if(texture->queued_readers==SIZE_MAX)return 0;
 ++texture->queued_readers;*out=texture;return 1;
}
void ssx3_renderer_texture_release_reader(struct ssx3_game_texture **slot)
{
 if(!slot||!*slot)return;
 --(*slot)->queued_readers;*slot=NULL;
}
int ssx3_renderer_texture_cleanup_snapshot(struct ssx3_renderer *r)
{
 r->current_draw_state->texture_id[0]=-1;
 for(unsigned i=0;i<2048;i++)if(r->textures.cleanup_snapshot[i])
  if(!ssx3_renderer_texture_remove(r,i))return 0;
 return 1;
}
int ssx3_renderer_texture_table_close(struct ssx3_renderer *r)
{
 if(!ssx3_renderer_texture_reap_retired(r))return 0;
 for(unsigned i=0;i<2048;i++)if(r->textures.entry[i])
  if(!ssx3_renderer_texture_remove(r,i))return 0;
 return ssx3_renderer_texture_reap_retired(r)&&!r->textures.retired;
}
int ssx3_renderer_clear_bindings(struct ssx3_renderer *r)
{
 if(!r||!r->graphics||!ssx3_renderer_is_source(r))return 0;
 if(!ssx3_renderer_grid_unbind(r))return 0;
 struct ssx3_graphics *g=r->graphics;
 /* Retire any real retained leases from an interrupted native binding
  * operation first. A failed release keeps its actual owner slot. */
 struct ssx3_native_texture **pending[]={&g->pending_texture,&g->retired_texture};
 for(unsigned i=0;i<2;i++)if(*pending[i]){
  struct ssx3_native_image_call q={.operation=SSX3_IMAGE_RELEASE,.texture_slot=pending[i]};
  if(!texture_call(r,&q))return 0;
 }
 if(!ssx3_graphics_clear_texture_bindings(g))return 0;
 for(unsigned stage=0;stage<4;stage++)r->current.texture_id[stage]=-1;
 return 1;
}
int ssx3_renderer_texture_selector_present(const struct ssx3_renderer *r,int32_t id)
{
 if(id<0)return 1;if(id>=2048)return 0;
 if(r->textures.entry[id])return 1;
 return id>=1536&&r->textures.dynamic_nodes[id-1536].available;
}

/* Decoded levels stay borrowed until Source has copied them to staging.
 * The optional publication slot commits in the same Source operation as the
 * image, so a later failed rendezvous cannot orphan its real texture ID. */
struct packed_source_call {
 struct ssx3_renderer *renderer;
 struct ssx3_decoded_image *image;
 int32_t desired,*result_id,*publication;
 enum ssx3_texture_source_mode mode;
 enum ssx3_image_decode_result decoded;
 struct ssx3_texture_load_outcome *outcome;
 int result;
};
static void load_packed_on_source(void *context)
{
 struct packed_source_call *c=context;
 if(c->mode!=SSX3_TEXTURE_SOURCE_OWNED){
  if(c->outcome)*c->outcome=(struct ssx3_texture_load_outcome){.decode=SSX3_IMAGE_DECODE_ARGUMENT,.native_status=SSX3_VK_PROFILE};
  ssx3_renderer_native_fail(c->renderer);return;
 }
 if(c->decoded!=SSX3_IMAGE_DECODED){
  if(c->outcome)*c->outcome=(struct ssx3_texture_load_outcome){.decode=c->decoded};
  ssx3_renderer_native_fail(c->renderer);return;
 }
 /* Original owned YUY2 backing is unresolved; retain the existing refusal. */
 if(c->image->kind==SSX3_GAME_TEXTURE_YUY2){
  if(c->outcome)*c->outcome=(struct ssx3_texture_load_outcome){.decode=SSX3_IMAGE_DECODE_FORMAT,.native_status=SSX3_VK_PROFILE};
  ssx3_renderer_native_fail(c->renderer);return;
 }
 c->result=texture_load_decoded_source(c->renderer,c->desired,c->mode,c->image,c->result_id,c->outcome);
 if(c->publication&&(c->result||*c->result_id>=0))*c->publication=*c->result_id;
}
static int texture_load_packed(struct ssx3_renderer *renderer,int32_t desired,
 enum ssx3_texture_source_mode mode,const void *bytes,size_t size,int32_t *result_id,
 int32_t *publication,struct ssx3_texture_load_outcome *outcome,
 const char *group,const char *slot,const char *digest,char pixels[65])
{
 if(pixels)pixels[0]=0;
 if(!renderer||!result_id)return 0;*result_id=-1;
 struct ssx3_decoded_image image={0};
 enum ssx3_image_decode_result decoded=mode==SSX3_TEXTURE_SOURCE_OWNED?
  ssx3_native_texture_decode(&image,bytes,size):SSX3_IMAGE_DECODE_ARGUMENT;
 if(outcome)*outcome=(struct ssx3_texture_load_outcome){.decode=decoded};
 if(digest&&decoded==SSX3_IMAGE_DECODED&&image.level_count==1&&image.kind!=SSX3_GAME_TEXTURE_YUY2){
  unsigned factor;
  unsigned char *rgba=ssx3_host_remix_png(group,slot,digest,image.width,image.height,&factor);
  if(rgba){
   uint32_t w=image.width*factor,h=image.height*factor;
   if(pixels)ssx3_host_remix_digest(rgba,(size_t)w*h*4,pixels);
   free((void *)image.levels[0].rgba);
   image.levels[0]=(struct ssx3_vk_image_level){.rgba=rgba,.width=w,.height=h,.bytes=(size_t)w*h*4,.row_stride=(size_t)w*4};
  }
 }
 struct packed_source_call call={.renderer=renderer,.image=&image,.desired=desired,
  .result_id=result_id,.publication=publication,.mode=mode,.decoded=decoded,.outcome=outcome};
 int error=0,joined=ssx3_renderer_source_call(renderer,load_packed_on_source,&call,&error);
 /* Upload copied all accepted levels before Source returned. A transferred
  * sample belongs to its real image even when that upload or wait failed. */
 ssx3_native_decoded_image_close(&image);
 if(!joined){
  if(outcome&&!outcome->service.code){outcome->service.code=SSX3_NATIVE_GRAPHICS_NATIVE;
   outcome->service.native_error=error?error:EIO;}
  return 0;
 }
 return call.result;
}
int ssx3_renderer_texture_load_packed(struct ssx3_renderer *renderer,int32_t desired,
 enum ssx3_texture_source_mode mode,const void *bytes,size_t size,int32_t *result_id,
 struct ssx3_texture_load_outcome *outcome)
{return texture_load_packed(renderer,desired,mode,bytes,size,result_id,NULL,outcome,NULL,NULL,NULL,NULL);}
int ssx3_renderer_texture_load_art(struct ssx3_renderer *renderer,int32_t desired,
 const void *bytes,size_t size,int32_t *result_id,struct ssx3_texture_load_outcome *outcome,
 const char *group,const char *slot,const char *digest,char pixels[65])
{
 return texture_load_packed(renderer,desired,SSX3_TEXTURE_SOURCE_OWNED,bytes,size,result_id,NULL,outcome,group,slot,digest,pixels);
}
int ssx3_renderer_texture_load_packed_publish(struct ssx3_renderer *renderer,int32_t desired,
 enum ssx3_texture_source_mode mode,const void *bytes,size_t size,int32_t *result_id,
 int32_t *publication,struct ssx3_texture_load_outcome *outcome)
{
 if(!publication)return 0;
 return texture_load_packed(renderer,desired,mode,bytes,size,result_id,publication,outcome,NULL,NULL,NULL,NULL);
}
static void reset_marks_on_source(void *context)
{texture_marks_reset_source(context);}
static void snapshot_marks_on_source(void *context)
{texture_marks_snapshot_source(context);}
int ssx3_renderer_texture_marks_reset(struct ssx3_renderer *renderer)
{
 int error=0;if(!ssx3_renderer_source_call(renderer,reset_marks_on_source,renderer,&error))
  return error?error:EIO;return 0;
}
int ssx3_renderer_texture_marks_snapshot(struct ssx3_renderer *renderer)
{
 int error=0;if(!ssx3_renderer_source_call(renderer,snapshot_marks_on_source,renderer,&error))
  return error?error:EIO;return 0;
}

struct rgba_source_call {
 struct ssx3_renderer *renderer;int32_t desired;
 uint32_t width,height,levels;enum ssx3_game_texture_kind kind;VkImageUsageFlags usage;
 const struct ssx3_vk_image_level *pixels;
 int32_t *result_id;struct ssx3_texture_load_outcome *outcome;int result;
};
static void create_rgba_on_source(void *context)
{
 struct rgba_source_call *call=context;
 call->result=texture_create_rgba_source(call->renderer,call->desired,call->width,
  call->height,call->levels,call->kind,call->usage,call->pixels,call->result_id,call->outcome);
}
int ssx3_renderer_texture_create_rgba(struct ssx3_renderer *renderer,int32_t desired,
 uint32_t width,uint32_t height,uint32_t levels,enum ssx3_game_texture_kind kind,VkImageUsageFlags usage,
 const struct ssx3_vk_image_level *pixels,int32_t *result_id,struct ssx3_texture_load_outcome *outcome)
{
 if(!renderer||!result_id)return 0;
 if(ssx3_renderer_is_source(renderer))
  return texture_create_rgba_source(renderer,desired,width,height,levels,kind,usage,pixels,result_id,outcome);
 *result_id=-1;if(outcome)*outcome=(struct ssx3_texture_load_outcome){0};
 struct rgba_source_call call={renderer,desired,width,height,levels,kind,usage,pixels,result_id,outcome,0};
 int error=0;
 if(!ssx3_renderer_source_call(renderer,create_rgba_on_source,&call,&error)){
  if(outcome&&!outcome->service.code){outcome->service.code=SSX3_NATIVE_GRAPHICS_NATIVE;
   outcome->service.native_error=error?error:EIO;}
  return 0;
 }
 return call.result;
}
