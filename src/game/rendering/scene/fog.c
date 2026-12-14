#include "rendering/scene/fog.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>

/* Original 231E80: retain both PC24 calculations through their F32 stores.
 * The numeric helper reproduces the unstored reciprocal intermediate. */
void ssx3_native_fog_coefficients(struct ssx3_native_fog_uniforms *out,
                                  const struct ssx3_native_fog_input *in)
{
    if (!in->enabled) { out->control[0]=0; return; }
    struct ssx3_native_fog_uniforms result={0};
    result.control[0]=1;
    /* 231E80 selects only non-absolute fog curves. */
    result.control[2]=0;
    if (in->mode==0) {
        result.control[1]=SSX3_FOG_LINEAR;
        result.parameters[0]=result.parameters[1]=1.0f;
    } else if (in->mode==3) {
        result.control[1]=SSX3_FOG_LINEAR;
        ssx3_native_original_linear_fog(in->start,in->end,8192.0f,result.parameters);
    } else {
        uint32_t coefficient=in->mode==1?0xbdb8aa0aU:0xbe596d0bU;
        float value;
        memcpy(&value,&coefficient,sizeof value);
        result.control[1]=in->mode==1?SSX3_FOG_EXPONENTIAL:SSX3_FOG_EXPONENTIAL_SQUARED;
        result.parameters[0]=1.5f;
        result.parameters[1]=ssx3_native_original_mul_f32(in->density,value);
    }
    *out=result;
}
