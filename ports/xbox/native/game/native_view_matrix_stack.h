#ifndef SSX3_NATIVE_VIEW_MATRIX_STACK_H
#define SSX3_NATIVE_VIEW_MATRIX_STACK_H
#include <stddef.h>
struct ssx3_renderer;
/* The view matrix stack is distinct from the projection/camera cells. Its
 * backing capacity is supplied by the actual renderer allocation owner. */
struct ssx3_native_view_matrix_stack {
 float (*matrices)[16];
 size_t capacity,current;
};
int ssx3_renderer_view_stack_bind(struct ssx3_renderer *,struct ssx3_native_view_matrix_stack *,float (*backing)[16],size_t capacity);
int ssx3_renderer_view_stack_set(struct ssx3_renderer *,struct ssx3_native_view_matrix_stack *,const float matrix[16]);
void ssx3_renderer_view_stack_identity(struct ssx3_renderer *,struct ssx3_native_view_matrix_stack *);
int ssx3_renderer_view_stack_push(struct ssx3_renderer *,struct ssx3_native_view_matrix_stack *);
int ssx3_renderer_view_stack_pop(struct ssx3_renderer *,struct ssx3_native_view_matrix_stack *);
#endif
