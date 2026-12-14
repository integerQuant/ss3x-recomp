#include "player/player_intersect_hint.h"
#include "rendering/renderer_grid_cache.h"
#include <errno.h>
#include <stdlib.h>

int ssx3_player_intersect_hints_construct(struct ssx3_player_intersect_hints *owner)
{
 if(!owner||owner->wall)return EINVAL;
 /* 24320 allocates line and wall independently in this order. Retain the
  * actual first allocation on failure, so retry or owner cleanup consumes
  * it exactly once. */
 if(!owner->line){owner->line=malloc(sizeof *owner->line);if(!owner->line)return ENOMEM;
  owner->line->weak_next=NULL;owner->line->weak_previous=NULL;}
 owner->wall=malloc(sizeof *owner->wall);
 if(!owner->wall)return ENOMEM;
 owner->wall->weak_next=NULL;owner->wall->weak_previous=NULL;
 return 0;
}
void ssx3_player_intersect_hint_clear(struct ssx3_player_intersect_hint *hint)
{
 if(!hint)return;
 if(hint->weak_previous){*hint->weak_previous=hint->weak_next;
  if(hint->weak_next)hint->weak_next->weak_previous=hint->weak_previous;}
 hint->weak_next=NULL;hint->weak_previous=NULL;
 hint->patch=NULL;hint->row=0;hint->column=0;hint->valid=0;hint->detail=0;
}
void ssx3_player_intersect_hint_set(struct ssx3_player_intersect_hint *hint,
 struct ssx3_renderer_grid_patch *patch,uint16_t row,uint16_t column,uint8_t triangle,int32_t detail)
{
 if(!hint||!patch)return;
 ssx3_player_intersect_hint_clear(hint);
 hint->patch=patch;hint->row=row;hint->column=column;hint->valid=triangle;hint->detail=detail;
 hint->weak_next=patch->player_intersect_hints;hint->weak_previous=&patch->player_intersect_hints;
 if(hint->weak_next)hint->weak_next->weak_previous=&hint->weak_next;
 patch->player_intersect_hints=hint;
}
void ssx3_player_intersect_hints_reset(struct ssx3_player_intersect_hints *owner)
{
 ssx3_player_intersect_hint_clear(owner->line);ssx3_player_intersect_hint_clear(owner->wall);
}
void ssx3_player_intersect_hints_close(struct ssx3_player_intersect_hints *owner)
{
 if(!owner)return;
 ssx3_player_intersect_hint_clear(owner->wall);ssx3_player_intersect_hint_clear(owner->line);
 free(owner->wall);free(owner->line);owner->wall=NULL;owner->line=NULL;
}
