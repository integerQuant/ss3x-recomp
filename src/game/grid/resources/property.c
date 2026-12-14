#include "grid/resources/property.h"
#include "grid/world/world.h"
#include "audio/world/triggers.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static float f32(const unsigned char *p){uint32_t n=u32(p);float f;memcpy(&f,&n,4);return f;}
static int in(size_t offset,size_t count,size_t total){return offset<=total&&count<=total-offset;}
static float mulsub(float a,float b,float c,float d)
{return ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_registers(ssx3_native_pc24_mul_pair_extended(a,b),ssx3_native_pc24_mul_pair_extended(c,d)));}
static void cross(const float a[3],const float b[3],float out[3])
{out[0]=mulsub(a[1],b[2],a[2],b[1]);out[1]=mulsub(a[2],b[0],a[0],b[2]);out[2]=mulsub(a[0],b[1],a[1],b[0]);}
static void shape_bounds_decoded(const struct ssx3_grid_property_shape *shape,float lo[3],float hi[3])
{
 const float *center=shape->center;
 if(shape->kind!=1){float radius=shape->radius;for(unsigned i=0;i<3;i++){
  lo[i]=ssx3_native_original_sub_f32(center[i],radius);hi[i]=ssx3_native_original_add_f32(center[i],radius);}return;}
 /* 11BD8A: axis0 is serialized +20; axis1=normalize(Z cross axis0),
  * axis2=axis0 cross axis1. 1D2C0 and EBCE0 use PC24 stages. */
 float axis[3][3]={{shape->direction[0],shape->direction[1],shape->direction[2]},{0},{0}},z[3]={0,0,1};
 cross(z,axis[0],axis[1]);
 double length=ssx3_native_pc24_mul_pair_extended(axis[1][0],axis[1][0]);
 length=ssx3_native_pc24_add_registers(length,ssx3_native_pc24_mul_pair_extended(axis[1][1],axis[1][1]));
 length=ssx3_native_pc24_add_registers(length,ssx3_native_pc24_mul_pair_extended(axis[1][2],axis[1][2]));
 float len=ssx3_native_original_sqrt_f32(ssx3_native_pc24_store_extended(length));
 float inv=ssx3_native_original_div_f32(1.0f,len);
 for(unsigned i=0;i<3;i++)axis[1][i]=ssx3_native_original_mul_f32(axis[1][i],inv);
 cross(axis[0],axis[1],axis[2]);
 for(unsigned i=0;i<3;i++){
  float a=ssx3_native_original_mul_f32(axis[0][i],shape->extent[0]);
  float b=ssx3_native_original_mul_f32(axis[1][i],shape->extent[1]);
  float c=ssx3_native_original_mul_f32(axis[2][i],shape->extent[2]);
  float sum=ssx3_native_original_add_f32(ssx3_native_original_add_f32(a,b),c);
  lo[i]=ssx3_native_original_sub_f32(center[i],sum);hi[i]=ssx3_native_original_add_f32(center[i],sum);
 }
}
static int shape_decode(struct ssx3_grid_property_shape *s,const unsigned char *p,size_t size)
{
 if(size<4)return EINVAL;uint32_t kind=u32(p);static const size_t sizes[4]={28,48,48,24};
 if(kind>3||size<sizes[kind])return EINVAL;memset(s,0,sizeof *s);s->kind=kind;s->id=u32(p+4);
 for(unsigned i=0;i<3;i++)s->center[i]=f32(p+8+i*4);
 if(kind==1){for(unsigned i=0;i<3;i++){s->extent[i]=f32(p+20+i*4);s->direction[i]=f32(p+32+i*4);}s->radial_falloff=f32(p+44);}
 else {s->radius=f32(p+20);if(kind==0)s->radial_falloff=f32(p+24);
  if(kind==2){for(unsigned i=0;i<3;i++)s->direction[i]=f32(p+24+i*4);s->radial_falloff=f32(p+36);s->angular_threshold=f32(p+40);s->angular_falloff=f32(p+44);}}
 return 0;
}
int ssx3_grid_property_shape_bounds(const void *data,size_t size,float lo[3],float hi[3])
{if(!data||!lo||!hi)return EINVAL;struct ssx3_grid_property_shape s;int e=shape_decode(&s,data,size);if(e)return e;shape_bounds_decoded(&s,lo,hi);return 0;}
static void destroy(void *owner)
{
 struct ssx3_grid_property_record *r=owner;
 if(r->entries)for(size_t i=0;i<r->count;i++)if(r->entries[i].object)ssx3_grid_object_property_release(r->entries[i].object);
 if(r->caches)--r->caches->records;
 for(size_t i=0;i<r->body_count;i++)free(r->bodies[i].attributes);
 free(r->entries);free(r->bodies);free(r->body_offsets);free(r->bytes);free(r);
}
static int body_open(struct ssx3_grid_property_record *r,uint32_t offset,struct ssx3_grid_property_body **out)
{
 for(size_t i=0;i<r->body_count;i++)if(r->body_offsets[i]==offset){*out=&r->bodies[i];return 0;}
 if(!in(offset,8,r->size))return EINVAL;const unsigned char *p=r->bytes+offset;
 uint32_t attrs=u32(p);int32_t count;uint32_t raw=u32(p+4);memcpy(&count,&raw,4);
 if(attrs>(r->size-offset-8)/4||count>4)return EINVAL;
 size_t at=offset+8+(size_t)attrs*4;
 struct ssx3_grid_property_body *b=&r->bodies[r->body_count];b->attribute_count=attrs;b->shape_count=count;
 if(attrs){b->attributes=malloc((size_t)attrs*sizeof *b->attributes);if(!b->attributes)return ENOMEM;
  for(uint32_t i=0;i<attrs;i++)b->attributes[i]=u32(p+8+(size_t)i*4);}
 /* Publish the partially decoded body's owner before any later failure. */
 r->body_offsets[r->body_count++]=offset;
 for(int32_t i=0;i<count;i++){
  if(!in(at,4,r->size))return EINVAL;uint32_t kind=u32(r->bytes+at);
  static const size_t sizes[4]={28,48,48,24};if(kind>3||!in(at,sizes[kind],r->size))return EINVAL;
  int e=shape_decode(&b->shapes[i],r->bytes+at,r->size-at);if(e)return e;at+=sizes[kind];
 }
 *out=b;return 0;
}
static struct ssx3_grid_object *resolve(struct ssx3_grid_world *w,uint32_t selector)
{
 if(selector==UINT32_MAX)return NULL;unsigned category=(uint8_t)selector;size_t index=selector>>8;
 if(category>=w->category_count||!w->categories[category])return NULL;
 struct ssx3_world_resource_collection *c=w->categories[category];
 return c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;
}
static void entry_bounds(struct ssx3_grid_property_entry *e)
{
 for(unsigned j=0;j<3;j++){e->box.minimum[j]=10000.0f;e->box.maximum[j]=-10000.0f;}
 for(int32_t i=0;i<e->body->shape_count;i++){
  float lo[3],hi[3];shape_bounds_decoded(&e->body->shapes[i],lo,hi);
  for(unsigned j=0;j<3;j++){
   if(ssx3_native_original_compare_f32(lo[j],e->box.minimum[j])==SSX3_NUM_LESS)e->box.minimum[j]=lo[j];
   if(ssx3_native_original_compare_f32(hi[j],e->box.maximum[j])==SSX3_NUM_GREATER)e->box.maximum[j]=hi[j];
  }
 }
 for(unsigned j=0;j<3;j++){
  float t=e->object->draw.lighting_subject.transform[12+j];
  e->box.minimum[j]=ssx3_native_original_add_f32(e->box.minimum[j],t);
  e->box.maximum[j]=ssx3_native_original_add_f32(e->box.maximum[j],t);
 }
 e->box.minimum[3]=e->box.maximum[3]=1.0f;
}
int ssx3_grid_property_open(struct ssx3_grid_property_record **out,struct ssx3_grid_world *w,
 struct ssx3_grid_property_caches *caches,const void *data,size_t size)
{
 if(!out||*out||!w||!w->world||!caches||caches->records==SIZE_MAX||(!data&&size)||(data&&!size))return EINVAL;
 struct ssx3_grid_property_record *r=calloc(1,sizeof *r);if(!r)return ENOMEM;
 *out=r;r->lifetime=(struct ssx3_scene_spatial_lifetime){1,destroy,r};r->spatial=w->spatial_owner;r->caches=caches;++caches->records;
 if(data){r->bytes=malloc(size);if(!r->bytes)return ENOMEM;memcpy(r->bytes,data,size);r->size=size;}
 /* 11C440 reports success after a null/nonzero-version body is declined. */
 if(!data||!size||((const unsigned char *)data)[0]){r->ready=1;return 0;}
 if(size<16)return EINVAL;const unsigned char *input=data;int32_t count;uint32_t n=u32(input+12);memcpy(&count,&n,4);
 if(count>0&&(size_t)count>(size-16)/24)return EINVAL;
 r->count=count>0?(size_t)count:0;
 if(r->count){r->entries=calloc(r->count,sizeof *r->entries);r->bodies=calloc(r->count,sizeof *r->bodies);r->body_offsets=calloc(r->count,sizeof *r->body_offsets);
  if(!r->entries||!r->bodies||!r->body_offsets)return ENOMEM;}
 for(size_t i=0;i<r->count;i++){
  const unsigned char *entry=r->bytes+16+i*24;struct ssx3_grid_property_entry *e=&r->entries[i];
  e->record=r;e->key[0]=u32(entry);e->key[1]=u32(entry+4);e->spatial.kind=u32(entry+8);e->spatial.lifetime=&r->lifetime;
  int error=body_open(r,u32(entry+16),&e->body);if(error)return error;
 }
 /* 11C380 relocates every entry and publishes links before spatial insertion. */
 for(size_t i=0;i<r->count;i++){
  const unsigned char *entry=r->bytes+16+i*24;struct ssx3_grid_property_entry *e=&r->entries[i];
  e->object=resolve(w,u32(entry+12));if(!e->object)continue;
  if(!ssx3_grid_object_property_retain(e->object)){e->object=NULL;return EOVERFLOW;}
  if(!ssx3_grid_property_entry_retain(e))return EOVERFLOW;
  struct ssx3_grid_property_entry *old=e->object->property;e->object->property=e;
  if(old)ssx3_grid_property_entry_release(old);
 }
 for(size_t i=0;i<r->count;i++){
  struct ssx3_grid_property_entry *e=&r->entries[i];r->inserted=i+1;
  if(!e->object||e->body->shape_count<=0)continue;
  entry_bounds(e);e->spatial.kind=5;
  if(!ssx3_scene_spatial_insert(r->spatial->roots,&e->spatial,2,&e->box))return ENOMEM;
  e->registered=1;
 }
 r->valid=r->ready=1;return 0;
}
int ssx3_grid_property_entry_retain(struct ssx3_grid_property_entry *e)
{return e&&ssx3_scene_spatial_lifetime_retain(&e->record->lifetime);}
void ssx3_grid_property_entry_release(struct ssx3_grid_property_entry *e)
{if(e)ssx3_scene_spatial_lifetime_release(&e->record->lifetime);}
int ssx3_grid_property_close(struct ssx3_grid_property_record **slot)
{
 if(!slot||!*slot)return EINVAL;struct ssx3_grid_property_record *r=*slot;r->retiring=1;
 for(size_t i=0;r->entries&&i<r->count;i++){
  struct ssx3_grid_property_entry *e=&r->entries[i];
  if(e->registered){if(!e->removal_started){++r->spatial->revision;e->removal_started=1;}
   if(!ssx3_scene_spatial_remove(r->spatial->roots,&e->spatial,2,&e->box))return EBUSY;e->registered=0;}
  for(unsigned c=0;c<2;c++)for(size_t j=0;j<r->caches->count[c];j++)if(r->caches->entries[c][j]==e)r->caches->entries[c][j]=NULL;
 }
 --r->caches->records;r->caches=NULL;
 *slot=NULL;ssx3_scene_spatial_lifetime_release(&r->lifetime);return 0;
}
int ssx3_grid_property_shape_values(const struct ssx3_grid_object *object,uint32_t out[4])
{
 if(!object||!object->property||!object->property->body||!out)return EINVAL;
 memset(out,0,4*sizeof *out);const struct ssx3_grid_property_body *b=object->property->body;
 for(int32_t i=0;i<b->shape_count;i++)out[i]=b->shapes[i].id;return 0;
}
int ssx3_grid_property_cache_append(struct ssx3_grid_property_caches *c,unsigned index,struct ssx3_grid_property_entry *e)
{
 if(!c||index>=2||!e||!e->registered||e->spatial.kind!=5)return EINVAL;
 if(c->count[index]==c->capacity[index]){
  size_t n=c->capacity[index]?c->capacity[index]*2:16;
  if(n<c->capacity[index]||n>SIZE_MAX/sizeof *c->entries[index])return EOVERFLOW;
  void *p=realloc(c->entries[index],n*sizeof *c->entries[index]);if(!p)return ENOMEM;
  c->entries[index]=p;c->capacity[index]=n;
 }
 c->entries[index][c->count[index]++]=e;return 0;
}

int ssx3_grid_property_caches_close(struct ssx3_grid_property_caches *c)
{if(!c)return EINVAL;if(c->records||c->audio_borrows)return EBUSY;free(c->entries[0]);free(c->entries[1]);memset(c,0,sizeof *c);return 0;}
int ssx3_grid_property_cache_collect(struct ssx3_grid_property_caches *c,unsigned which,const struct ssx3_scene_spatial_node *node)
{
 if(!c||which>=2||!node)return EINVAL;
 for(struct ssx3_scene_spatial_item *item=node->items[2];item;item=item->next)if(item->kind==5){
  int e=ssx3_grid_property_cache_append(c,which,(struct ssx3_grid_property_entry *)item);if(e)return e;
 }
 return 0;
}
/* 11C570 keeps the PC24 divide denominator live until its F32 store. */
float ssx3_grid_property_falloff(float selector,float value)
{
 uint32_t mode=ssx3_native_pc24_integer_low_word((double)selector);
 float t,ratio;double denominator;
 switch(mode){
 case 0:t=ssx3_native_original_mul_f32(value,value);return ssx3_native_original_sub_f32(1.0f,t);
 case 1:
  denominator=ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_mul_pair_extended(value,0.5f),1.5f);
  ratio=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_reverse_memory(denominator,value));
  return ssx3_native_original_sub_f32(1.0f,ratio);
 case 2:return ssx3_native_original_sub_f32(1.0f,value);
 case 3:
  t=ssx3_native_original_sub_f32(1.0f,value);
  denominator=ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_mul_pair_extended(t,0.5f),1.5f);
  return ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_reverse_memory(denominator,t));
 case 4:t=ssx3_native_original_sub_f32(1.0f,value);return ssx3_native_original_mul_f32(t,t);
 case 5:{enum ssx3_numeric_order order=ssx3_native_original_compare_f32(value,0.7f);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)return 1.0f;
  t=ssx3_native_original_sub_f32(1.0f,value);return ssx3_native_original_div_f32(t,0.3f);}
 default:return 0.0f;
 }
}
static int32_t wrap_cell(int32_t v,uint32_t multiply,uint32_t add)
{uint32_t x;memcpy(&x,&v,4);x=x*multiply+add;memcpy(&v,&x,4);return v;}
/* 11C6D0 classifies the actual point against a cell expanded by 0.2. */
static int point_in_cell(const float point[4],const struct ssx3_scene_spatial_cell *cell)
{
 uint32_t bits=((uint32_t)cell->level+127u)<<23;float scale;memcpy(&scale,&bits,4);
 int32_t coordinate[3]={cell->x,cell->y,cell->z};
 for(unsigned i=0;i<3;i++){
  float base=ssx3_native_original_i32_f32(coordinate[i]);
  double lo=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(base),0.2f),scale);
  if(ssx3_native_pc24_compare_registers(lo,ssx3_native_pc24_load_extended(point[i]))==SSX3_NUM_GREATER)return 0;
  float next=ssx3_native_original_i32_f32(wrap_cell(coordinate[i],1,1));
  double hi=ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(next),ssx3_native_pc24_load_extended(0.2f)),scale);
  if(ssx3_native_pc24_compare_registers(hi,ssx3_native_pc24_load_extended(point[i]))==SSX3_NUM_LESS)return 0;
 }
 return 1;
}
static int collect_point(struct ssx3_grid_property_caches *c,unsigned which,const float point[4],
 const struct ssx3_scene_spatial_node *node,const struct ssx3_scene_spatial_cell *cell)
{
 if(!point_in_cell(point,cell))return 0;
 int e=ssx3_grid_property_cache_collect(c,which,node);if(e||cell->level==11)return e;
 struct ssx3_scene_spatial_cell child={wrap_cell(cell->level,1,UINT32_MAX),
  wrap_cell(cell->x,2,0),wrap_cell(cell->y,2,0),wrap_cell(cell->z,2,0)};
 static const unsigned order[8]={0,4,6,2,3,7,5,1};
 for(unsigned k=0;k<8;k++){unsigned i=order[k];if(node->children[i]){
  struct ssx3_scene_spatial_cell next={child.level,wrap_cell(child.x,1,(i>>2)&1u),
   wrap_cell(child.y,1,(i>>1)&1u),wrap_cell(child.z,1,i&1u)};
  e=collect_point(c,which,point,node->children[i],&next);if(e)return e;
 }}return 0;
}
/* 11D600: an already initialized sample is reused within 10 world units;
 * otherwise the real spatial roots are traversed and its position committed. */
int ssx3_grid_property_cache_update(struct ssx3_grid_property_caches *c,unsigned which,
 const struct ssx3_scene_spatial_owner *scene,const float point[4])
{
 if(!c||which>=2||!scene||!point)return EINVAL;
 if(c->position[which][3]!=0.0f){
  __m128 d=_mm_sub_ps(_mm_loadu_ps(point),_mm_loadu_ps(c->position[which]));
  __m128 x=_mm_mul_ps(d,d);x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0xb1));x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0x4e));
  float distance=_mm_cvtss_f32(_mm_sqrt_ss(x));
  if(ssx3_native_original_compare_f32(distance,10.0f)!=SSX3_NUM_GREATER)return 0;
 }
 c->count[which]=0;
 for(unsigned i=0;i<8;i++)if(scene->roots[i].node){
  int e=collect_point(c,which,point,scene->roots[i].node,&scene->roots[i].cell);if(e)return e;
 }
 memcpy(c->position[which],point,4*sizeof(float));return 0;
}

static float dot3_pc24(const float a[3],const float b[3],unsigned middle)
{
 unsigned last=3-middle;double v=ssx3_native_pc24_mul_pair_extended(a[0],b[0]);
 v=ssx3_native_pc24_add_registers(v,ssx3_native_pc24_mul_pair_extended(a[middle],b[middle]));
 v=ssx3_native_pc24_add_registers(v,ssx3_native_pc24_mul_pair_extended(a[last],b[last]));
 return ssx3_native_pc24_store_extended(v);
}
/* Source FPATAN receives the retained PC24 square-root, without an F32 store. */
static float property_angle(float x)
{
 double square=ssx3_native_pc24_mul_pair_extended(x,x);
 double delta=ssx3_native_pc24_sub_registers(ssx3_native_pc24_load_extended(1.0f),square);
 double root=ssx3_native_pc24_sqrt_extended(delta);float result;
 __asm__ volatile("fldl %1; flds %2; fpatan; fstps %0":"=m"(result):"m"(root),"m"(x):"st");
 return result;
}
static int property_shape_query(const struct ssx3_grid_property_shape *s,const struct ssx3_grid_object *object,
 const float point[4],float center[3],float *strength,uint8_t *mode)
{
 for(unsigned i=0;i<3;i++)center[i]=ssx3_native_original_add_f32(object->draw.lighting_subject.transform[12+i],s->center[i]);
 float d[3];if(s->kind==2){for(unsigned i=0;i<3;i++)d[i]=ssx3_native_original_sub_f32(point[i],center[i]);}
 else {float c[4]={center[0],center[1],center[2],0.0f},delta[4];
  _mm_storeu_ps(delta,_mm_sub_ps(_mm_loadu_ps(point),_mm_loadu_ps(c)));memcpy(d,delta,sizeof d);}
 *mode=1;
 if(s->kind==0||s->kind==2||s->kind==3){
  float distance;
  if(s->kind==3){float c[4]={center[0],center[1],center[2],0.0f};
   __m128 v=_mm_sub_ps(_mm_loadu_ps(point),_mm_loadu_ps(c));v=_mm_mul_ps(v,v);
   v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));
   distance=_mm_cvtss_f32(_mm_sqrt_ss(v));
  }else distance=ssx3_native_original_sqrt_f32(dot3_pc24(d,d,s->kind==0?2:1));
  uint32_t bits;memcpy(&bits,&distance,4);bits&=UINT32_C(0x7fffffff);memcpy(&distance,&bits,4);
  if(ssx3_native_original_compare_f32(distance,s->radius)!=SSX3_NUM_LESS)return 0;
  if(s->kind==3){*mode=0;enum ssx3_numeric_order order=ssx3_native_original_compare_f32(distance,0.9f);
   *strength=(order==SSX3_NUM_GREATER||order==SSX3_NUM_UNORDERED)?
    ssx3_native_original_div_f32(ssx3_native_original_sub_f32(1.0f,distance),0.1f):1.0f;return 1;}
  float radial=ssx3_grid_property_falloff(s->radial_falloff,ssx3_native_original_div_f32(distance,s->radius));
  if(s->kind==0){*strength=radial;return 1;}
  float inverse=ssx3_native_original_div_f32(1.0f,distance),direction[3];
  for(unsigned i=0;i<3;i++)direction[i]=ssx3_native_original_mul_f32(d[i],inverse);
  float cosine=dot3_pc24(s->direction,direction,2);
  if(ssx3_native_original_compare_f32(cosine,s->angular_threshold)!=SSX3_NUM_GREATER)return 0;
  float fraction=ssx3_native_original_div_f32(property_angle(cosine),property_angle(s->angular_threshold));
  *strength=ssx3_native_original_mul_f32(ssx3_grid_property_falloff(s->angular_falloff,fraction),radial);return 1;
 }
 if(s->kind==1){
  float axis[3][3]={{s->direction[0],s->direction[1],s->direction[2]},{0},{0}},z[3]={0,0,1};
  cross(z,axis[0],axis[1]);float length=ssx3_native_original_sqrt_f32(dot3_pc24(axis[1],axis[1],2));
  float inverse=ssx3_native_original_div_f32(1.0f,length);
  for(unsigned i=0;i<3;i++)axis[1][i]=ssx3_native_original_mul_f32(axis[1][i],inverse);
  cross(axis[0],axis[1],axis[2]);float component[3];
  for(unsigned i=0;i<3;i++)component[i]=dot3_pc24(axis[i],d,2);
  float part[3]={0,0,0};for(unsigned i=0;i<3;i++)if(s->extent[i]!=0.0f){
   double numerator=ssx3_native_pc24_mul_pair_extended(component[i],component[i]);
   double denominator=ssx3_native_pc24_mul_pair_extended(s->extent[i],s->extent[i]);
   part[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_registers(numerator,denominator));
  }
  double sum=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(part[2]),ssx3_native_pc24_load_extended(part[1]));
  sum=ssx3_native_pc24_add_registers(sum,ssx3_native_pc24_load_extended(part[0]));
  float distance=ssx3_native_pc24_store_extended(sum);
  if(ssx3_native_original_compare_f32(distance,1.0f)!=SSX3_NUM_LESS)return 0;
  *strength=ssx3_grid_property_falloff(s->radial_falloff,distance);return 1;
 }
 return 0;
}
int ssx3_grid_property_query(struct ssx3_grid_property_caches *c,unsigned which,const struct ssx3_scene_spatial_owner *scene,
 const float point[4],struct ssx3_world_audio_process *audio)
{
 if(!c||which>=2||!scene||!point||!audio)return EINVAL;
 int e=ssx3_grid_property_cache_update(c,which,scene,point);if(e)return e;
 for(size_t i=0;i<c->count[which];i++){struct ssx3_grid_property_entry *entry=c->entries[which][i];
  if(!entry)continue;
  for(int32_t j=0;j<entry->body->shape_count;j++){
   struct ssx3_grid_property_shape *shape=&entry->body->shapes[j];float center[3],strength;uint8_t mode;
   if(property_shape_query(shape,entry->object,point,center,&strength,&mode)){
    e=ssx3_world_audio_property_submit(audio,entry->object,c,j,(int32_t)shape->id,(int32_t)which,strength,mode,center);if(e)return e;
   }
  }
 }
 return 0;
}
