#ifndef SSX3_NATIVE_DRAW_BUDGET_H
#define SSX3_NATIVE_DRAW_BUDGET_H
#include "platform/common/frame_clock.h"
struct ssx3_native_draw_budget {
 uint64_t owner,epoch,receipt,origin_ns,deadline_ns,start_ns,work_ns;
 uint32_t rate;
};
void ssx3_native_draw_budget_update(struct ssx3_native_draw_budget *,const ssx3_frame_clock_frame *,
 uint64_t,uint64_t,uint32_t);
#endif
