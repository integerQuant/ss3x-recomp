#include "frontend/lodge/brag_player.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/selector.h"
#include <string.h>
/* 9A060 writes the readiness byte then invokes the actual +1C disabled
 * operation on each real selector. B9CE0 publishes that flag directly. */
void ssx3_fe_brag_player_set_ready(struct ssx3_fe_brag_player *p,uint8_t ready)
{
 if(!p)return;p->ready=ready;
 for(unsigned i=0;i<8;i++)if(p->selectors[i]){
  struct ssx3_ui_object *o=&p->selectors[i]->object;
  o->flags=(o->flags&~UINT32_C(0x20))|(ready?UINT32_C(0x20):0);
 }
}
int ssx3_fe_brag_player_find(const struct ssx3_fe_brag_player *p,const struct ssx3_ui_object *o)
{
 if(!p)return -1;for(unsigned i=0;i<8;i++)if(p->selectors[i]&&&p->selectors[i]->object==o)return (int)i;return -1;
}
/* 9ABC0 colors only admitted rows, using live menu selection and selector
 * value. Three original colors are exact binary32 bit patterns. */
void ssx3_fe_brag_player_refresh(struct ssx3_fe_brag_player *p)
{
 if(!p||!p->menu)return;
 static const uint32_t selected[4]={0x3f800000,0x3f800000,0x3f800000,0x3f800000};
 static const uint32_t on[4]={0x3f800000,0x3f179798,0x3d30b0b1,0};
 static const uint32_t off[4]={0x3f800000,0x3e149495,0x3ce0e0e1,0x3ca0a0a1};
 for(unsigned i=0;i<8;i++){uint32_t bit=i==7?UINT32_C(0xffffff80):(UINT32_C(1)<<i);
  if(p->selectors[i]&&(p->row_mask&bit)){
  struct ssx3_ui_selector *s=p->selectors[i];uint32_t value=s->selected<s->count?s->entries[s->selected].value:0;
  memcpy(s->object.color,i==p->menu->selected_index?selected:value?on:off,sizeof selected);
  }}
}
