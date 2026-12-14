#ifndef SSX3_NATIVE_UI_SCROLLBAR_H
#define SSX3_NATIVE_UI_SCROLLBAR_H
#include "frontend/ui_object.h"
/* 1A95B0's actual node. Track/thumb are owned by this object; arrows and
 * additional adornments are live borrowed UI nodes. Source class loading
 * transfers the two owned children before publishing the node. */
struct ssx3_ui_scrollbar {
 struct ssx3_ui_object object;
 struct ssx3_ui_object *track,*thumb,*previous_arrow,*next_arrow,*extra;
 uint32_t full_track_mode;
 char previous_event[25],next_event[27];
 int32_t first,visible,total;
};
void ssx3_ui_scrollbar_construct(struct ssx3_ui_scrollbar *,struct ssx3_ui_screen *,const float initial[3]);
void ssx3_ui_scrollbar_close(struct ssx3_ui_scrollbar *);
/* 1AF980. The owner admits live nodes whose +20/+4C/+50 virtuals are
 * the native base visibility and parameter operations; error retains all
 * preceding event/state changes. Child loading and reparenting remain to join. */
int ssx3_ui_scrollbar_update_checked(struct ssx3_ui_scrollbar *,int32_t first,int32_t visible,int32_t total,int *native_error);
#endif
