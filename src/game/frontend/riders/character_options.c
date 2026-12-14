#include "frontend/riders/character_options.h"
#include <string.h>

void ssx3_character_options_initialize(struct ssx3_character_option out[15],
 const struct ssx3_character_option_catalog *catalog, unsigned mode)
{
 /* The first five groups and group nine are selected by the actual mode;
  * the other groups begin with their source zero values. */
 static const uint8_t defaults[10][6][2] = {
  {{1,3},{0,2},{0,2},{1,2},{0,7},{1,3}},
  {{0,2},{0,2},{1,3},{0,3},{1,2},{0,9}},
  {{1,3},{1,3},{0,2},{0,2},{0,8},{1,3}},
  {{1,2},{0,3},{0,3},{1,2},{0,2},{1,6}},
  {{1,3},{1,2},{0,2},{1,2},{1,10},{1,3}},
  {{0,2},{0,3},{0,2},{0,2},{0,3},{1,7}},
  {{0,2},{0,2},{1,3},{0,3},{1,2},{0,8}},
  {{1,3},{1,2},{0,2},{1,3},{0,9},{0,2}},
  {{1,3},{1,2},{0,3},{1,2},{0,3},{0,10}},
  {{0,2},{1,3},{0,3},{1,3},{1,6},{1,2}}
 };
 unsigned chosen = mode < 9 ? mode : 9;
 memset(out,0,15*sizeof *out);
 for(unsigned i=0;i<6;i++) {
  unsigned slot=i==5?9:i;
  out[slot].kind=defaults[chosen][i][0];
  out[slot].selected=defaults[chosen][i][1];
 }
 for(unsigned i=0;i<15;i++) {
  uint16_t bits=0;
  for(unsigned bit=0;bit<catalog->choice_count[i];bit++)
   bits|=(uint16_t)(UINT32_C(1)<<(bit&31));
  out[i].available=(uint16_t)(bits & UINT16_C(0xfffc) &
    ~(uint16_t)(UINT32_C(1)<<(out[i].selected&31)));
  out[i].unlocked=(uint16_t)(bits & UINT16_C(0xfffc));
 }
}
