#include "grid/objects/basic_motion.h"
#include "services/numeric/renderer_numeric.h"
/* 1E30F0/3150/31C0: next is stored before the original wrap, reflection
 * or clamp. A clamp sets finished only on a subsequent endpoint call. */
void ssx3_grid_basic_motion_step(struct ssx3_grid_basic_motion *m,float *position,float *previous)
{
 enum ssx3_numeric_order sign=ssx3_native_original_compare_f32(m->step,0.0f);
 int negative=sign==SSX3_NUM_LESS||sign==SSX3_NUM_UNORDERED;
 if(m->mode!=1&&m->mode!=2){
  enum ssx3_numeric_order at=ssx3_native_original_compare_f32(*position,negative?m->lower:m->upper);
  if(at==SSX3_NUM_EQUAL)m->finished=1;
 }
 float next=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(m->step),*position);
 *previous=*position=next;
 enum ssx3_numeric_order over=ssx3_native_original_compare_f32(next,negative?m->lower:m->upper);
 int crossed=negative?over==SSX3_NUM_LESS:over==SSX3_NUM_GREATER;
 if(!crossed)return;
 if(m->mode==1){
  double v=negative?ssx3_native_pc24_sub_extended(m->lower,next):ssx3_native_pc24_sub_extended(next,m->upper);
  *position=negative?ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(v,m->upper)):
   ssx3_native_pc24_add_store(v,m->lower);
 }else if(m->mode==2){
  double v=negative?ssx3_native_pc24_sub_extended(m->lower,next):ssx3_native_pc24_sub_extended(next,m->upper);
  *position=negative?ssx3_native_pc24_add_store(v,m->lower):
   ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(v,m->upper));
  m->step=ssx3_native_original_negate_f32(m->step);
 }else *position=negative?m->lower:m->upper;
}
