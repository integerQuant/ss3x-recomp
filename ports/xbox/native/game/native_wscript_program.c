#include "native_wscript_program.h"
#include "native_grid_metadata.h"
#include "native_wscript_mission_asset.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
int ssx3_wscript_program_open(struct ssx3_wscript_program *out,const void *bytes,size_t available)
{
 if(!out||out->instructions||out->functions||out->instruction_count||out->function_count||!bytes)return EINVAL;
 const unsigned char *p=bytes;if(available<16)return EINVAL;
 if(u32(p)!=UINT32_C(0x004e554c))return ENODATA;
 uint32_t table=u32(p+4),end=u32(p+8),declared=u32(p+12);
 if(table<16||table>end||end>declared||declared>available||(table-16)%4||(end-table)%16)return ERANGE;
 size_t ins=(table-16)/4,functions=(end-table)/16;
 if(ins>SIZE_MAX/sizeof *out->instructions||functions>SIZE_MAX/sizeof *out->functions)return EOVERFLOW;
 if(ins){out->instructions=malloc(ins*sizeof *out->instructions);if(!out->instructions)return ENOMEM;}
 if(functions){out->functions=malloc(functions*sizeof *out->functions);if(!out->functions){free(out->instructions);out->instructions=NULL;return ENOMEM;}}
 out->instruction_count=ins;out->function_count=functions;
 for(size_t i=0;i<ins;i++)out->instructions[i]=u32(p+16+4*i);
 for(size_t i=0;i<functions;i++){
  const unsigned char *f=p+table+16*i;uint32_t back=u32(f),start=u32(f+4);
  /* Source uses row-relative +0 to recover the same LUN base. */
  if(back+(uint32_t)(table+16*i)!=0||start>ins){ssx3_wscript_program_close(out);return ERANGE;}
  out->functions[i]=(struct ssx3_wscript_function){start,u32(f+8),u32(f+12)};
 }
 return 0;
}
void ssx3_wscript_program_close(struct ssx3_wscript_program *out)
{if(!out||out->references)return;free(out->instructions);free(out->functions);memset(out,0,sizeof *out);}

struct ssx3_wscript_program_entry {
 struct ssx3_grid_metadata *owner;const unsigned char *source;
 struct ssx3_wscript_program program;struct ssx3_wscript_program_entry *next;int catalog_owned;
};
const void *ssx3_wscript_program_source_identity(const struct ssx3_wscript_program *p)
{if(!p)return NULL;return p->catalog_owner?(const void *)p->catalog_owner->source:(const void *)p;}
static void retire_entry(struct ssx3_wscript_program_entry *e)
{
 if(!e||e->catalog_owned||e->program.references)return;
 ssx3_wscript_program_close(&e->program);
 if(e->owner)ssx3_grid_metadata_script_release(e->owner);
 free(e);
}
int ssx3_wscript_program_retain(const struct ssx3_wscript_program *p)
{
 if(!p||p->references==SIZE_MAX)return 0;
 ++((struct ssx3_wscript_program *)p)->references;return 1;
}
void ssx3_wscript_program_release(const struct ssx3_wscript_program *p)
{
 if(!p||!p->references)return;
 struct ssx3_wscript_program *m=(struct ssx3_wscript_program *)p;
 --m->references;retire_entry(m->catalog_owner);
}
/* Decode the selected real metadata program on first admitted use. Metadata
 * owns source bytes until WScript nodes and interpreter frames retire. */
int ssx3_wscript_program_catalog_get(struct ssx3_wscript_program_catalog *catalog,const struct ssx3_wscript_mission_program_ref *ref,const struct ssx3_wscript_program **out)
{
 if(!catalog||!ref||!out)return EINVAL;
 *out=NULL;if(!ref->data)return 0;
 for(struct ssx3_wscript_program_entry *e=catalog->entries;e;e=e->next)
  if(e->owner==ref->owner&&e->source==ref->data){*out=&e->program;return 0;}
 struct ssx3_wscript_program_entry *e=calloc(1,sizeof *e);if(!e)return ENOMEM;
 int error=ssx3_wscript_program_open(&e->program,ref->data,ref->available);
 if(error){free(e);return error;}
 if(ref->owner&&!ssx3_grid_metadata_script_retain(ref->owner)){ssx3_wscript_program_close(&e->program);free(e);return EOVERFLOW;}
 e->owner=ref->owner;e->source=ref->data;e->catalog_owned=1;e->program.catalog_owner=e;e->next=catalog->entries;catalog->entries=e;*out=&e->program;return 0;
}
int ssx3_wscript_program_catalog_evict_metadata(struct ssx3_wscript_program_catalog *catalog,struct ssx3_grid_metadata *owner)
{
 if(!catalog||!owner)return EINVAL;
 struct ssx3_wscript_program_entry **slot=&catalog->entries;
 while(*slot){struct ssx3_wscript_program_entry *e=*slot;if(e->owner!=owner){slot=&e->next;continue;}
  *slot=e->next;e->catalog_owned=0;retire_entry(e);}
 return 0;
}
int ssx3_wscript_program_catalog_busy(const struct ssx3_wscript_program_catalog *catalog)
{if(!catalog)return 0;for(const struct ssx3_wscript_program_entry *e=catalog->entries;e;e=e->next)if(e->program.references)return 1;return 0;}
void ssx3_wscript_program_catalog_close(struct ssx3_wscript_program_catalog *catalog)
{
 if(!catalog)return;
 while(catalog->entries){struct ssx3_wscript_program_entry *e=catalog->entries;catalog->entries=e->next;e->catalog_owned=0;retire_entry(e);}
}
