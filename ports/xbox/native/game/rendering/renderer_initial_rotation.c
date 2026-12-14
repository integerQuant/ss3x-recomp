#include "rendering/renderer_initial_rotation.h"
#include "rendering/renderer_owner.h"
#include "rendering/renderer_frame.h"

/* 1C5CA0: do all four real bank/stream rotations. The original peak-use
 * statistics have no native game consumer; actual counters and texture
 * selectors remain game state. This operation does not present or execute
 * any records and does not manufacture GPU completion. */
int ssx3_renderer_initialize_rotations(struct ssx3_renderer_owner *owner)
{
 if (!owner || !owner->renderer.current_draw_state) return 0;
 struct ssx3_renderer *r=&owner->renderer;
 r->frame_number=r->source_frame_number=0;
 for (unsigned i=0;i<4;i++)
  if (!ssx3_renderer_frame_rotate_reset_map(r,&owner->commands,0)) return 0;
 r->glyph_draw_count=0;
 r->line_draw_count=0;
 for (unsigned i=0;i<4;i++) r->current_draw_state->texture_id[i]=-1;
 return 1;
}
