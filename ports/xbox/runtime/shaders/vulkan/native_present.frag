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
uvec4 rounded(uvec4 sum,uint bits) {
    uint midpoint=1u<<(bits-1u);
    uvec4 q=sum>>bits, rem=sum&((midpoint<<1u)-1u);
    return q+uvec4(greaterThan(rem,uvec4(midpoint)))+uvec4(equal(rem,uvec4(midpoint)))*(q&1u);
}
uvec4 pixel(ivec2 p,int scale) {
    ivec2 base=p*scale;
    uvec4 sum=uvec4(roundEven(texelFetch(source_image,base,0)*255.0));
    if(scale==1) return sum;
    sum+=uvec4(roundEven(texelFetch(source_image,base+ivec2(1,0),0)*255.0));
    sum+=uvec4(roundEven(texelFetch(source_image,base+ivec2(0,1),0)*255.0));
    sum+=uvec4(roundEven(texelFetch(source_image,base+ivec2(1,1),0)*255.0));
    return rounded(sum,2u);
}
vec4 present_color(ivec2 p) {
    int scale=(geometry.opaque&2)!=0?2:1;
    ivec2 size=geometry.source_size/scale, extent=geometry.viewport.zw;
    if(size==extent && scale==1) return texelFetch(source_image,p,0);
    ivec2 center=(2*p+1)*size, d=2*extent;
    if((geometry.opaque&4)==0 || size==extent) return vec4(pixel(center/d,scale))/255.0;
    ivec2 q=clamp(center-extent,ivec2(0),d*(size-1));
    ivec2 a=q/d, b=min(a+1,size-1);
    uvec2 w=uvec2(((q%d)*256+extent)/d);
    uvec4 top=pixel(a,scale)*(256u-w.x)+pixel(ivec2(b.x,a.y),scale)*w.x;
    uvec4 bottom=pixel(ivec2(a.x,b.y),scale)*(256u-w.x)+pixel(b,scale)*w.x;
    return vec4(rounded(top*(256u-w.y)+bottom*w.y,16u))/255.0;
}
void main() {
    ivec2 p=ivec2(gl_FragCoord.xy)-geometry.viewport.xy;
    bool outside=any(lessThan(p,ivec2(0)))||any(greaterThanEqual(p,geometry.viewport.zw));
    vec4 color=outside?vec4(0.0,0.0,0.0,1.0):present_color(p);
    if(geometry.gamma_enabled!=0) {
        ivec3 index=ivec3(roundEven(color.rgb*255.0));
        color.rgb=vec3(gamma_value(index.r),gamma_value(256+index.g),gamma_value(512+index.b))/255.0;
    }
    output_color=vec4(color.rgb,(geometry.opaque&1)!=0?1.0:color.a);
}
