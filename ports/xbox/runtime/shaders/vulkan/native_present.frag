#version 450
layout(set=0,binding=0) uniform sampler2D source_image;
layout(std140,set=0,binding=1) uniform Gamma { uvec4 value[192]; } gamma;
layout(push_constant) uniform PresentGeometry {
    ivec4 viewport;
    ivec2 source_size;
    int gamma_enabled;
    int opaque;
} geometry;
layout(location=0) out vec4 output_color;
uint gamma_value(int index) { return gamma.value[index / 4][index % 4]; }
void main() {
    ivec2 p=ivec2(gl_FragCoord.xy)-geometry.viewport.xy;
    bool outside=any(lessThan(p,ivec2(0)))||any(greaterThanEqual(p,geometry.viewport.zw));
    ivec2 source=((p*2+1)*geometry.source_size)/(geometry.viewport.zw*2);
    vec4 color=outside?vec4(0.0,0.0,0.0,1.0):texelFetch(source_image,source,0);
    if(!outside && (geometry.opaque&2)!=0) {
        ivec2 base=((p*2+1)*(geometry.source_size/2))/(geometry.viewport.zw*2)*2;
        uvec4 sum=uvec4(roundEven(texelFetch(source_image,base,0)*255.0));
        sum+=uvec4(roundEven(texelFetch(source_image,base+ivec2(1,0),0)*255.0));
        sum+=uvec4(roundEven(texelFetch(source_image,base+ivec2(0,1),0)*255.0));
        sum+=uvec4(roundEven(texelFetch(source_image,base+ivec2(1,1),0)*255.0));
        uvec4 q=sum/4u, rem=sum%4u;
        q+=uvec4(greaterThan(rem,uvec4(2)))+uvec4(equal(rem,uvec4(2)))* (q&uvec4(1));
        color=vec4(q)/255.0;
    }
    if(geometry.gamma_enabled!=0) {
        ivec3 index=ivec3(roundEven(color.rgb*255.0));
        color.rgb=vec3(gamma_value(index.r),gamma_value(256+index.g),gamma_value(512+index.b))/255.0;
    }
    output_color=vec4(color.rgb,(geometry.opaque&1)!=0?1.0:color.a);
}
