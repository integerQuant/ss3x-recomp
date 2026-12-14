#include "frontend/alternate/catalog.h"
#include "frontend/mountain/map.h"
#include "grid/resources/descriptor.h"
#include <errno.h>
#include <string.h>
/* 1A2A20 uppercases the requested title name once before comparing the
 * 24-byte name in the decoded XDB section. Authored names are ASCII. */
static int same_section(const char *requested,const char *section)
{
 for(size_t i=0;i<24;i++){
  unsigned char a=(unsigned char)requested[i],b=(unsigned char)section[i];
  if(a>='a'&&a<='z')a=(unsigned char)(a-'a'+'A');
  if(a!=b)return 0;if(!a)return 1;
 }
 return 0;
}
int ssx3_alt_frontend_catalog_build(struct ssx3_alt_frontend_catalog *out,const struct ssx3_frontend_map_catalog *title,const struct ssx3_grid_descriptor *descriptor,int *found)
{
 if(!out||!title||!descriptor||!found)return EINVAL;
 struct ssx3_alt_frontend_catalog result={0};*found=0;
 for(size_t j=0;j<descriptor->section_count;j++)if(!memchr(descriptor->sections[j].name,0,24))return EINVAL;
 for(unsigned i=0;i<22;i++){
  if(!memchr(title->course_section[i],0,16))return EINVAL;
  int match=0;for(size_t j=0;j<descriptor->section_count;j++)if(same_section(title->course_section[i],descriptor->sections[j].name)){match=1;break;}
  if(!match)continue;*found=1;
  struct ssx3_alt_frontend_row *row=&result.rows[result.count++];
  memcpy(row->section,title->course_section[i],sizeof row->section);row->course=(int32_t)i;
  row->eligibility=title->course_debug_enabled[i];
  row->enabled=(uint8_t)(row->eligibility==1||(i>=14&&i<=16));result.enabled_count+=row->enabled;
 }
 *out=result;return 0;
}

#include "frontend/startup/owner.h"
#include "services/io/file_channel.h"
static int file_job(struct ssx3_native_file_channel *channel,struct ssx3_native_file_request *request)
{
 if(!ssx3_native_file_submit(channel,request))return request->result.native_error?request->result.native_error:EIO;
 int error=0,waited=ssx3_native_file_wait(channel,request,&error);
 int retired=ssx3_native_file_retire(channel,request);
 if(!waited||!retired||request->result.status!=SSX3_NATIVE_FILE_OK||request->result.native_error)
  return request->result.native_error?request->result.native_error:error?error:EIO;
 return 0;
}
int ssx3_alt_frontend_catalog_file_close(struct ssx3_alt_frontend_catalog_file *owner)
{
 if(!owner)return EINVAL;if(!owner->process)return owner->first_error;
 struct ssx3_native_first_state_process *p=owner->process;
 struct ssx3_native_file *prior=owner->file.file;
 if(!ssx3_ui_file_close(&owner->file,p->files,*p->file_priority)){
  int error=owner->file.result.native_error?owner->file.result.native_error:EIO;
  if(prior&&!owner->file.file&&!owner->first_error)owner->first_error=error;return error;
 }
 if(owner->provider){struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={owner->provider}};
  int error=file_job(p->files,&q);if(!q.input.unmount.provider){owner->provider=NULL;if(error&&!owner->first_error)owner->first_error=error;}if(error)return error;}
 int error=owner->first_error;owner->process=NULL;return error;
}
int ssx3_alt_frontend_catalog_load(struct ssx3_alt_frontend_catalog_file *owner,struct ssx3_native_first_state_process *p,const struct ssx3_frontend_map_catalog *title,struct ssx3_alt_frontend_catalog *out,int *found)
{
 if(!owner||owner->process||owner->provider||owner->file.file||owner->file.bytes||!p||!p->files||!p->file_priority||!title||!out||!found)return EINVAL;
 owner->first_error=0;owner->process=p;*found=0;memset(out,0,sizeof *out);int error=0;
 uint32_t size=0;struct ssx3_native_file_result info={0};
 if(ssx3_native_file_path_info(p->files,NULL,"data/worlds/bam.big",&size,&info)){
  struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,.input.mount={"data/worlds/bam.big",""}};
  error=file_job(p->files,&q);if(q.result.provider)owner->provider=q.result.provider;if(error)goto done;
 }else if(info.status!=SSX3_NATIVE_FILE_NOT_FOUND||info.native_error){error=info.native_error?info.native_error:EIO;goto done;}
 if(!ssx3_ui_raw_file_load(&owner->file,p->files,"|data/worlds/bam.xdb",*p->file_priority)){
  if(owner->file.result.status==SSX3_NATIVE_FILE_NOT_FOUND&&!owner->file.result.native_error)goto done;
  error=owner->file.result.native_error?owner->file.result.native_error:EIO;goto done;
 }
 if(owner->file.read_result.status!=SSX3_NATIVE_FILE_OK||owner->file.read_result.native_error||owner->file.read_result.transferred!=owner->file.size){error=owner->file.read_result.native_error?owner->file.read_result.native_error:EIO;goto done;}
 if(owner->file.size<2||owner->file.bytes[0]!=0||owner->file.bytes[1]!=0x36)goto done;
 struct ssx3_grid_descriptor descriptor={0};
 if(!ssx3_grid_descriptor_decode(&descriptor,owner->file.bytes,owner->file.size)){error=EINVAL;goto done;}
 error=ssx3_alt_frontend_catalog_build(out,title,&descriptor,found);ssx3_grid_descriptor_close(&descriptor);
done:
 if(error&&!owner->first_error)owner->first_error=error;
 {int close_error=ssx3_alt_frontend_catalog_file_close(owner);return error?error:close_error;}
}

/* 6E6E0 uses the authored course ID, with category 4 testing nonzero
 * eligibility (different from 6E5F0's exactly-one menu enable check). */
int ssx3_alt_frontend_catalog_matches(const struct ssx3_alt_frontend_catalog *c,int32_t row,unsigned category)
{
 if(!c||row<0||(size_t)row>=c->count)return 0;int32_t course=c->rows[row].course;
 switch(category){case 0:return course>=0&&course<=4;case 1:return course>=5&&course<=7;
 case 2:return course>=8&&course<=10;case 3:return course>=11&&course<=13;
 case 4:return c->rows[row].eligibility!=0;case 5:case 6:return course>=14&&course<=16;default:return 0;}
}
/* 6E630/6E680 navigate actual enabled rows; no enabled entries decline. */
int ssx3_alt_frontend_catalog_step(const struct ssx3_alt_frontend_catalog *c,int32_t current,int direction,int32_t *out)
{
 if(!c||!out||(direction!=1&&direction!=-1))return EINVAL;
 if(!c->enabled_count){*out=-1;return 0;}
 if(!c->count||c->count>INT32_MAX||current< -1||(current>=0&&(size_t)current>=c->count))return EINVAL;
 int32_t count=(int32_t)c->count,index=current;
 for(size_t i=0;i<c->count;i++){
  index=direction>0?(index+1)%count:(count+index-1)%count;
  if(index<0)return EINVAL;if(c->rows[index].enabled){*out=index;return 0;}
 }
 return EINVAL;
}
/* 6E7B0/6E820 perform their division before scanning. Zero rows are the
 * original integer-division fault, not an invented negative selection. */
int ssx3_alt_frontend_catalog_step_category(const struct ssx3_alt_frontend_catalog *c,int32_t current,unsigned category,int direction,int32_t *out)
{
 if(!c||!out||(direction!=1&&direction!=-1))return EINVAL;
 if(!c->count)return EDOM;if(c->count>INT32_MAX||current< -1||(current>=0&&(size_t)current>=c->count))return EINVAL;
 int32_t count=(int32_t)c->count,index=current;
 for(size_t i=0;i<c->count;i++){
  index=direction>0?(index+1)%count:(count+index-1)%count;
  if(index<0)return EINVAL;if(ssx3_alt_frontend_catalog_matches(c,index,category)){*out=index;return 0;}
 }
 *out=-1;return 0;
}
