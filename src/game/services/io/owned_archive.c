#include "services/io/owned_archive.h"
#include "services/io/scene_backing.h"
#include <errno.h>
#include <stdint.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

struct archive_node {
 struct ssx3_native_archive_node view;
 struct archive_node *allocated_next,*work_next;
 struct ssx3_native_archive_member *members;
};
struct ssx3_native_owned_archive {
 unsigned char *backing;
 struct ssx3_scene_backing *borrowed_backing;
 struct archive_node *root,*allocated;
 _Atomic size_t references;
};
static uint32_t big_endian(const unsigned char *p,unsigned width)
{
 uint32_t value=0;
 for(unsigned i=0;i<width;i++)value=(value<<8)|p[i];
 return value;
}
struct directory {
 size_t first,end;
 unsigned offset_width,size_width;
};
/* Return zero for an actual leaf, one for a collection, or negative errno.
 * 176EE0 recognizes the directory extent, not the archive's payload size.
 * 177010 enumerates through that extent instead of trusting the header's
 * nominal member count. Its optional eight-byte footer is outside entries. */
static int directory_info(const unsigned char *p,size_t bytes,struct directory *d)
{
 if(bytes<2)return 0;
 if(p[0]==0xc0&&p[1]==0xfb){
  if(bytes<6)return -EINVAL;
  *d=(struct directory){6,(size_t)big_endian(p+2,2)+4u,3,3};
 }else{
  if(bytes<4||memcmp(p,"BIG",3))return 0;
  if(bytes<16)return -EINVAL;
  unsigned width;
  if(p[3]=='F')width=4;
  else if(p[3]>='0'&&p[3]<=0x7f){
   width=(unsigned)(p[3]-'0');if(width>4)width=4;
  }else return -ENOTSUP;
  *d=(struct directory){16,big_endian(p+12,4),4,width};
  /* A recognized BIG header with zero directory extent is a leaf in
   * F3D40/F3C50 because 176EE0 returns zero. */
  if(!d->end)return 0;
 }
 if(d->end<d->first||d->end>bytes)return -EINVAL;
 if(d->end>=8){
  const unsigned char *footer=p+d->end-8;
  if(((footer[0]>='A'&&footer[0]<='Z')||(footer[0]>='a'&&footer[0]<='z'))&&
     footer[1]>='0'&&footer[1]<='9'&&footer[2]>='0'&&footer[2]<='9'&&
     footer[3]>='0'&&footer[3]<='9')d->end-=8;
 }
 return d->end<d->first?-EINVAL:1;
}
static struct archive_node *node_new(struct ssx3_native_owned_archive *owner,
 const unsigned char *bytes,size_t size)
{
 struct archive_node *n=calloc(1,sizeof *n);
 if(!n)return NULL;
 n->view.bytes=bytes;n->view.size=size;
 n->allocated_next=owner->allocated;owner->allocated=n;return n;
}
static void destroy(struct ssx3_native_owned_archive *owner)
{
 struct archive_node *n=owner->allocated;
 while(n){struct archive_node *next=n->allocated_next;free(n->members);free(n);n=next;}
 free(owner->backing);ssx3_scene_backing_release(&owner->borrowed_backing);free(owner);
}
static int parse_node(struct ssx3_native_owned_archive *owner,struct archive_node *node,
 struct archive_node **work)
{
 struct directory d;
 int format=directory_info(node->view.bytes,node->view.size,&d);
 if(format<=0)return -format;
 const unsigned char *p=node->view.bytes;
 size_t at=d.first,count=0;
 unsigned fields=d.offset_width+d.size_width;
 while(at<d.end){
  if(d.end-at<(size_t)fields+1u)return EINVAL;
  uint32_t offset=big_endian(p+at,d.offset_width);
  uint32_t size=big_endian(p+at+d.offset_width,d.size_width);
  if(offset>node->view.size||size>node->view.size-offset)return EINVAL;
  at+=fields;
  const unsigned char *nul=memchr(p+at,0,d.end-at);
  if(!nul)return EINVAL;
  at=(size_t)(nul-p)+1u;++count;
 }
 if(count>SIZE_MAX/sizeof *node->members)return EOVERFLOW;
 if(count){node->members=calloc(count,sizeof *node->members);if(!node->members)return ENOMEM;}
 node->view.members=node->members;node->view.count=count;node->view.collection=1;
 at=d.first;
 for(size_t i=0;i<count;i++){
  uint32_t offset=big_endian(p+at,d.offset_width);
  uint32_t size=big_endian(p+at+d.offset_width,d.size_width);
  at+=fields;const char *name=(const char *)p+at;at+=strlen(name)+1u;
  struct directory child_directory;
  int child_format=directory_info(p+offset,size,&child_directory);
  if(child_format<0)return -child_format;
  /* A collection cannot own itself through a serialized alias. Proper
   * nested extents strictly shrink, so an iterative work list terminates
   * without using the native call stack for untrusted nesting depth. */
  if(child_format&&size>=node->view.size)return ELOOP;
  struct archive_node *child=node_new(owner,p+offset,size);
  if(!child)return ENOMEM;
  node->members[i]=(struct ssx3_native_archive_member){name,&child->view};
  if(child_format){child->work_next=*work;*work=child;}
 }
 return 0;
}
static int index_buffer(struct ssx3_native_owned_archive **out,
 const unsigned char *input,size_t bytes)
{
 struct ssx3_native_owned_archive *owner=calloc(1,sizeof *owner);
 if(!owner)return ENOMEM;
 owner->root=node_new(owner,input,bytes);
 if(!owner->root){destroy(owner);return ENOMEM;}
 struct archive_node *work=owner->root;
 while(work){
  struct archive_node *node=work;work=node->work_next;node->work_next=NULL;
  int error=parse_node(owner,node,&work);
  if(error){destroy(owner);return error;}
 }
 atomic_init(&owner->references,1);*out=owner;
 return 0;
}
int ssx3_native_owned_archive_open(struct ssx3_native_owned_archive **out,
 unsigned char **input,size_t bytes)
{
 if(!out||*out||!input||!*input)return EINVAL;
 int error=index_buffer(out,*input,bytes);
 if(error)return error;
 (*out)->backing=*input;*input=NULL;return 0;
}
int ssx3_native_owned_archive_open_backing(struct ssx3_native_owned_archive **out,
 struct ssx3_scene_backing *backing,size_t offset,size_t bytes)
{
 if(!out||*out||!backing)return EINVAL;
 size_t size=ssx3_scene_backing_size(backing);
 if(offset>size||bytes>size-offset)return ERANGE;
 if(!ssx3_scene_backing_retain(backing))return EOVERFLOW;
 int error=index_buffer(out,(const unsigned char *)ssx3_scene_backing_data(backing)+offset,bytes);
 if(error){ssx3_scene_backing_release(&backing);return error;}
 (*out)->borrowed_backing=backing;return 0;
}
const struct ssx3_native_archive_node *ssx3_native_owned_archive_root(
 const struct ssx3_native_owned_archive *owner)
{return &owner->root->view;}
int ssx3_native_owned_archive_retain(struct ssx3_native_owned_archive *owner)
{
 if(!owner)return EINVAL;
 size_t old=atomic_load_explicit(&owner->references,memory_order_relaxed);
 do{
  if(old==SIZE_MAX)return EOVERFLOW;
 }while(!atomic_compare_exchange_weak_explicit(&owner->references,&old,old+1,
           memory_order_relaxed,memory_order_relaxed));
 return 0;
}
void ssx3_native_owned_archive_release(struct ssx3_native_owned_archive **slot)
{
 if(!slot||!*slot)return;
 struct ssx3_native_owned_archive *owner=*slot;*slot=NULL;
 if(atomic_fetch_sub_explicit(&owner->references,1,memory_order_acq_rel)==1)destroy(owner);
}
