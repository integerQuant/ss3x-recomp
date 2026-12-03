#include "native_scene_light_palette_file.h"
#include <stdlib.h>
/* Original 1B5050 uses 1763F0's synchronous raw file path; the common raw
 * file owner performs the same OPEN/SIZE/READ/CLOSE priority scope. Source
 * flag 0x100 does not select heap/alignment/initialization in 201A90/205A00. */
int ssx3_scene_light_palette_file_open(struct ssx3_scene_light_palette_file *owner,
 struct ssx3_native_file_channel *channel,int live_priority)
{
 if(!owner||!channel||owner->world_borrowers||owner->asset.opened||owner->source.bytes||owner->source.file)return 0;
 if(!ssx3_ui_raw_file_load(&owner->source,channel,"data/worlds/irr.dat",live_priority))return 0;
 int decoded=ssx3_scene_light_palette_asset_open(&owner->asset,
  owner->source.bytes,owner->source.size);
 /* 1B5050 frees the loaded bytes after decoding. A failed native CLOSE
  * retains its real file owner for later cleanup; do not retry it here. */
 free(owner->source.bytes);owner->source.bytes=NULL;owner->source.size=0;
 return decoded;
}
int ssx3_scene_light_palette_file_close(struct ssx3_scene_light_palette_file *owner,
 struct ssx3_native_file_channel *channel)
{
 if(!owner||!channel||owner->world_borrowers)return 0;
 if(!ssx3_ui_file_close(&owner->source,channel,owner->source.scope_priority))return 0;
 ssx3_scene_light_palette_asset_close(&owner->asset);
 return 1;
}
