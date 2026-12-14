#include "platform/common/install.h"
#include "services/game/game_configuration.h"

void ssx3_game_configuration_store(struct ssx3_game_configuration *configuration)
{
 struct ssx3_game_configuration_values value=configuration->current;
 configuration->stored=value;
}
void ssx3_game_configuration_restore(struct ssx3_game_configuration *configuration)
{
 struct ssx3_game_configuration_values value=configuration->stored;
 configuration->current=value;
}
void ssx3_game_configuration_defaults(struct ssx3_game_configuration *configuration,int32_t system_mode)
{
 /* 50750 dispatches directly to the actual 506A0 store. */
 ssx3_game_configuration_store(configuration);
 /* 50730 clears only the two low bits of the second option word. */
 configuration->current.values&=UINT32_C(0xfffffffc);
 ssx3_game_configuration_store(configuration);
 /* 50850 reads the actual process system mode before changing options. */
 uint32_t flags=configuration->current.flags;
 if(system_mode==2)flags=(flags&UINT32_C(0xffdfffff))|UINT32_C(0x00100000);
 else if(system_mode==1)flags=(flags&UINT32_C(0xffefffff))|UINT32_C(0x00200000);
 else flags&=UINT32_C(0xffcfffff);
 flags&=UINT32_C(0xd237ffff);
 configuration->current.values&=UINT32_C(0xff0000ff);
 configuration->current.flags=flags|UINT32_C(0x12000000);
 ssx3_game_configuration_store(configuration);
 /* 506E0 preserves every option bit outside its authenticated masks. */
 flags=configuration->current.flags;
 uint32_t values=configuration->current.values;
 flags=(flags&UINT32_C(0xffff1aaa))|UINT32_C(0x00071aaa);
 values=(values&UINT32_C(0xfffffff7))|4u;
 configuration->current.values=values;
 configuration->current.flags=ssx3_host_language_flags(flags,0);
 ssx3_game_configuration_store(configuration);
}
