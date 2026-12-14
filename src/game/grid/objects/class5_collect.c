#include "grid/objects/class5_owner.h"
#include "grid/objects/object.h"
#include "grid/resources/record12.h"
#include "physics/world/world_query.h"
#include "physics/triggers/placement_shape.h"
#include "physics/world/world_mesh_contact.h"
#include "grid/world/collision_actor.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <xmmintrin.h>
int ssx3_grid_class5_collect(struct ssx3_grid_class5_actor *a,struct ssx3_player_world_query *q)
{
 if(!a||!q||!a->object||!a->object->material||!a->geometry.vertices||!a->geometry.planes||!a->geometry.indices)return EINVAL;
 if(a->retiring)return EBUSY;if(a->failure)return a->failure;
 if(!(q->object_filter&2u))return 0;
 if(!q->zero||(!q->placement&&!q->collision_actor&&(!q->body||!q->zero_direction)))return EINVAL;
 size_t triangles=a->geometry.triangles;
 if(!triangles)return 0;
 struct ssx3_grid_object *o=a->object;
 if(!o->model||o->model->model.part_count<=0||(size_t)o->model->model.part_count>o->material->part_count)return ENODATA;
 if(q->capacity>sizeof q->records/sizeof q->records[0]||q->count>q->capacity)return EINVAL;
 struct ssx3_world_mesh_view mesh={.count=triangles,.generated=a->geometry.indices,
  .vertices=a->geometry.vertices,.planes=a->geometry.planes,.vertex_count=a->geometry.points*2,
  .partitions=a->geometry.partitions,.partition_count=a->geometry.partition_count};
 float inverse[16];memcpy(inverse,o->draw.lighting_subject.transform,sizeof inverse);
 ssx3_native_matrix_rigid_inverse(inverse,q->zero);
 float reciprocal=ssx3_native_original_div_f32(1.0f,o->draw.scale);
 size_t capacity=q->capacity-q->count;
 struct ssx3_world_contact fallback,*hits=capacity?malloc(capacity*sizeof *hits):&fallback;
 if(!hits)return ENOMEM;size_t n=0;int e;
 if(q->collision_actor){struct ssx3_grid_collision_actor actor;
  e=ssx3_grid_collision_actor_project(&actor,q->collision_actor,inverse,reciprocal);
  if(!e)e=ssx3_world_mesh_view_actor(&mesh,&actor,1,q->zero,hits,capacity,&n);
 }else if(q->placement){struct ssx3_player_placement_shape shape=*q->placement;float projected[4];
  __m128 factor=_mm_set_ps(1.0f,reciprocal,reciprocal,reciprocal);
  ssx3_native_project_vector(projected,shape.original_start,inverse);_mm_storeu_ps(shape.start,_mm_mul_ps(_mm_loadu_ps(projected),factor));
  ssx3_native_project_vector(projected,shape.original_delta,inverse);_mm_storeu_ps(shape.delta,_mm_mul_ps(_mm_loadu_ps(projected),factor));
  e=ssx3_world_mesh_view_placement(&mesh,&shape,1,q->zero,hits,capacity,&n);
 }else{struct ssx3_player_collision_body body;ssx3_player_world_transform_body(&body,q->body,inverse,reciprocal);
  e=ssx3_world_mesh_view_contacts(&mesh,&body,1,q->zero_direction,q->direction_gate,hits,capacity,&n);}
 if(e)goto done;if(n>capacity){e=ENOSPC;goto done;}
 int32_t part=o->model->model.part_count-1;
 int32_t surface=ssx3_grid_material_surface(&o->material->parts[part]);
 __m128 scale=_mm_set_ps(1.0f,o->draw.scale,o->draw.scale,o->draw.scale);
 for(size_t i=0;i<n;i++){
  struct ssx3_world_contact *hit=&q->records[q->count++];*hit=hits[i];float point[4],normal[4];
  _mm_storeu_ps(point,_mm_mul_ps(_mm_loadu_ps(hit->point),scale));
  ssx3_native_project_vector(hit->point,point,o->draw.lighting_subject.transform);
  ssx3_native_project_vector(normal,hit->normal,o->draw.lighting_subject.transform);memcpy(hit->normal,normal,sizeof normal);
  memcpy(hit->auxiliary0,q->zero,16);memcpy(hit->auxiliary1,q->zero,16);
  hit->kind=1;hit->object=o;hit->patch=NULL;hit->part=part;hit->material=surface;
 }
 e=0;
done:if(capacity)free(hits);return e;
}
