#ifndef SSX3_GPU_STENCIL_H
#define SSX3_GPU_STENCIL_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define SSX3_GPU_STENCIL_AUTHORED_V1 1u
enum ssx3_gpu_stencil_compare {SSX3_GPU_STENCIL_NEVER,SSX3_GPU_STENCIL_ALWAYS,
    SSX3_GPU_STENCIL_LESS,SSX3_GPU_STENCIL_LEQUAL,SSX3_GPU_STENCIL_EQUAL,
    SSX3_GPU_STENCIL_NOTEQUAL,SSX3_GPU_STENCIL_GEQUAL,SSX3_GPU_STENCIL_GREATER};
enum ssx3_gpu_stencil_op {SSX3_GPU_STENCIL_KEEP,SSX3_GPU_STENCIL_ZERO,SSX3_GPU_STENCIL_REPLACE,
    SSX3_GPU_STENCIL_INCR_SAT,SSX3_GPU_STENCIL_DECR_SAT,SSX3_GPU_STENCIL_INVERT};
enum ssx3_gpu_stencil_cull {SSX3_GPU_CULL_NONE,SSX3_GPU_CULL_FRONT,SSX3_GPU_CULL_BACK};
struct ssx3_gpu_stencil_face {
    unsigned compare,fail,depth_fail,pass,reference,read_mask,write_mask;
};
struct ssx3_gpu_stencil_state {
    unsigned profile,flags,enabled,clear_stencil,cull,color_write_mask,scissor_enabled;
    uint32_t scissor_x,scissor_y,scissor_width,scissor_height;
    struct ssx3_gpu_stencil_face front,back;
};
/* Authored native state only: positive quantized projected signed area in
 * y-down coordinates is FRONT, BEFORE two-sided winding normalization. Compare
 * (reference&read_mask) against(stored&read_mask). Write applies selected op,
 * then(old&~write_mask)|(op_result&write_mask). No NV2A state equivalence.
 * Pure helpers reject unknown op/compare and preserve result on error. */
int ssx3_gpu_stencil_validate(const struct ssx3_gpu_stencil_state *,uint32_t width,uint32_t height);
int ssx3_gpu_stencil_compare(unsigned compare,unsigned reference,unsigned stored,unsigned read_mask,int *passed);
int ssx3_gpu_stencil_apply_op(unsigned op,unsigned stored,unsigned reference,uint8_t *result);
int ssx3_gpu_stencil_merge_write_mask(unsigned stored,unsigned replacement,unsigned write_mask,uint8_t *result);
#ifdef __cplusplus
}
#endif
#endif
