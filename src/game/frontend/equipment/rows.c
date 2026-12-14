#include "frontend/equipment/rows.h"
#include "frontend/equipment/profile.h"
#include "frontend/equipment/bolt_equipment.h"
#include "frontend/ui/object.h"
#include "frontend/ui/text.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/first_state_context.h"
#include <errno.h>
#include <string.h>

int ssx3_equipment_row_update(struct ssx3_bolt_equipment *equipment,size_t index,int buy_mode,
 int32_t credit,struct ssx3_ui_object *row,struct ssx3_ui_object *checkbox,
 const struct ssx3_ui_textures *textures,const struct ssx3_ui_text_globals *globals,
 int32_t *delta,int *error)
{
 if(!error)return 0;*error=0;
 if(!equipment||!equipment->admitted||!equipment->catalog||!textures||!globals||!delta||
    index>=equipment->catalog->record_count){*error=EINVAL;return 0;}
 const struct ssx3_bolt_detail *detail=&equipment->catalog->details[index];
 int32_t identifier=equipment->catalog->records[index].equipment_id;
 if(!detail->names[0]||identifier<0||(size_t)identifier>=equipment->reverse_count){*error=EINVAL;return 0;}
 int16_t slot=equipment->reverse[identifier];
 if(slot<0||(size_t)slot>=equipment->count){*error=EINVAL;return 0;}
 int group=(detail->flags&0x20u)!=0;const char *image=NULL;
 *delta=-99999;
 if(group)image="empty box";
 else if(buy_mode)image=credit<ssx3_native_equipment_record_price(detail)?"dollarred":"dollargreen";
 else {
  int accepted=0;*error=ssx3_native_equipment_profile_preview(equipment,identifier,delta,&accepted);
  if(*error)return 0;
  if(accepted)image=(equipment->entries[slot].attributes&4u)?"checkbox":"empty box";
 }
 if(row){
  if(!row->definition||row->definition->node_kind!=7){*error=EINVAL;return 0;}
  struct ssx3_ui_text *text=(void *)row;
  if(group){text->text_key=ssx3_ui_name_id(detail->names[0]);row->flags&=~UINT32_C(4);}
  else {size_t n=strlen(detail->names[0]);if(n>1023){*error=EOVERFLOW;return 0;}
   uint16_t wide[1024];for(size_t i=0;i<=n;i++)wide[i]=(unsigned char)detail->names[0][i];
   text->text_key=0;if(!ssx3_ui_text_set_wide(text,wide,n,&globals->separator,error))return 0;}
  ssx3_ui_object_set_visible(row,1);
 }
 if(checkbox){
  if(!checkbox->definition||checkbox->definition->node_kind!=1){*error=EINVAL;return 0;}
  struct ssx3_ui_sprite *sprite=(void *)checkbox;
  if(image){sprite->fallback_texture_selector=-1;ssx3_ui_sprite_set_texture(sprite,textures,ssx3_ui_name_id(image));}
  ssx3_ui_object_set_visible(checkbox,image&&sprite->texture);
 }
 return 1;
}
