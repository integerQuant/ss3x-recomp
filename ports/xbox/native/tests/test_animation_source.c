/* Continue the existing real-XISO character fixture after its actors stop.
 * This checks the animation source, not a constructed gameplay Player. */
#include "native_player_manager_animation.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int file_job(struct ssx3_native_file_channel *files,struct ssx3_native_file_request *q)
{
 if(!ssx3_native_file_submit(files,q))return q->result.native_error?q->result.native_error:EIO;
 int error=0,waited=ssx3_native_file_wait(files,q,&error);
 if(!ssx3_native_file_retire(files,q))abort();
 return waited&&q->result.status==SSX3_NATIVE_FILE_OK&&!q->result.native_error?0:
  (error?error:(q->result.native_error?q->result.native_error:EIO));
}
/* Resolve the real process selector and sample its actual decoded channels
 * through the same bank consumer used by animation pose publication. */
static int sample_registered(struct ssx3_animation_runtime *runtime,size_t *names,unsigned *sampled)
{
 int error=ssx3_animation_registry_enter(runtime->registry);if(error)return error;
 const struct ssx3_animation_bank *bank=runtime->registry->bank[0];
 *names=0;*sampled=0;unsigned backward=0;
 if(!bank){error=ENODATA;goto done;}
 for(unsigned i=0;i<SSX3_ANIMATION_NAME_COUNT;i++){
  uint32_t selector=runtime->mapping->selector[i];
  if((selector&255u)!=0)continue;
  size_t clip_index=selector>>8;
  if(clip_index>=bank->clip_count||bank->clips[clip_index].name_id!=runtime->mapping->name_hash[i]){error=EIO;goto done;}
  ++*names;
  const struct ssx3_animation_clip *clip=&bank->clips[clip_index];
  if(!clip->group_count||!clip->frame_count||!clip->segments_per_group||clip->frames_per_segment<2)continue;
  if(clip->first_segment>=bank->segment_count){error=EIO;goto done;}
  const struct ssx3_animation_segment *segment=&bank->segments[clip->first_segment].keys;
  /* -1.875 source frames truncate to -1 in segment zero. Quantized byte/word
   * channels therefore read a real preceding key after the file has retired;
   * half-rate channels would still use key zero and would miss this regression. */
  if(!backward&&clip->frames_per_segment>2)for(size_t k=0;k<segment->component_count;k++){
   unsigned kind=segment->components[k].kind;
   if(kind!=6&&kind!=8)continue;
   float value=0.0f;size_t written=0;
   if(!ssx3_animation_bank_sample(bank,clip_index,0,k,1,-0x1p-4f,&value,&written)||
      written!=1||!isfinite(value)){error=EIO;goto done;}
   backward=1;break;
  }
  if(*sampled)continue;
  size_t count=segment->component_count;
  if(!count)continue;if(count>16)count=16;
  float values[16];size_t written=0;
  if(!ssx3_animation_bank_sample(bank,clip_index,0,0,count,0.0f,values,&written)||written!=count){error=EIO;goto done;}
  for(size_t k=0;k<written;k++)if(!isfinite(values[k])){error=EIO;goto done;}
  *sampled=i+1;
 }
 if(!*names||!*sampled||!backward)error=ENODATA;
done:
 {int left=ssx3_animation_registry_leave(runtime->registry);if(!error)error=left;}
 return error;
}
int ssx3_test_gameplay_animation_source(struct ssx3_animation_runtime *runtime,
 struct ssx3_native_file_channel *files,const int *priority)
{
 struct ssx3_player_animation_source source={0};struct ssx3_native_file *child=NULL;
 int error=0;const char *stage="source construction";
 size_t names=0;unsigned sampled=0;
 if(!runtime||!runtime->registry||!runtime->mapping||runtime->registry->bank[0])return EINVAL;
 error=ssx3_player_animation_source_construct(&source,runtime);if(error)goto done;
 unsigned borrows=runtime->registry->source_owners;
 if(ssx3_player_animation_source_construct(&source,runtime)!=EBUSY||runtime->registry->source_owners!=borrows){error=EIO;goto done;}
 stage="unpublished-source registry lifetime";
 if(ssx3_animation_runtime_close_registry(runtime)!=SSX3_ANIMATION_RUNTIME_BUSY||
    ssx3_animation_runtime_close_mapping(runtime)!=SSX3_ANIMATION_RUNTIME_BUSY||
    runtime->front_end.mapping!=runtime->mapping||runtime->front_end.registry!=runtime->registry){error=EIO;goto done;}
 stage="real missing member and owned archive";
 enum ssx3_animation_runtime_result result=ssx3_animation_source_load(&source.owner,files,priority,
  "data/char/anm.big|data/char/__missing_native_animation_fixture.afl");
 if(result!=SSX3_ANIMATION_RUNTIME_FILE||source.owner.native_error!=ENOENT||
    !source.owner.archive||source.owner.bank||runtime->registry->bank[0]){error=EIO;goto done;}
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_OPEN,.priority=100,
  .input.open={"data/char/anm.big|data/char/basic.afl"}};
 error=file_job(files,&q);child=q.result.file;if(error)goto done;
 stage="real busy provider retirement";
 struct ssx3_native_file_provider *archive=source.owner.archive;
 if(ssx3_player_animation_source_close(&source,files)!=SSX3_ANIMATION_RUNTIME_FILE||
    source.owner.native_error!=ENOTSUP||source.owner.archive!=archive||
    source.owner.registry!=runtime->registry){error=EIO;goto done;}
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_CLOSE,.priority=100,.input.close={child}};
 error=file_job(files,&q);if(!q.input.close.file)child=NULL;if(error)goto done;
 if(ssx3_player_animation_source_close(&source,files)!=SSX3_ANIMATION_RUNTIME_OK){error=EIO;goto done;}
 stage="actual gameplay bank and name consumer";
 error=ssx3_player_animation_source_construct(&source,runtime);if(error)goto done;
 result=ssx3_player_animation_source_load(&source,files,priority);
 if(result!=SSX3_ANIMATION_RUNTIME_OK){error=source.owner.native_error?source.owner.native_error:EIO;goto done;}
 if(source.owner.archive||source.owner.file.file||!source.owner.bank_published||
    source.owner.bank!=runtime->registry->bank[0]){error=EIO;goto done;}
 error=sample_registered(runtime,&names,&sampled);if(error)goto done;
 stage="bank removal preserves still-bound source";
 if(ssx3_player_animation_source_unload(&source,files)!=SSX3_ANIMATION_RUNTIME_OK||
    runtime->registry->bank[0]||runtime->mapping->selector[sampled-1]!=255u||
    ssx3_animation_runtime_close_registry(runtime)!=SSX3_ANIMATION_RUNTIME_BUSY||
    runtime->registry->source_owners!=borrows){error=EIO;goto done;}
 if(ssx3_player_animation_source_close(&source,files)!=SSX3_ANIMATION_RUNTIME_OK){error=EIO;goto done;}
 stage="frontend bank reuse after gameplay retirement";
 if(ssx3_animation_runtime_load_front_end(runtime,files,priority)!=SSX3_ANIMATION_RUNTIME_OK){error=runtime->native_error?runtime->native_error:EIO;goto done;}
 size_t frontend_names=0;unsigned frontend_sample=0;
 error=sample_registered(runtime,&frontend_names,&frontend_sample);if(error)goto done;
 if(ssx3_animation_runtime_unload_front_end(runtime,files)!=SSX3_ANIMATION_RUNTIME_OK||
    ssx3_animation_runtime_cleanup_archive(runtime,files)!=SSX3_ANIMATION_RUNTIME_OK){error=EIO;goto done;}
 if(runtime->registry->source_owners!=1){error=EIO;goto done;}
 printf("ANIMATION_SOURCE_PASS actual_basic_afl names=%zu sampled_name=%u frontend_reuse_names=%zu negative_key_after_file_retirement missing_member_errno busy_provider_retained source_borrow_lifetime repeated_construct_refusal registry_reuse\n",names,sampled-1,frontend_names);
done:
 if(error)fprintf(stderr,"animation source fixture: stage=%s error=%d source_error=%d file=%d archive=%d\n",
  stage,error,source.owner.native_error,source.owner.file.result.status,source.owner.archive_result.status);
 if(child){struct ssx3_native_file_request close={.job=SSX3_NATIVE_FILE_CLOSE,.priority=100,.input.close={child}};
  if(file_job(files,&close)||close.input.close.file)abort();}
 if(ssx3_player_animation_source_close(&source,files)!=SSX3_ANIMATION_RUNTIME_OK){fputs("animation source fixture retained owner\n",stderr);abort();}
 return error;
}
