/*
 * QEMU texture swizzling routines
 *
 * Copyright (c) 2015 Jannik Vogel
 * Copyright (c) 2013 espes
 * Copyright (c) 2007-2010 The Nouveau Project.
 * Copyright (c) 2025 Matt Borgerson
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, see <http://www.gnu.org/licenses/>.
 */

#include "runtime/render/texture.h"
#include <string.h>
#if defined(__SSE2__)
#include <emmintrin.h>
#endif
/* Mapping contract from xemu f9b14039e5bb56ae2d8f028e31e7cc19f13f7e12
 * hw/xbox/nv2a/pgraph/swizzle.c (SHA256397e94eb8a6ece7e42bbe8575b3d8d0721f57ba33d303e9e26702402cd9955c6).
 * https://github.com/xemu-project/xemu/blob/f9b14039e5bb56ae2d8f028e31e7cc19f13f7e12/hw/xbox/nv2a/pgraph/swizzle.c
 * Power-of-two axes interleave X,Y,Z only while each axis has remaining bits.
 * The same source defines linear row/slice pitches and1/2/3/4byte copying.
 * Retained upstream LGPL notices above; bounded preflight added here. No GPU
 * format decoding, device operation, memory admission or frame presentation.
 */
struct plan {
    struct ssx3_gpu_texture_geometry g;
    unsigned bits[3];
    size_t source_need, destination_need;
};
static int multiply(size_t a,size_t b,size_t *out) {
    if (b && a>SIZE_MAX/b) return 0;
    *out=a*b;return 1;
}
static int add(size_t a,size_t b,size_t *out) {
    if (a>SIZE_MAX-b) return 0;
    *out=a+b;return 1;
}
static int axis_bits(uint32_t value,unsigned *bits) {
    if (!value || (value&(value-1u))) return 0;
    *bits=0;
    while (value>1u) {value>>=1;(*bits)++;}
    return 1;
}
static enum ssx3_gpu_texture_result prepare(
    const struct ssx3_gpu_texture_geometry *g,struct plan *p)
{
    if (!g) return SSX3_GPU_TEXTURE_ARGUMENT;
    p->g=*g;
    if (p->g.layout!=SSX3_GPU_TEXTURE_MORTON && p->g.layout!=SSX3_GPU_TEXTURE_LINEAR)
        return SSX3_GPU_TEXTURE_UNSUPPORTED;
    if (!p->g.texel_bytes || p->g.texel_bytes>4u) return SSX3_GPU_TEXTURE_UNSUPPORTED;
    if (!axis_bits(p->g.width,&p->bits[0]) || !axis_bits(p->g.height,&p->bits[1]) ||
        !axis_bits(p->g.depth,&p->bits[2])) return SSX3_GPU_TEXTURE_GEOMETRY;
    if (p->bits[0]+p->bits[1]+p->bits[2]>30u) return SSX3_GPU_TEXTURE_UNSUPPORTED;
    size_t row,slice;
    if (!multiply(p->g.width,p->g.texel_bytes,&row) ||
        !multiply(row,p->g.height,&slice) ||
        !multiply(slice,p->g.depth,&p->destination_need)) return SSX3_GPU_TEXTURE_OVERFLOW;
    if (p->g.layout==SSX3_GPU_TEXTURE_MORTON) {
        if (p->g.row_pitch || p->g.slice_pitch) return SSX3_GPU_TEXTURE_PITCH;
        p->source_need=p->destination_need;
    } else {
        if (p->g.row_pitch>UINT32_MAX || p->g.slice_pitch>UINT32_MAX)
            return SSX3_GPU_TEXTURE_UNSUPPORTED;
        if (p->g.row_pitch<row || p->g.row_pitch%p->g.texel_bytes ||
            p->g.slice_pitch%p->g.texel_bytes) return SSX3_GPU_TEXTURE_PITCH;
        size_t rows,last_slice,last_row,total;
        if (!multiply(p->g.row_pitch,p->g.height,&rows)) return SSX3_GPU_TEXTURE_OVERFLOW;
        if (p->g.slice_pitch<rows) return SSX3_GPU_TEXTURE_PITCH;
        if (!multiply(p->g.depth-1u,p->g.slice_pitch,&last_slice) ||
            !multiply(p->g.height-1u,p->g.row_pitch,&last_row) ||
            !add(last_slice,last_row,&total) || !add(total,row,&p->source_need))
            return SSX3_GPU_TEXTURE_OVERFLOW;
    }
    return SSX3_GPU_TEXTURE_OK;
}
static size_t address(const struct plan *p,uint32_t x,uint32_t y,uint32_t z) {
    if (p->g.layout==SSX3_GPU_TEXTURE_LINEAR)
        return (size_t)z*p->g.slice_pitch+(size_t)y*p->g.row_pitch+(size_t)x*p->g.texel_bytes;
    const uint32_t coord[3]={x,y,z};size_t index=0;unsigned target=0;
    for (unsigned bit=0;bit<30u;bit++)
        for (unsigned axis=0;axis<3u;axis++)
            if (bit<p->bits[axis]) index|=(size_t)((coord[axis]>>bit)&1u)<<target++;
    return index*p->g.texel_bytes;
}
enum ssx3_gpu_texture_result ssx3_gpu_texture_offset(
    const struct ssx3_gpu_texture_geometry *g,uint32_t x,uint32_t y,uint32_t z,
    size_t source_bytes,size_t *offset)
{
    struct plan p;
    if (!offset) return SSX3_GPU_TEXTURE_ARGUMENT;
    enum ssx3_gpu_texture_result result=prepare(g,&p);
    if (result!=SSX3_GPU_TEXTURE_OK) return result;
    if (p.source_need>source_bytes) return SSX3_GPU_TEXTURE_SPAN;
    if (x>=p.g.width || y>=p.g.height || z>=p.g.depth) return SSX3_GPU_TEXTURE_COORDINATE;
    *offset=address(&p,x,y,z);return SSX3_GPU_TEXTURE_OK;
}
enum ssx3_gpu_texture_result ssx3_gpu_texture_copy_linear(
    const struct ssx3_gpu_texture_geometry *g,const void *source,size_t source_bytes,
    void *destination,size_t destination_bytes)
{
    struct plan p;
    if (!source || !destination) return SSX3_GPU_TEXTURE_ARGUMENT;
    enum ssx3_gpu_texture_result result=prepare(g,&p);
    if (result!=SSX3_GPU_TEXTURE_OK) return result;
    if (p.source_need>source_bytes || p.destination_need>destination_bytes)
        return SSX3_GPU_TEXTURE_SPAN;
    uintptr_t s=(uintptr_t)source,d=(uintptr_t)destination;
    if (source_bytes>UINTPTR_MAX-s || destination_bytes>UINTPTR_MAX-d)
        return SSX3_GPU_TEXTURE_OVERFLOW;
    if (s<d+destination_bytes && d<s+source_bytes) return SSX3_GPU_TEXTURE_OVERLAP;
    const unsigned char *src=source;unsigned char *dst=destination;size_t linear=0;
    if(p.g.layout==SSX3_GPU_TEXTURE_LINEAR){
        size_t row=(size_t)p.g.width*p.g.texel_bytes;
        for(uint32_t z=0;z<p.g.depth;z++)for(uint32_t y=0;y<p.g.height;y++){
            memcpy(dst+linear,src+(size_t)z*p.g.slice_pitch+(size_t)y*p.g.row_pitch,row);
            linear+=row;
        }
    }else{
        /* Deposit each axis in the same bit order as address(), then advance
         * each deposited coordinate by unsigned masked addition. */
        size_t mask[3]={0,0,0};unsigned target=0;
        for(unsigned bit=0;bit<30u;bit++)for(unsigned axis=0;axis<3u;axis++)
            if(bit<p.bits[axis])mask[axis]|=(size_t)1u<<target++;
        size_t zoff=0;
        for(uint32_t z=0;z<p.g.depth;z++){
            size_t yoff=0;
            for(uint32_t y=0;y<p.g.height;y++){
                size_t xoff=0,base=zoff|yoff;
                for(uint32_t x=0;x<p.g.width;x++){
                    memcpy(dst+linear,src+(base|xoff)*p.g.texel_bytes,p.g.texel_bytes);
                    linear+=p.g.texel_bytes;
                    xoff=(xoff-mask[0])&mask[0];
                }
                yoff=(yoff-mask[1])&mask[1];
            }
            zoff=(zoff-mask[2])&mask[2];
        }
    }
    return SSX3_GPU_TEXTURE_OK;
}


/* Limited-range BT.601 integer approximation; caller selects this only for
 * a format and enabled conversion actually represented by its device state. */
enum ssx3_gpu_texture_result ssx3_gpu_texture_yuy2_rgba(
 uint32_t width,uint32_t height,size_t pitch,const void *source,size_t source_bytes,
 void *destination,size_t destination_bytes){
 if(!source||!destination||!width||!height||(width&1u))return SSX3_GPU_TEXTURE_ARGUMENT;
 if((uint64_t)width*2u>SIZE_MAX||(size_t)width>SIZE_MAX/4u/height)return SSX3_GPU_TEXTURE_OVERFLOW;
 size_t row=(size_t)width*2u,out=(size_t)width*height*4u;
 if(pitch<row||(pitch&1u))return SSX3_GPU_TEXTURE_PITCH;
 if(height>1u&&pitch>(SIZE_MAX-row)/(height-1u))return SSX3_GPU_TEXTURE_OVERFLOW;
 size_t in=(size_t)(height-1u)*pitch+row;
 if(source_bytes<in||destination_bytes<out)return SSX3_GPU_TEXTURE_SPAN;
 uintptr_t a=(uintptr_t)source,b=(uintptr_t)destination;
 if(a>UINTPTR_MAX-in||b>UINTPTR_MAX-out)return SSX3_GPU_TEXTURE_OVERFLOW;
 if(a<b+out&&b<a+in)return SSX3_GPU_TEXTURE_OVERLAP;
 const unsigned char *src=source;unsigned char *dst=destination;
 for(uint32_t y=0;y<height;y++){
  uint32_t x=0;
#if defined(__SSE2__)
  const __m128i cr=_mm_set_epi16(409,298,409,298,409,298,409,298),cg=_mm_set_epi16(-100,298,-100,298,-100,298,-100,298);
  const __m128i cb=_mm_set_epi16(516,298,516,298,516,298,516,298),cv=_mm_set_epi16(0,-208,0,-208,0,-208,0,-208);
  const __m128i bias=_mm_set1_epi32(128),zero=_mm_setzero_si128(),alpha=_mm_set1_epi8((char)255);
  for(;width-x>=4u;x+=4u){
   const unsigned char *p=src+(size_t)y*pitch+(size_t)x*2u;
   int c0=(int)p[0]-16,c1=(int)p[2]-16,c2=(int)p[4]-16,c3=(int)p[6]-16;
   int u0=(int)p[1]-128,v0=(int)p[3]-128,u1=(int)p[5]-128,v1=(int)p[7]-128;
   __m128i cu=_mm_set_epi16(u1,c3,u1,c2,u0,c1,u0,c0);
   __m128i cpv=_mm_set_epi16(v1,c3,v1,c2,v0,c1,v0,c0);
   __m128i vs=_mm_set_epi16(0,v1,0,v1,0,v0,0,v0);
   __m128i rr=_mm_srai_epi32(_mm_add_epi32(_mm_madd_epi16(cpv,cr),bias),8);
   __m128i gg=_mm_srai_epi32(_mm_add_epi32(_mm_add_epi32(_mm_madd_epi16(cu,cg),_mm_madd_epi16(vs,cv)),bias),8);
   __m128i bb=_mm_srai_epi32(_mm_add_epi32(_mm_madd_epi16(cu,cb),bias),8);
   rr=_mm_packus_epi16(_mm_packs_epi32(rr,zero),zero);
   gg=_mm_packus_epi16(_mm_packs_epi32(gg,zero),zero);
   bb=_mm_packus_epi16(_mm_packs_epi32(bb,zero),zero);
   __m128i rg=_mm_unpacklo_epi8(rr,gg),ba=_mm_unpacklo_epi8(bb,alpha);
   _mm_storeu_si128((__m128i *)(dst+((size_t)y*width+x)*4u),_mm_unpacklo_epi16(rg,ba));
  }
#endif
  for(;x<width;x+=2u){
   const unsigned char *p=src+(size_t)y*pitch+(size_t)x*2u;
   int u=(int)p[1]-128,v=(int)p[3]-128;
   for(unsigned k=0;k<2;k++){
    int c=(int)p[2*k]-16;
    int value[3]={298*c+409*v+128,298*c-100*u-208*v+128,298*c+516*u+128};
    unsigned char *q=dst+((size_t)y*width+x+k)*4u;
    for(unsigned j=0;j<3;j++)q[j]=(unsigned char)(value[j]<=0?0:value[j]>=65280?255:value[j]>>8);
    q[3]=255;
   }
  }
 }
 return SSX3_GPU_TEXTURE_OK;
}
