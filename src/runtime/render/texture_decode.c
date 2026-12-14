/*
 * S3TC Texture Decompression
 *
 * Copyright (c) 2020 Wilhelm Kovatch
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL
 * THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include "runtime/render/texture_decode.h"
#include <stdint.h>
#include <string.h>
/* Source: xemu f9b14039e5bb56ae2d8f028e31e7cc19f13f7e12
 * hw/xbox/nv2a/pgraph/s3tc.c, SHA256bf25e6ffa9cf1c3620b974cf638f9838ea298223d0fa7f1c73910fa761fc9c4a.
 * https://github.com/xemu-project/xemu/blob/f9b14039e5bb56ae2d8f028e31e7cc19f13f7e12/hw/xbox/nv2a/pgraph/s3tc.c
 * Physicallines28-62 colour scaling/floor interpolation;93-165 DXT1/3/5.
 * MITcopyright/license retained above. Added bounded preflight, copied block
 * and explicit little-endian extraction rather than unaligned native casts.
 */
static uint16_t le16(const unsigned char *p) {
    return (uint16_t)((unsigned)p[0] | (unsigned)p[1]<<8);
}
static uint32_t le32(const unsigned char *p) {
    return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}
static void colours(uint16_t c0,uint16_t c1,unsigned transparent,unsigned char p[4][4]) {
    const uint16_t c[2]={c0,c1};
    for(unsigned i=0;i<2;i++) {
        p[i][0]=(unsigned char)(((c[i]>>11)&31u)*255u/31u);
        p[i][1]=(unsigned char)(((c[i]>>5)&63u)*255u/63u);
        p[i][2]=(unsigned char)((c[i]&31u)*255u/31u);p[i][3]=255;
    }
    for(unsigned component=0;component<3;component++) {
        if(transparent) {
            p[2][component]=(unsigned char)((p[0][component]+p[1][component])/2u);
            p[3][component]=0;
        } else {
            p[2][component]=(unsigned char)((2u*p[0][component]+p[1][component])/3u);
            p[3][component]=(unsigned char)((p[0][component]+2u*p[1][component])/3u);
        }
    }
    p[2][3]=255;p[3][3]=(unsigned char)(transparent?0:255);
}
enum ssx3_gpu_decode_result ssx3_gpu_texture_decode_block(
    unsigned format,const void *block,size_t block_bytes,
    void *rgba,size_t rgba_bytes,size_t row_stride)
{
    if(!block || !rgba) return SSX3_GPU_DECODE_ARGUMENT;
    if(format!=SSX3_GPU_DXT1 && format!=SSX3_GPU_DXT3 && format!=SSX3_GPU_DXT5)
        return SSX3_GPU_DECODE_UNSUPPORTED;
    if(row_stride<16u || row_stride%4u) return SSX3_GPU_DECODE_STRIDE;
    if(row_stride>(SIZE_MAX-16u)/3u) return SSX3_GPU_DECODE_OVERFLOW;
    size_t need=format==SSX3_GPU_DXT1?8u:16u;
    if(block_bytes<need || rgba_bytes<3u*row_stride+16u) return SSX3_GPU_DECODE_SPAN;
    uintptr_t source=(uintptr_t)block,destination=(uintptr_t)rgba;
    if(block_bytes>UINTPTR_MAX-source || rgba_bytes>UINTPTR_MAX-destination)
        return SSX3_GPU_DECODE_OVERFLOW;
    if(source<destination+rgba_bytes && destination<source+block_bytes)
        return SSX3_GPU_DECODE_OVERLAP;
    unsigned char copied[16]={0},palette[4][4],decoded[64];
    memcpy(copied,block,need);
    const unsigned char *colour=copied+(format==SSX3_GPU_DXT1?0:8);
    uint16_t c0=le16(colour),c1=le16(colour+2);
    colours(c0,c1,format==SSX3_GPU_DXT1 && c0<=c1,palette);
    uint32_t indices=le32(colour+4);
    unsigned char alpha[8]={0};uint64_t alpha_indices=0;
    if(format==SSX3_GPU_DXT5) {
        unsigned a0=copied[0],a1=copied[1];alpha[0]=(unsigned char)a0;alpha[1]=(unsigned char)a1;
        if(a0>a1) {
            for(unsigned i=2;i<8;i++) alpha[i]=(unsigned char)(((8u-i)*a0+(i-1u)*a1)/7u);
        } else {
            for(unsigned i=2;i<6;i++) alpha[i]=(unsigned char)(((6u-i)*a0+(i-1u)*a1)/5u);
            alpha[6]=0;alpha[7]=255;
        }
        for(unsigned i=0;i<6;i++) alpha_indices|=(uint64_t)copied[2+i]<<(8u*i);
    }
    for(unsigned i=0;i<16;i++) {
        unsigned index=(indices>>(2u*i))&3u;
        memcpy(decoded+i*4u,palette[index],4);
        if(format==SSX3_GPU_DXT3)
            decoded[i*4u+3]=(unsigned char)(((copied[i/2u]>>(4u*(i%2u)))&15u)*17u);
        else if(format==SSX3_GPU_DXT5)
            decoded[i*4u+3]=alpha[(alpha_indices>>(3u*i))&7u];
    }
    for(unsigned row=0;row<4;row++) memcpy((unsigned char *)rgba+row*row_stride,decoded+row*16u,16);
    return SSX3_GPU_DECODE_OK;
}

/* Same pinned primary s3tc_decompress_2d, physical lines 211-239:
 * j-major/i-minor block_index = j*num_blocks_x+i and packed RGBA8 rows.
 * We deliberately restrict to complete 4x4 edge blocks and packed output.
 * All provided extents and every grid/output arithmetic operation are checked
 * before writes. Copied native input remains a caller lifetime contract.
 */
enum ssx3_gpu_decode_result ssx3_gpu_texture_decode_2d(
    unsigned format, size_t width, size_t height,
    const void *blocks, size_t block_bytes,
    void *rgba, size_t rgba_bytes, size_t row_stride)
{
    if (!blocks || !rgba) return SSX3_GPU_DECODE_ARGUMENT;
    if (format != SSX3_GPU_DXT1 && format != SSX3_GPU_DXT3 && format != SSX3_GPU_DXT5)
        return SSX3_GPU_DECODE_UNSUPPORTED;
    if (width < 4 || height < 4 || width % 4 || height % 4)
        return SSX3_GPU_DECODE_UNSUPPORTED;
    if (width > SIZE_MAX / 4) return SSX3_GPU_DECODE_OVERFLOW;
    size_t row_bytes = width * 4;
    if (row_stride != row_bytes) return SSX3_GPU_DECODE_STRIDE;
    if (height > SIZE_MAX / row_bytes) return SSX3_GPU_DECODE_OVERFLOW;
    size_t output_need = height * row_bytes;
    size_t nx = width / 4, ny = height / 4;
    size_t block_size = format == SSX3_GPU_DXT1 ? 8 : 16;
    if (ny > SIZE_MAX / nx) return SSX3_GPU_DECODE_OVERFLOW;
    size_t count = nx * ny;
    if (count > SIZE_MAX / block_size) return SSX3_GPU_DECODE_OVERFLOW;
    size_t source_need = count * block_size;
    if (block_bytes < source_need || rgba_bytes < output_need)
        return SSX3_GPU_DECODE_SPAN;
    uintptr_t source = (uintptr_t)blocks, destination = (uintptr_t)rgba;
    if (block_bytes > UINTPTR_MAX - source || rgba_bytes > UINTPTR_MAX - destination)
        return SSX3_GPU_DECODE_OVERFLOW;
    if (source < destination + rgba_bytes && destination < source + block_bytes)
        return SSX3_GPU_DECODE_OVERLAP;
    for (size_t j = 0; j < ny; j++) {
        for (size_t i = 0; i < nx; i++) {
            unsigned char copied[16], tile[64];
            size_t index = j * nx + i;
            memcpy(copied, (const unsigned char *)blocks + index * block_size, block_size);
            /* Known format, complete disjoint local arrays and stride 16 make
             * unchanged block helper total here; no fallible operation remains. */
            (void)ssx3_gpu_texture_decode_block(format, copied, block_size, tile, sizeof tile, 16);
            size_t offset = j * 4 * row_bytes + i * 16;
            for (size_t row = 0; row < 4; row++)
                memcpy((unsigned char *)rgba + offset + row * row_bytes, tile + row * 16, 16);
        }
    }
    return SSX3_GPU_DECODE_OK;
}

/* ADDITIVE edge wrapper. Primary xemu f9b14039… s3tc.c physically211-238
 * rounds source dimensions up to4, then write_block_to_texture physically
 *74-98 copies only x<width/y<height pixels. Complete blocks remain mandatory;
 * old block and decode_2d functions above/below are not altered. */
enum ssx3_gpu_decode_result ssx3_gpu_texture_decode_2d_edges(
    unsigned format,size_t width,size_t height,const void *blocks,size_t block_bytes,
    void *rgba,size_t rgba_bytes,size_t row_stride)
{
    if(!blocks || !rgba || !width || !height)return SSX3_GPU_DECODE_ARGUMENT;
    if(format!=SSX3_GPU_DXT1 && format!=SSX3_GPU_DXT3 && format!=SSX3_GPU_DXT5)
        return SSX3_GPU_DECODE_UNSUPPORTED;
    if(width>SIZE_MAX/4)return SSX3_GPU_DECODE_OVERFLOW;
    size_t row_bytes=width*4;
    if(row_stride!=row_bytes)return SSX3_GPU_DECODE_STRIDE;
    if(height>SIZE_MAX/row_bytes)return SSX3_GPU_DECODE_OVERFLOW;
    size_t output_need=height*row_bytes;
    size_t nx=width/4+(width%4!=0),ny=height/4+(height%4!=0);
    if(ny>SIZE_MAX/nx)return SSX3_GPU_DECODE_OVERFLOW;
    size_t count=nx*ny,block_size=format==SSX3_GPU_DXT1?8:16;
    if(count>SIZE_MAX/block_size)return SSX3_GPU_DECODE_OVERFLOW;
    size_t source_need=count*block_size;
    if(block_bytes<source_need || rgba_bytes<output_need)return SSX3_GPU_DECODE_SPAN;
    uintptr_t s=(uintptr_t)blocks,d=(uintptr_t)rgba;
    if(block_bytes>UINTPTR_MAX-s || rgba_bytes>UINTPTR_MAX-d)return SSX3_GPU_DECODE_OVERFLOW;
    if(s<d+rgba_bytes && d<s+block_bytes)return SSX3_GPU_DECODE_OVERLAP;
    for(size_t y=0;y<ny;y++)for(size_t x=0;x<nx;x++){
        unsigned char copied[16],tile[64];
        memcpy(copied,(const unsigned char *)blocks+(y*nx+x)*block_size,block_size);
        /* Known format, local complete/disjoint buffers, fixed stride: total. */
        (void)ssx3_gpu_texture_decode_block(format,copied,block_size,tile,sizeof tile,16);
        size_t rows=height-y*4;if(rows>4)rows=4;
        size_t pixels=width-x*4;if(pixels>4)pixels=4;
        for(size_t row=0;row<rows;row++)
            memcpy((unsigned char *)rgba+(y*4+row)*row_bytes+x*16,tile+row*16,pixels*4);
    }
    return SSX3_GPU_DECODE_OK;
}
