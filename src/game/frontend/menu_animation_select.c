#include "frontend/menu_animation_select.h"
#include <string.h>
enum ssx3_menu_animation_select_result ssx3_menu_animation_select(
    const struct ssx3_menu_animation_catalog *catalog,size_t selection,uint32_t flags,
    struct ssx3_game_random *random,uint32_t *animation)
{
    if(!catalog||!random||!animation||!catalog->selections||
       selection>=catalog->selection_count)return SSX3_MENU_ANIMATION_INVALID;
    const struct ssx3_menu_animation_selection *s=&catalog->selections[selection];
    if(s->first<0 || s->count<0 || (size_t)s->first>catalog->choice_count ||
       (size_t)s->count>catalog->choice_count-(size_t)s->first ||
       (s->count && !catalog->choices))return SSX3_MENU_ANIMATION_INVALID;
    const struct ssx3_menu_animation_choice *choices=catalog->choices;
    size_t first=(size_t)s->first,count=(size_t)s->count;
    if(count==1){*animation=choices[first].animation;return SSX3_MENU_ANIMATION_SELECTED;}
    uint32_t sum=0;
    for(size_t i=0;i<count;i++)if((choices[first+i].flags&flags)==flags)
        sum+=choices[first+i].weight;
    uint32_t draw=ssx3_game_random_next(random);
    if(!sum)return SSX3_MENU_ANIMATION_DIVIDE_BY_ZERO;
    uint32_t remaining=draw%sum;
    for(size_t i=0;i<count;i++)if((choices[first+i].flags&flags)==flags) {
        remaining-=choices[first+i].weight;
        int32_t signed_remaining;memcpy(&signed_remaining,&remaining,sizeof signed_remaining);
        if(signed_remaining<=0){*animation=choices[first+i].animation;return SSX3_MENU_ANIMATION_SELECTED;}
    }
    /* Original falls back to the last entry after the admitted nonempty span. */
    if(!count)return SSX3_MENU_ANIMATION_INVALID;
    *animation=choices[first+count-1].animation;
    return SSX3_MENU_ANIMATION_SELECTED;
}
