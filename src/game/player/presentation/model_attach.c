#include "player/presentation/model_attach.h"
#include "player/loading/load_list.h"
#include "frontend/scenes/mesh_builder.h"
#include "scene/scene_asset_owner.h"
#include "frontend/equipment/bolt_catalog.h"
#include <errno.h>
#include <stdint.h>
int ssx3_player_model_attach_update(struct ssx3_player_model_attach *cursor,
 const struct ssx3_character_process *characters,unsigned player,struct ssx3_menu_mesh_scene *scene,
 const unsigned char *file,size_t bytes,int *complete)
{
 if(!cursor||!characters||!scene||!file||!complete||bytes>UINT32_MAX)return EINVAL;
 *complete=0;
 struct ssx3_player_load_list list={0};int error=ssx3_player_load_list_open(&list,characters,player);
 if(error)return error;
 if(cursor->detail>list.count||cursor->part>4){ssx3_player_load_list_close(&list);return EINVAL;}
 struct ssx3_scene_asset_entry asset={0};asset.bytes=(unsigned char *)file;asset.allocation_size=(uint32_t)bytes;asset.state=1;
 while(cursor->detail<list.count){
  const struct ssx3_bolt_detail *detail=list.items[cursor->detail];
  while(cursor->part<4){
   const char *name=detail->names[cursor->part+1];
   if(name){int inserted=0,native_error=0;
    if(!ssx3_menu_mesh_builder_insert_pass(scene,&asset,name,(unsigned)cursor->part,0,&inserted,&native_error)){
     ssx3_player_load_list_close(&list);return native_error?native_error:EIO;
    }
   }
   ++cursor->part;
  }
  cursor->part=0;++cursor->detail;
 }
 ssx3_player_load_list_close(&list);*complete=1;return 0;
}
