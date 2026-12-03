#include "native_mesh_strip_producer.h"
#include <stdlib.h>
#include <stddef.h>

/* 1C5C30's native factory and its actual resource actor. Unsupported
 * dimensions fail before publication; a partially constructed owner remains
 * available for its ordinary retryable destruction. */
int ssx3_renderer_create_mesh_strip(struct ssx3_renderer *r,int32_t columns,int32_t rows,
                                    struct ssx3_mesh_strip_drawable **out)
{
 if(!r || !out || *out || columns<=0 || rows<2)return 0;
 struct ssx3_mesh_strip_drawable *drawable=calloc(1,sizeof *drawable);
 if(!drawable){ssx3_renderer_native_fail(r);return 0;}
 if(!ssx3_native_mesh_strip_drawable_open(drawable,r,columns,rows)) {
  /* The known title callers request constructor-failure destruction. Keep
   * a partial owner only if its real cleanup refuses. */
  if(drawable->renderer && !ssx3_native_mesh_strip_drawable_close(drawable))
   *out=drawable;
  else free(drawable);
  return 0;
 }
 *out=drawable;return 1;
}
int ssx3_renderer_destroy_mesh_strip(struct ssx3_mesh_strip_drawable **slot)
{
 if(!slot || !*slot)return 0;
 if((*slot)->deferred.queued)return 0;
 if(!ssx3_native_mesh_strip_drawable_close(*slot))return 0;
 free(*slot);*slot=NULL;return 1;
}
static int destroy_deferred(struct ssx3_deferred_node *node)
{
 struct ssx3_mesh_strip_drawable *drawable=(struct ssx3_mesh_strip_drawable *)
  ((unsigned char *)node - offsetof(struct ssx3_mesh_strip_drawable,deferred));
 if(!ssx3_native_mesh_strip_drawable_close(drawable))return 0;
 free(drawable);return 1;
}
/* 1B3A50 transfers the actual drawable to the process's deferred owner. */
int ssx3_renderer_defer_mesh_strip(struct ssx3_mesh_strip_drawable **slot)
{
 if(!slot || !*slot || !(*slot)->renderer)return 0;
 struct ssx3_mesh_strip_drawable *drawable=*slot;
 drawable->deferred.destroy=destroy_deferred;
 if(!ssx3_deferred_enqueue(&drawable->renderer->owner->world->deferred,&drawable->deferred))return 0;
 *slot=NULL;return 1;
}
