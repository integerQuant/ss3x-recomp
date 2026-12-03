#ifndef SSX3_NATIVE_PLAYER_RAIL_COEFFICIENTS_H
#define SSX3_NATIVE_PLAYER_RAIL_COEFFICIENTS_H
#include <stddef.h>
struct ssx3_player_rail_process {float basis[16];};
/* 224A80 process initialization; owner retains mutable original basis. */
void ssx3_player_rail_process_initialize(struct ssx3_player_rail_process *);
/* 1D9CD0 builds one cubic from four actual rail-node positions using the
 * process-owned 224Axx basis. Only XYZ enter this calculation. */
void ssx3_player_rail_coefficients(const float basis[16],const float a[4],
 const float b[4],const float c[4],const float d[4],float out[16]);
/* 1DAC50 / 1DB110 build all count-1 real segments from admitted nodes. */
int ssx3_player_rail_build_curves(const struct ssx3_player_rail_process *,
 const float (*positions)[4],size_t count,float (*curves)[16]);
#endif
