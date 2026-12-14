#include "rendering/commands/command_order.h"
unsigned ssx3_command_order_group(unsigned layered,enum ssx3_render_layer layer,const struct ssx3_render_state *state)
{
 if(!layered)return 0;
 if((state->sort_mode>>26)>=33u)return 3;
 return (unsigned)layer;
}
int ssx3_command_order_compare(const struct ssx3_render_state *a,unsigned ag,const struct ssx3_render_state *b,unsigned bg)
{
 if(ag!=bg)return ag<bg?-1:1;
 return ssx3_render_state_compare(a,b);
}
