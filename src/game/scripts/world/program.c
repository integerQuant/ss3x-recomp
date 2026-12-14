#include "scripts/world/program.h"
#include "grid/resources/metadata.h"
#include "grid/resources/metadata_parent.h"
#include "scripts/world/mission_asset.h"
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

struct ssx3_wscript_program_identity {const void *key;struct ssx3_grid_metadata *owner;size_t references;unsigned published;unsigned char *storage;struct ssx3_wscript_program_identity *anchor;};
struct ssx3_wscript_program_entry {
 struct ssx3_grid_metadata *owner;const unsigned char *source;
 struct ssx3_wscript_program program;struct ssx3_wscript_program_entry *next;int catalog_owned;
 unsigned char *source_owned;struct ssx3_wscript_program_file_source file_source;const void *import_owner;unsigned imported;struct ssx3_wscript_program_catalog *catalog;const void *identity;struct ssx3_wscript_program_identity *identity_group,*identity_anchor;
};
const void *ssx3_wscript_program_source_identity(const struct ssx3_wscript_program *p)
{if(!p)return NULL;return p->catalog_owner?(p->catalog_owner->identity_group?p->catalog_owner->identity_group->key:p->catalog_owner->identity?p->catalog_owner->identity:(const void *)p->catalog_owner->source):(const void *)p;}
static void identity_release(struct ssx3_wscript_program_identity *group)
{
 while(group&&!--group->references){struct ssx3_wscript_program_identity *anchor=group->anchor;if(group->owner)ssx3_grid_metadata_script_release(group->owner);free(group->storage);free(group);group=anchor;}
}
static void retire_entry(struct ssx3_wscript_program_entry *e)
{
 if(!e||e->catalog_owned||e->program.references)return;
 ssx3_wscript_program_close(&e->program);
 if(e->owner)ssx3_grid_metadata_script_release(e->owner);
 if(e->identity_group)identity_release(e->identity_group);if(e->identity_anchor)identity_release(e->identity_anchor);
 free(e->source_owned);free(e);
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
static void file_put32(unsigned char *p,uint32_t value)
{p[0]=(unsigned char)value;p[1]=(unsigned char)(value>>8);p[2]=(unsigned char)(value>>16);p[3]=(unsigned char)(value>>24);}
static int file_source(const struct ssx3_wscript_program_entry *entry,struct ssx3_wscript_program_file_source *source)
{
 if(!entry||!source)return EINVAL;
 if(entry->imported){*source=entry->file_source;source->active=source->active&&(entry->catalog_owned!=0);return 0;}
 const struct ssx3_grid_metadata *m=entry->owner;
 if(!m||!m->bytes||m->size<16||!entry->source)return ENODATA;
 uintptr_t base=(uintptr_t)m->bytes,at=(uintptr_t)entry->source;if(at<base||at-base>m->size||at-base>UINT32_MAX)return ERANGE;
 *source=(struct ssx3_wscript_program_file_source){u32(m->bytes+12),m->category,(uint32_t)(at-base),(uint32_t)(entry->catalog_owned!=0)};return 0;
}
int ssx3_wscript_program_export(const struct ssx3_wscript_program *program,const struct ssx3_wscript_program_catalog *catalog,const struct ssx3_grid_metadata_parent *metadata,struct ssx3_wscript_program_file_source *source,void **bytes,size_t *length)
{
 if(!program||!source||!bytes||!length)return EINVAL;*bytes=NULL;*length=0;
 int e=file_source(program->catalog_owner,source);if(e)return e;
 struct ssx3_wscript_program_entry *entry=program->catalog_owner;unsigned active=0;
 if(source->active&&catalog&&metadata&&metadata->slots&&source->category<metadata->count&&metadata->slots[source->category].state==3&&entry->owner&&entry->owner==metadata->slots[source->category].value)
  for(struct ssx3_wscript_program_entry *p=catalog->entries;p;p=p->next)if(p->owner==entry->owner&&p->source==entry->source){active=ssx3_wscript_program_source_identity(&p->program)==ssx3_wscript_program_source_identity(program);break;}
 source->active=active;
 if(program->instruction_count>(UINT32_MAX-16u)/4u||program->function_count>(UINT32_MAX-16u-4u*program->instruction_count)/16u)return EOVERFLOW;
 size_t table=16+program->instruction_count*4,total=table+program->function_count*16;
 if((program->instruction_count&&!program->instructions)||(program->function_count&&!program->functions))return EINVAL;
 unsigned char *out=malloc(total);if(!out)return ENOMEM;
 file_put32(out,0x004e554c);file_put32(out+4,(uint32_t)table);file_put32(out+8,(uint32_t)total);file_put32(out+12,(uint32_t)total);
 for(size_t i=0;i<program->instruction_count;i++)file_put32(out+16+i*4,program->instructions[i]);
 for(size_t i=0;i<program->function_count;i++){const struct ssx3_wscript_function *f=&program->functions[i];unsigned char *p=out+table+16*i;
  if(f->instruction>program->instruction_count){free(out);return ERANGE;}
  file_put32(p,0u-(uint32_t)(table+16*i));file_put32(p+4,f->instruction);file_put32(p+8,f->register_count);file_put32(p+12,f->local_count);}
 *bytes=out;*length=total;return 0;
}
static int file_source_equal(const struct ssx3_wscript_program_file_source *a,const struct ssx3_wscript_program_file_source *b)
{return a->world_identity==b->world_identity&&a->category==b->category&&a->offset==b->offset;}
static int program_equal(const struct ssx3_wscript_program *a,const struct ssx3_wscript_program *b)
{
 if(a->instruction_count!=b->instruction_count||a->function_count!=b->function_count)return 0;
 if(a->instruction_count&&memcmp(a->instructions,b->instructions,a->instruction_count*4))return 0;
 for(size_t i=0;i<a->function_count;i++){const struct ssx3_wscript_function *x=&a->functions[i],*y=&b->functions[i];if(x->instruction!=y->instruction||x->register_count!=y->register_count||x->local_count!=y->local_count)return 0;}return 1;
}
static int identity_anchor_entry(struct ssx3_wscript_program_entry *entry)
{
 if(entry->identity_group||entry->identity_anchor||!entry->imported||!entry->source_owned||entry->identity!=entry->source_owned)return 0;
 struct ssx3_wscript_program_identity *group=calloc(1,sizeof *group);if(!group)return ENOMEM;
 group->key=entry->identity;group->references=1;group->published=1;group->storage=entry->source_owned;entry->source_owned=NULL;entry->identity_anchor=group;return 0;
}
int ssx3_wscript_program_catalog_import(struct ssx3_wscript_program_catalog *catalog,const struct ssx3_wscript_program_file_source *source,const void *bytes,size_t length,const void *owner,struct ssx3_grid_metadata *current,const struct ssx3_wscript_program **out)
{
 if(!catalog||!source||!bytes||!owner||!out||source->category>=50||source->active>1)return EINVAL;*out=NULL;
 struct ssx3_wscript_program_entry *entry=calloc(1,sizeof *entry);if(!entry)return ENOMEM;
 int e=ssx3_wscript_program_open(&entry->program,bytes,length);if(e){free(entry);return e;}
 if(source->active)for(struct ssx3_wscript_program_entry *p=catalog->entries;p;p=p->next){struct ssx3_wscript_program_file_source key;
  if(current&&p->owner==current&&!file_source(p,&key)&&file_source_equal(&key,source)&&program_equal(&entry->program,&p->program)){
   int anchor_error=identity_anchor_entry(p);if(anchor_error){ssx3_wscript_program_close(&entry->program);free(entry);return anchor_error;}
   if(p->owner&&!ssx3_grid_metadata_script_retain(p->owner)){ssx3_wscript_program_close(&entry->program);free(entry);return EOVERFLOW;}
   struct ssx3_wscript_program_identity *anchor=p->identity_group?p->identity_group:p->identity_anchor;if(anchor&&anchor->anchor)anchor=anchor->anchor;
   if(anchor&&anchor->references==SIZE_MAX){if(p->owner)ssx3_grid_metadata_script_release(p->owner);ssx3_wscript_program_close(&entry->program);free(entry);return EOVERFLOW;}
   if(anchor)++anchor->references;entry->identity_anchor=anchor;entry->owner=p->owner;entry->source=p->source;entry->identity=ssx3_wscript_program_source_identity(&p->program);break;}}
 entry->source_owned=malloc(length);if(!entry->source_owned){ssx3_wscript_program_close(&entry->program);if(entry->owner)ssx3_grid_metadata_script_release(entry->owner);if(entry->identity_anchor)identity_release(entry->identity_anchor);free(entry);return ENOMEM;}
 memcpy(entry->source_owned,bytes,length);if(!entry->source)entry->source=entry->source_owned;if(!entry->identity)entry->identity=entry->source_owned;entry->file_source=*source;entry->import_owner=owner;entry->imported=1;entry->catalog_owned=0;entry->catalog=catalog;entry->program.catalog_owner=entry;
 *out=&entry->program;return 0;
}
static int identity_bind(struct ssx3_wscript_program_identity *group,struct ssx3_wscript_program_entry *p)
{
 if(!p->owner)return 0;const void *key=p->identity?p->identity:(const void *)p->source;
 if(group->owner)return group->key==key?0:EILSEQ;
 struct ssx3_wscript_program_identity *anchor=p->identity_anchor;if(anchor&&anchor->anchor)anchor=anchor->anchor;
 if(anchor&&anchor->references==SIZE_MAX)return EOVERFLOW;if(!ssx3_grid_metadata_script_retain(p->owner))return EOVERFLOW;
 if(anchor)++anchor->references;group->anchor=anchor;group->owner=p->owner;group->key=key;return 0;
}
int ssx3_wscript_program_import_identity(const struct ssx3_wscript_program *program,const struct ssx3_wscript_program *representative,const void *owner)
{
 if(!program||!representative||!owner||!program->catalog_owner||!representative->catalog_owner)return EINVAL;
 struct ssx3_wscript_program_entry *p=program->catalog_owner,*r=representative->catalog_owner;
 if(!p->imported||!r->imported||p->import_owner!=owner||r->import_owner!=owner||p->catalog_owned||r->catalog_owned||p->catalog!=r->catalog)return EINVAL;
 if(!file_source_equal(&p->file_source,&r->file_source)||!program_equal(&p->program,&r->program))return EILSEQ;
 struct ssx3_wscript_program_identity *group=r->identity_group;
 if(!group){group=calloc(1,sizeof *group);if(!group)return ENOMEM;group->key=group;int e=identity_bind(group,r);if(e){free(group);return e;}group->references=1;r->identity_group=group;}
 if(group->published)return EBUSY;if(p->identity_group)return p->identity_group==group?0:EINVAL;
 if(group->references==SIZE_MAX)return EOVERFLOW;int e=identity_bind(group,p);if(e)return e;
 ++group->references;p->identity_group=group;return 0;
}
void ssx3_wscript_program_catalog_release_import(struct ssx3_wscript_program_catalog *catalog,const void *owner)
{
 if(!catalog||!owner)return;struct ssx3_wscript_program_entry **slot=&catalog->entries;
 while(*slot){struct ssx3_wscript_program_entry *p=*slot;if(p->import_owner!=owner){slot=&p->next;continue;}
  p->import_owner=NULL;if(p->owner){slot=&p->next;continue;}*slot=p->next;p->catalog_owned=0;retire_entry(p);}
}

/* Decode the selected real metadata program on first admitted use. Metadata
 * owns source bytes until WScript nodes and interpreter frames retire. */
int ssx3_wscript_program_catalog_get(struct ssx3_wscript_program_catalog *catalog,const struct ssx3_wscript_mission_program_ref *ref,const struct ssx3_wscript_program **out)
{
 if(!catalog||!ref||!out)return EINVAL;
 *out=NULL;if(!ref->data)return 0;
 for(struct ssx3_wscript_program_entry *e=catalog->entries;e;e=e->next)
  if(e->owner==ref->owner&&e->source==ref->data){*out=&e->program;return 0;}
 struct ssx3_wscript_program_entry key_entry={.owner=ref->owner,.source=ref->data};struct ssx3_wscript_program_file_source key;
 if(!file_source(&key_entry,&key))for(struct ssx3_wscript_program_entry *p=catalog->entries;p;p=p->next)if(p->imported&&p->file_source.active&&!p->owner&&file_source_equal(&p->file_source,&key)){
  struct ssx3_wscript_program decoded={0};int e=ssx3_wscript_program_open(&decoded,ref->data,ref->available);if(e)return e;int match=program_equal(&decoded,&p->program);ssx3_wscript_program_close(&decoded);if(!match)continue;
  if(!ssx3_grid_metadata_script_retain(ref->owner))return EOVERFLOW;p->owner=ref->owner;p->source=ref->data;*out=&p->program;return 0;}
 struct ssx3_wscript_program_entry *e=calloc(1,sizeof *e);if(!e)return ENOMEM;
 int error=ssx3_wscript_program_open(&e->program,ref->data,ref->available);
 if(error){free(e);return error;}
 if(ref->owner&&!ssx3_grid_metadata_script_retain(ref->owner)){ssx3_wscript_program_close(&e->program);free(e);return EOVERFLOW;}
 e->owner=ref->owner;e->source=ref->data;e->catalog=catalog;e->catalog_owned=1;e->program.catalog_owner=e;e->next=catalog->entries;catalog->entries=e;*out=&e->program;return 0;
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

void ssx3_wscript_program_import_release(const struct ssx3_wscript_program *program,const void *owner)
{
 if(!program||!program->catalog_owner||!owner)return;struct ssx3_wscript_program_entry *p=program->catalog_owner;
 if(p->import_owner!=owner)return;p->import_owner=NULL;if(p->owner||!p->catalog_owned)return;
 struct ssx3_wscript_program_entry **slot=&p->catalog->entries;while(*slot&&*slot!=p)slot=&(*slot)->next;
 if(*slot==p){*slot=p->next;p->catalog_owned=0;retire_entry(p);}
}

int ssx3_wscript_program_import_admit(const struct ssx3_wscript_program *program,const void *owner)
{
 if(!program||!program->catalog_owner||!owner)return EINVAL;
 const struct ssx3_wscript_program_entry *p=program->catalog_owner;
 return p->import_owner==owner&&p->imported&&!p->catalog_owned&&p->catalog?0:EINVAL;
}
int ssx3_wscript_program_import_publish(const struct ssx3_wscript_program *program,const void *owner)
{
 int e=ssx3_wscript_program_import_admit(program,owner);if(e)return e;
 struct ssx3_wscript_program_entry *p=program->catalog_owner;
 p->next=p->catalog->entries;p->catalog->entries=p;p->catalog_owned=1;if(p->identity_group)p->identity_group->published=1;return 0;
}
