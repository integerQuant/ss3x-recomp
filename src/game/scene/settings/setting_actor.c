#include "scene/settings/setting_actor.h"
#include <stdlib.h>
#include <string.h>
void ssx3_scene_setting_actor_initialize(struct ssx3_scene_setting_actor *actor,
 struct ssx3_scene_setting_world *world)
{
 memset(actor,0,sizeof *actor);actor->world=world;
 world->layers=0;world->layer_count=0;
}
static void retire_layers(struct ssx3_scene_setting_actor *actor)
{
 if(actor->slots)for(size_t i=actor->count;i>0;i--)ssx3_scene_setting_channels_close(&actor->slots[i-1]);
 free(actor->slots);free(actor->world->layers);
 actor->slots=0;actor->count=0;actor->world->layers=0;actor->world->layer_count=0;
}
int ssx3_scene_setting_actor_resize(struct ssx3_scene_setting_actor *actor,size_t count)
{
 if(!actor||!actor->world||count>INT32_MAX ||
    count>SIZE_MAX/sizeof *actor->slots || count>SIZE_MAX/sizeof *actor->world->layers)return 0;
 retire_layers(actor);
 actor->count=count;actor->world->layer_count=count;
 if(!count)return 1;
 struct ssx3_scene_setting_channels *slots=calloc(count,sizeof *slots);
 struct ssx3_scene_setting_world_layer *layers=calloc(count,sizeof *layers);
 if(!slots||!layers){free(slots);free(layers);return 0;}
 actor->slots=slots;
 actor->world->layers=layers;
 return 1;
}
int ssx3_scene_setting_actor_transfer(struct ssx3_scene_setting_actor *actor,
 uint32_t resource_id,const uint8_t *bytes,size_t length)
{
 if(!actor||!actor->world||!actor->slots)return 0;
 uint32_t index=resource_id&0xffu;
 if((size_t)index>=actor->count)return 0;
 struct ssx3_scene_setting_channels replacement={0};
 if(!ssx3_scene_setting_channels_open(&replacement,bytes,length))return 0;
 ssx3_scene_setting_channels_close(&actor->slots[index]);
 actor->slots[index]=replacement;
 actor->world->layers[index]=actor->slots[index].layer;
 return 1;
}
int ssx3_scene_setting_actor_remove(struct ssx3_scene_setting_actor *actor,uint32_t layer)
{
 if(!actor||!actor->world||!actor->slots||(size_t)layer>=actor->count)return 0;
 ssx3_scene_setting_channels_close(&actor->slots[layer]);
 memset(&actor->world->layers[layer],0,sizeof actor->world->layers[layer]);
 return 1;
}
int ssx3_scene_setting_actor_select(struct ssx3_scene_setting_actor *actor,uint32_t layer)
{
 if(!actor||!actor->world)return 0;
 actor->world->current_layer=layer;return 1;
}
void ssx3_scene_setting_actor_close(struct ssx3_scene_setting_actor *actor)
{
 if(!actor||!actor->world)return;
 retire_layers(actor);actor->world=0;
}
