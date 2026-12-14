#include "frontend/equipment_view.h"
#include "frontend/equipment_catalog.h"
#include "frontend/ui_menu.h"
#include <errno.h>
#include <limits.h>
#include <string.h>

int ssx3_equipment_view_refresh(struct ssx3_equipment_view *v,int32_t category)
{
 if(!v||!v->equipment)return EINVAL;
 return ssx3_native_equipment_catalog_list(v->equipment,category,v->buy_mode,
  v->type_filter,v->entries,0x20d,&v->count);
}
int ssx3_equipment_view_open(struct ssx3_equipment_view *v,struct ssx3_bolt_equipment *equipment,
 int buy_mode,int32_t type_filter)
{
 if(!v||!equipment||!equipment->admitted||!equipment->catalog)return EINVAL;
 if(equipment->catalog->borrowers==UINT_MAX)return EOVERFLOW;
 memset(v,0,sizeof *v);v->equipment=equipment;v->buy_mode=!!buy_mode;v->type_filter=type_filter;
 v->categories[0]=-1;int error=ssx3_equipment_view_refresh(v,-1);
 if(error){memset(v,0,sizeof *v);return error;}
 ++equipment->catalog->borrowers;return 0;
}
void ssx3_equipment_view_close(struct ssx3_equipment_view *v)
{
 if(v&&v->equipment){--v->equipment->catalog->borrowers;memset(v,0,sizeof *v);}
}
int ssx3_equipment_view_prepare_back(struct ssx3_equipment_view *v,int *nested)
{
 if(!v||!nested||v->depth<0||v->depth>=20)return EINVAL;
 *nested=v->depth>0;
 return *nested?ssx3_equipment_view_refresh(v,v->categories[v->depth-1]):0;
}
int ssx3_equipment_view_query_select(const struct ssx3_equipment_view *v,const struct ssx3_ui_menu *menu,
 const int32_t deltas[6],int32_t points,uint32_t *answer)
{
 if(!v||!v->equipment||!menu||!deltas||!answer)return EINVAL;
 unsigned selected=menu->selected_index;
 if(selected>=v->count){*answer=0x110;return 0;}
 size_t n=v->entries[selected];if(n>=v->equipment->catalog->record_count)return EINVAL;
 if((v->equipment->catalog->details[n].flags&0x20u)||v->buy_mode){*answer=0x101;return 0;}
 if(selected<menu->window_start||selected-menu->window_start>=6)return EINVAL;
 uint32_t sum=(uint32_t)points+(uint32_t)deltas[selected-menu->window_start];int32_t signed_sum;
 memcpy(&signed_sum,&sum,sizeof signed_sum);*answer=signed_sum>3392?0x110:0x101;return 0;
}
int ssx3_equipment_view_query(struct ssx3_equipment_view *v,uint32_t code,uint32_t index,uint32_t *answer)
{
 if(!v||!v->equipment||!answer)return EINVAL;
 switch(code){
 case 0:
  *answer=index<v->count?!!(v->equipment->catalog->details[v->entries[index]].flags&4u):0;return 0;
 case 1:*answer=!(index!=0&&v->count!=0&&(int32_t)index>=(int32_t)v->count);return 0;
 case 7:if(v->depth>0){--v->depth;*answer=1;}else *answer=0x101;return 0;
 case 9:*answer=0x100;return 0;
 default:return ENOTSUP;
 }
}

int ssx3_equipment_view_remove(struct ssx3_equipment_view *v,size_t selected,
 struct ssx3_ui_menu *menu,int *removed)
{
 if(!v||!menu||!removed)return EINVAL;*removed=0;
 if(selected>=v->count)return 0;
 memmove(&v->entries[selected],&v->entries[selected+1],(v->count-selected-1)*sizeof v->entries[0]);
 --v->count;v->entries[v->count]=0;
 int window=menu->window_start,index=menu->selected_index;
 if((int)v->count<window+6)window=(int)v->count-6;
 if(window<0)window=0;if((int)v->count<=index)index=(int)v->count-1;
 if(index<0)index=0;menu->window_start=(unsigned char)window;menu->selected_index=(unsigned char)index;
 *removed=1;return 0;
}
