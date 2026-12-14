#ifndef SSX3_HOST_MENU_INPUT_H
#define SSX3_HOST_MENU_INPUT_H
#include <stdint.h>
struct ssx3_host_menu_input;
enum ssx3_host_menu_input_kind {SSX3_MENU_UP=1,SSX3_MENU_DOWN,SSX3_MENU_LEFT,SSX3_MENU_RIGHT,SSX3_MENU_ACCEPT,SSX3_MENU_BACK,SSX3_MENU_SETTINGS,SSX3_MENU_POINTER,SSX3_MENU_CLICK,SSX3_MENU_POINTER_BACK,SSX3_MENU_SCROLL};
struct ssx3_host_menu_input_geometry {
 uint32_t window_id,window_width,window_height,drawable_width,drawable_height,source_width,source_height;
 unsigned focused,blocked;
};
struct ssx3_host_menu_input_event {
 enum ssx3_host_menu_input_kind kind;
 int32_t x,y,press_x,press_y,amount;
 uint64_t generation;
 struct ssx3_host_menu_input_geometry geometry;
};
int ssx3_host_menu_input_create(struct ssx3_host_menu_input **);
int ssx3_host_menu_input_destroy(struct ssx3_host_menu_input **);
int ssx3_host_menu_input_configure(struct ssx3_host_menu_input *,const struct ssx3_host_menu_input_geometry *);
int ssx3_host_menu_input_push(struct ssx3_host_menu_input *,const struct ssx3_host_menu_input_event *);
int ssx3_host_menu_input_read(struct ssx3_host_menu_input *,uint64_t,struct ssx3_host_menu_input_event *,unsigned *);
int ssx3_host_menu_input_active(struct ssx3_host_menu_input *,unsigned *,uint64_t *);
int ssx3_host_menu_input_reset(struct ssx3_host_menu_input *);
int ssx3_host_menu_input_map(const struct ssx3_host_menu_input_event *,int32_t,int32_t,float *,float *);
#endif
