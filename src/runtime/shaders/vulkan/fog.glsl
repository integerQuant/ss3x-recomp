/* Semantic fog coefficients are snapshotted by the renderer before draw.
 * Reference behavior is per vertex; real NV2A exponential precision and
 * programmable fog generation still need hardware qualification. */
float native_fog_factor(float distance, vec4 parameters, uvec4 control)
{
    if (control.x==0u) return 1.0;
    precise float factor;
    if (control.y==0u)
        factor=(parameters.x+distance*parameters.y)-1.0;
    else if (control.y==1u)
        factor=(parameters.x+exp2((distance*parameters.y)*16.0))-1.5;
    else
        factor=(parameters.x+exp2((((-distance*distance)*parameters.y)*parameters.y)*32.0))-1.5;
    if (control.z!=0u) factor=abs(factor);
    if (isinf(distance)) return control.y==2u || (control.y==1u && control.z!=0u) ? 0.0 : 1.0;
    if (isnan(factor)) return control.y==2u || (control.y==1u && control.z!=0u) ? 0.0 : 1.0;
    return clamp(factor,-3.402823466e38,3.402823466e38);
}
