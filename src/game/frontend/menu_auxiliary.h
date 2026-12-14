#ifndef SSX3_NATIVE_MENU_AUXILIARY_H
#define SSX3_NATIVE_MENU_AUXILIARY_H
struct ssx3_menu_auxiliary;
struct ssx3_menu_auxiliary_ops {int (*destroy)(struct ssx3_menu_auxiliary **);};
struct ssx3_menu_auxiliary {const struct ssx3_menu_auxiliary_ops *ops;};
#endif
