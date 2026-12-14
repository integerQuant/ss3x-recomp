#include "scene/spatial/view_matrix_stack.h"
#include "rendering/renderer/owner.h"
#include <string.h>
/* 1C6894 selects +13C0; 1BDBC0 subsequently writes the shared identity,
 * applies 1BB040's real second transform and dirties the snapshot. */
int ssx3_renderer_view_stack_bind(struct ssx3_renderer *r,struct ssx3_native_view_matrix_stack *stack,
 float (*backing)[16],size_t capacity)
{
 if(!r || !stack || !backing || !capacity)return 0;
 stack->matrices=backing;stack->capacity=capacity;stack->current=0;
 r->camera_matrix=backing[0];return 1;
}
void ssx3_renderer_view_stack_identity(struct ssx3_renderer *r,struct ssx3_native_view_matrix_stack *stack)
{
 float *matrix=stack->matrices[stack->current];
 memcpy(matrix,r->owner->world->identity_matrix,16u*sizeof(float));
 ssx3_renderer_set_second_transform(r,matrix);r->matrix_dirty=1;
}
/* 1B9CE0 and 1BD9E0. Bounds are admitted at the real stack operation;
 * matrices are ordinary native backing, not an emulated address space. */
int ssx3_renderer_view_stack_push(struct ssx3_renderer *r,struct ssx3_native_view_matrix_stack *stack)
{
 if(!r || !stack || !stack->matrices || stack->current>=stack->capacity ||
    stack->capacity-stack->current<=1 || r->camera_matrix!=stack->matrices[stack->current])return 0;
 memcpy(stack->matrices[stack->current+1],stack->matrices[stack->current],16u*sizeof(float));
 ++stack->current;r->camera_matrix=stack->matrices[stack->current];r->matrix_dirty=1;
 return 1;
}
int ssx3_renderer_view_stack_pop(struct ssx3_renderer *r,struct ssx3_native_view_matrix_stack *stack)
{
 if(!r || !stack || !stack->matrices || !stack->current || stack->current>=stack->capacity ||
    r->camera_matrix!=stack->matrices[stack->current])return 0;
 --stack->current;r->camera_matrix=stack->matrices[stack->current];
 ssx3_renderer_set_second_transform(r,r->camera_matrix);r->matrix_dirty=1;
 return 1;
}

/* 1BDB40: the real game camera supplies a disjoint, state-owned matrix.
 * Validate the stack owner at operation admission, then copy ordinary rows. */
int ssx3_renderer_view_stack_set(struct ssx3_renderer *r,struct ssx3_native_view_matrix_stack *stack,const float in[16])
{
 if(!r||!stack||!in||!stack->matrices||stack->current>=stack->capacity||
    r->camera_matrix!=stack->matrices[stack->current])return 0;
 float *matrix=stack->matrices[stack->current];
 memmove(matrix,in,16u*sizeof(float));
 ssx3_renderer_set_second_transform(r,matrix);r->matrix_dirty=1;
 return 1;
}
