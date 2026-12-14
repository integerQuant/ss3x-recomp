#include "rendering/commands/clear_producer.h"
#include "rendering/renderer/owner.h"
#include "rendering/scene/camera.h"
#include "services/numeric/renderer_numeric.h"
#include <stdlib.h>
#include <string.h>
int ssx3_renderer_clear_pools_open(struct ssx3_renderer *r)
{
 if (r->clear_pools[0] || r->clear_pools[1]) return 0;
 struct ssx3_clear_command *p=calloc(12,sizeof *p);
 if (!p) return 0;
 for (unsigned i=0;i<12;i++) p[i].base.ops=&ssx3_clear_command_ops;
 r->clear_pools[0]=p;r->clear_pools[1]=p+6;
 return 1;
}
void ssx3_renderer_clear_pools_close(struct ssx3_renderer *r)
{
 free(r->clear_pools[0]);r->clear_pools[0]=r->clear_pools[1]=NULL;
 r->clear_cursor=NULL;
}
void ssx3_renderer_clear_pool_reset(struct ssx3_renderer *r,unsigned bank)
{ r->clear_cursor=r->clear_pools[bank]; }
int ssx3_renderer_clear_backing_available(struct ssx3_renderer *r)
{ return r->clear_cursor<r->clear_pools[0]+12; }
struct ssx3_command_record *ssx3_native_produce_clear(struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const float color[4])
{
 if (!ssx3_renderer_clear_backing_available(r)) {ssx3_renderer_native_fail(r);return NULL;}
 /* The source mutates the actual current draw-state before copying color. */
 struct ssx3_render_state *current=r->current_draw_state;
 uint32_t mode=(current->sort_mode&~0x01000000u)|0x02000000u;
 uint32_t key=((uint32_t)(int32_t)r->target_sort_id<<8)|1u;
 key<<=5;mode^=(key^mode)&0x00ffffe0u;current->sort_mode=mode;
 struct ssx3_clear_command *cmd=r->clear_cursor++;
 memcpy(cmd->color,color,sizeof cmd->color);
 struct ssx3_render_state state=*current;
 struct ssx3_command_record *record=ssx3_command_bank_submit(r,banks,&cmd->base,&state);
 if (!record) ssx3_renderer_native_fail(r);
 return record;
}

/* 1C0A10. One native allocation preserves the original overlapping bank
 * backing. Camera stack and pool lifetimes are admitted by the real owner. */
int ssx3_renderer_default_target_pools_open(struct ssx3_renderer *r)
{
 if (r->default_target_pools[0] || r->default_target_pools[1]) return 0;
 struct ssx3_target_command *p=calloc(14,sizeof *p);if (!p) return 0;
 for (unsigned i=0;i<14;i++) p[i].base.ops=&ssx3_default_target_command_ops;
 r->default_target_pools[0]=p;r->default_target_pools[1]=p+7;
 return 1;
}
void ssx3_renderer_default_target_pools_close(struct ssx3_renderer *r)
{
 free(r->default_target_pools[0]);r->default_target_pools[0]=r->default_target_pools[1]=NULL;
 r->default_target_cursor=NULL;
}
void ssx3_renderer_default_target_pool_reset(struct ssx3_renderer *r,unsigned bank)
{ r->default_target_cursor=r->default_target_pools[bank]; }
int ssx3_native_produce_default_target(struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if (r->default_target_cursor>=r->default_target_pools[0]+14) {ssx3_renderer_native_fail(r);return 0;}
 ssx3_renderer_restore_saved_state(r,&r->previous_saved_render_state);
 struct ssx3_render_state *current=r->current_draw_state;
 uint32_t mode=(current->sort_mode&~0x01000000u)|0x02000000u;
 uint32_t key=((uint32_t)(int32_t)r->target_sort_id<<8)|0xc8u;
 key<<=5;mode^=(key^mode)&0x00ffffe0u;current->sort_mode=mode;
 struct ssx3_target_command *cmd=r->default_target_cursor++;
 struct ssx3_render_state state=*current;
 if (!ssx3_command_bank_submit(r,banks,&cmd->base,&state)) {ssx3_renderer_native_fail(r);return 0;}
 r->target_sort_id=-1;
 ssx3_renderer_pop_camera(r);
 return 1;
}

int ssx3_native_produce_texture_target(struct ssx3_renderer *r,struct ssx3_command_banks *banks,int32_t selector,int border)
{
 if(!r||!banks||!r->owner||!r->owner->display_mode||!r->camera||!r->current_draw_state||selector<0)return 0;
 if(!r->texture_target_pools[0]||!r->texture_target_cursor||r->texture_target_cursor>=r->texture_target_pools[0]+14)return 0;
 if(r->camera<r->owner->cameras||r->camera>=r->owner->cameras+3)return 0;
 r->previous_saved_render_state=*r->current_draw_state;
 struct ssx3_camera_state *previous=r->camera;memcpy(previous+1,previous,sizeof *previous);r->camera=previous+1;r->matrix_dirty=1;
 float inset=border?2.0f:0.0f;float extent=ssx3_native_original_sub_f32(128.0f,ssx3_native_original_add_f32(inset,inset));
 float viewport[4]={inset,inset,extent,extent};
 if(!ssx3_renderer_set_camera_viewport(r,viewport,0))goto failed;
 ssx3_renderer_set_orthographic(r,-1.0f,-1.0f,2.0f,2.0f,1.0f,10000.0f,0,0);
 if(r->native_error)goto failed;
 r->target_sort_id=(int16_t)selector;
 struct ssx3_render_state *state=r->current_draw_state;
 uint32_t mode=(state->sort_mode&~0x01000000u)|0x02000000u;
 uint32_t key=((uint32_t)(int32_t)r->target_sort_id<<8)<<5;
 mode^=(key^mode)&0x00ffffe0u;state->sort_mode=mode;
 struct ssx3_target_command *cmd=r->texture_target_cursor++;cmd->texture_slot=NULL;cmd->captured_target=NULL;
 struct ssx3_render_state snapshot=*state;
 if(!ssx3_command_bank_submit_target(r,banks,&cmd->base,&snapshot,selector,&cmd->captured_target))goto failed;
 return 1;
failed:
 ssx3_renderer_restore_saved_state(r,&r->previous_saved_render_state);ssx3_renderer_pop_camera(r);r->target_sort_id=-1;return 0;
}
