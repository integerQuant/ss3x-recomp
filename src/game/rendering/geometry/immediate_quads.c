#include "rendering/geometry/immediate_quads.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/frames/frame.h"
#include "rendering/geometry/stream_types.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/display/widescreen.h"
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

/* EA8D0: the source builds its orthographic transform before allocating the
 * textured 0x3000-byte and color 0xC00-byte CPU backings. Its later timer and
 * owner registration are separate real operations, not performed here. */
int ssx3_immediate_quads_open_backing(struct ssx3_immediate_quads *owner,
 struct ssx3_renderer *renderer)
{
 if(!owner || !renderer || owner->renderer || owner->owned_textured.bytes ||
    owner->owned_color.bytes)return 0;
 owner->renderer=renderer;
 owner->color_vertices=0;owner->textured_vertices=0;owner->texture_change_count=0;
 float matrix[16];
 ssx3_native_original_orthographic(matrix,0.0f,640.0f,480.0f,0.0f,0.0f,1.0f);
 for(unsigned row=0;row<4;row++)for(unsigned col=0;col<4;col++)
  owner->final_rows[row][col]=matrix[col*4+row];
 owner->owned_textured.bytes=malloc(0x3000);
 if(!owner->owned_textured.bytes)return 0;
 owner->owned_textured.size=0x3000;owner->textured_stream=&owner->owned_textured;
 owner->owned_color.bytes=malloc(0xc00);
 if(!owner->owned_color.bytes)return 0;
 owner->owned_color.size=0xc00;owner->color_stream=&owner->owned_color;
 owner->texture_changes=owner->owned_changes;
 return 1;
}

/* EA400 frees the color backing before the textured backing. The owner must
 * first join its timer/actor and all actual readers of these CPU spans. */
void ssx3_immediate_quads_close_backing(struct ssx3_immediate_quads *owner)
{
 if(!owner)return;
 free(owner->owned_color.bytes);free(owner->owned_textured.bytes);
 memset(&owner->owned_color,0,sizeof owner->owned_color);
 memset(&owner->owned_textured,0,sizeof owner->owned_textured);
 owner->color_stream=NULL;owner->textured_stream=NULL;owner->texture_changes=NULL;
 owner->renderer=NULL;
}

static uint32_t pack_color(const float color[4])
{
 uint32_t green=ssx3_native_original_color_component(color[1])&255u;
 uint32_t red=ssx3_native_original_color_component(color[0]);
 uint32_t blue=ssx3_native_original_color_component(color[2])&255u;
 uint32_t alpha=ssx3_native_original_color_component(color[3])&255u;
 return ((((red<<8)|green)<<8|blue)<<8)|alpha;
}

/* 0E9800 writes only the second unused texture coordinate. */
int ssx3_immediate_quads_add_color_points(struct ssx3_immediate_quads *owner,
 const float points[4][2],const float color[4],float depth)
{
 if(!owner || !owner->renderer || !owner->color_stream || !points || !color ||
    owner->color_vertices>124u)return 0;
 struct ssx3_vk_glyph_vertex *v=(struct ssx3_vk_glyph_vertex *)owner->color_stream->bytes+
  owner->color_vertices;
 for(unsigned i=0;i<4;i++) {
  v[i].position[0]=points[i][0];v[i].position[1]=points[i][1];v[i].position[2]=depth;
 }
 uint32_t packed=pack_color(color);
 for(unsigned i=0;i<4;i++) {v[i].color_argb=packed;v[i].uv[1]=0.0f;}
 owner->color_vertices+=4;return 1;
}

/* 0E95F0 produces the same stream from rectangle corners. */
int ssx3_immediate_quads_add_color(struct ssx3_immediate_quads *owner,
 float x0,float y0,float x1,float y1,const float color[4],float depth)
{
 const float points[4][2]={{x0,y0},{x1,y0},{x0,y1},{x1,y1}};
 return ssx3_immediate_quads_add_color_points(owner,points,color,depth);
}

/* 0E9950: null texture continues the previously bound stage; a nonnull
 * resource records a change at this quad's original first vertex. */
int ssx3_immediate_quads_add_textured(struct ssx3_immediate_quads *owner,
 float x0,float y0,float x1,float y1,float u0,float v0,float v1,float u1,
 const float color[4],struct ssx3_native_texture *texture)
{
 if(!owner || !owner->renderer || !owner->textured_stream || !color ||
    owner->textured_vertices>508u ||
    (texture && owner->texture_change_count>=128u))return 0;
 if(texture) {
  struct ssx3_immediate_texture_change *change=&owner->owned_changes[owner->texture_change_count++];
  change->texture=texture;change->first_vertex=owner->textured_vertices;
 }
 struct ssx3_vk_glyph_vertex *v=(struct ssx3_vk_glyph_vertex *)owner->textured_stream->bytes+
  owner->textured_vertices;
 const float x[4]={x0,x1,x0,x1},y[4]={y0,y0,y1,y1};
 for(unsigned i=0;i<4;i++) {
  v[i].position[0]=x[i];v[i].position[1]=y[i];v[i].position[2]=1.0f;
 }
 uint32_t packed=pack_color(color);
 const float u[4]={u0,u1,u0,u1},w[4]={v0,v0,v1,v1};
 for(unsigned i=0;i<4;i++) {v[i].uv[0]=u[i];v[i].uv[1]=w[i];v[i].color_argb=packed;}
 owner->textured_vertices+=4;return 1;
}

/* The two original program pairs are the native line-fog and textured
 * glyph algorithms. The real Vulkan owner copies the four vertices and
 * uniforms before the Source rendezvous returns and owns the fence. */
static int draw_quad(struct ssx3_immediate_quads *owner,
 const struct ssx3_native_stream *stream,uint32_t first,int textured)
{
 struct ssx3_renderer *r=owner->renderer;
 const size_t stride=sizeof(struct ssx3_vk_glyph_vertex);
 struct ssx3_vk_glyph_uniforms u={0};
 memcpy(u.final_transform,owner->final_rows,sizeof u.final_transform);
 memcpy(u.viewport_scale,r->uploaded_viewport_scale,sizeof u.viewport_scale);
 memcpy(u.viewport_bias,r->uploaded_viewport_bias,sizeof u.viewport_bias);
 struct ssx3_vk_runtime_draw_request q={0};
 if(!ssx3_renderer_draw_request(r,&q))return 0;
 q.projection_x_scale=0.0f;q.canvas_x_scale=r->graphics->color_target==r->default_color_target?ssx3_widescreen_scale(q.width,q.height):0.0f;
 q.vertices=stream->bytes+(size_t)first*stride;q.vertex_count=4;
 q.vertex_layout=SSX3_VK_VERTEX_GLYPH;q.glyph_uniforms=&u;
 q.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
 q.fragment_kind=textured?SSX3_VK_FRAGMENT_TEXTURE_MODULATE:SSX3_VK_FRAGMENT_LINE_FOG;
 const struct ssx3_graphics_material_inputs inputs={.count=textured?1u:0u,.stage={0}};
 return ssx3_graphics_queue_draw(r->graphics,&q,&inputs);
}

static int admit_stream(const struct ssx3_native_stream *stream,uint32_t vertices)
{
 return !vertices || (stream && stream->bytes &&
  (uint64_t)vertices*sizeof(struct ssx3_vk_glyph_vertex)<=stream->size);
}

/* 0E9AC0. No frame-bank traversal is synthesized: this is the original
 * immediate clear, draw and present operation on its own Source actor. */
int ssx3_immediate_quads_present(struct ssx3_immediate_quads *owner)
{
 if(!owner || !owner->renderer || !owner->renderer->graphics)return 0;
 struct ssx3_renderer *r=owner->renderer;
 struct ssx3_native_raster *s=&r->graphics->raster;
 if(r->native_error)return 0;
 s->alpha_test=0;
 s->blend_source=VK_BLEND_FACTOR_SRC_ALPHA;
 s->blend_destination=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
 s->depth_compare=VK_COMPARE_OP_LESS_OR_EQUAL;s->depth_write=1;
 s->cull=SSX3_CULL_NONE;s->stencil_requested=1;
 s->stencil.compareOp=VK_COMPARE_OP_ALWAYS;s->stencil.passOp=VK_STENCIL_OP_KEEP;
 if(!ssx3_renderer_frame_device_viewport(r,640,480,0.0f,1.0f))return 0;
 const ssx3_native_graphics_clear clear={.aspects=SSX3_CLEAR_COLOR|SSX3_CLEAR_DEPTH|SSX3_CLEAR_STENCIL,
  .rgba={0,0,0,255},.depth=1.0f,.stencil=0};
 if(!ssx3_renderer_frame_clear_targets(r,&clear))return 0;
 /* Producers admit complete four-vertex strips. The original loop compares
  * by equality, so malformed counts must not become a fabricated success. */
 if((owner->color_vertices&3u)||(owner->textured_vertices&3u))return 0;
 if(!admit_stream(owner->color_stream,owner->color_vertices) ||
    !admit_stream(owner->textured_stream,owner->textured_vertices))return 0;
 struct ssx3_native_stream *stream=owner->color_stream;
 for(uint32_t i=0;i<owner->color_vertices;i+=4)
  if(!draw_quad(owner,stream,i,0))return 0;
 stream=owner->textured_stream;
 uint32_t change=0;
 if(owner->texture_change_count && !owner->texture_changes)return 0;
 for(uint32_t i=0;i<owner->textured_vertices;i+=4) {
  if(change<owner->texture_change_count && owner->texture_changes[change].first_vertex==i) {
   if(!ssx3_graphics_bind_texture(r->graphics,0,owner->texture_changes[change].texture))return 0;
   ++change;
  }
  if(!draw_quad(owner,stream,i,1))return 0;
 }
 atomic_thread_fence(memory_order_seq_cst);
 if(!ssx3_renderer_frame_present(r))return 0;
 owner->color_vertices=0;owner->textured_vertices=0;owner->texture_change_count=0;
 return 1;
}
