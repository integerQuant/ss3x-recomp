#ifndef SSX3_NATIVE_SURFACE_PROPERTIES_H
#define SSX3_NATIVE_SURFACE_PROPERTIES_H
#include "physics/world/surface_wake_parameters.h"

enum { SSX3_SURFACE_PROPERTY_COUNT=19 };
/* Scalar material properties reconstructed from12BBA0. Source offsets in
 * field names identify still-unnamed game parameters, not a packed runtime
 * layout. In particular wake values are grouped as a native borrowed view;
 * original flags remain integers and unused source padding is absent. */
struct ssx3_surface_properties {
 float parameter00,parameter04,parameter08,parameter0c;
 float parameter10,parameter14,parameter18,parameter1c;
 float parameter20,parameter24,parameter28,parameter2c;
 float parameter30,parameter34,parameter38,parameter3c,parameter40;
 uint8_t flag44;
 struct ssx3_surface_wake_parameters wake;
 uint32_t word50;
 float parameter54;
 uint32_t word58;
 float parameter5c;
 uint32_t word60,word64;
 float parameter68,parameter6c,parameter70,parameter74;
 uint32_t word78;
 float parameter7c,parameter80;
 uint32_t word88,word8c;
 float curve[4][2];
};
/* Process lifetime authored tuning. Construction snapshots actual scalar
 * values and four curve pairs into independent GameModule-owned rows. */
struct ssx3_surface_properties_tuning {
 struct ssx3_surface_properties rows[SSX3_SURFACE_PROPERTY_COUNT];
};
struct ssx3_surface_properties_cache {
 struct ssx3_surface_properties *rows;
};
void ssx3_surface_properties_tuning_initialize(struct ssx3_surface_properties_tuning *);
/* CC4BC/CC4C9. Fresh zero-initialized or closed cache; errors never publish
 * a row. Real Player/material admission establishes index0..18 once, then
 * consumers borrow the native row directly while its GameModule lives. */
int ssx3_surface_properties_cache_open(struct ssx3_surface_properties_cache *,
 const struct ssx3_surface_properties_tuning *);
/* CC6CD: callers first join actual Player/effect consumers. */
void ssx3_surface_properties_cache_close(struct ssx3_surface_properties_cache *);
#endif
