/* Reused renderer fixture input for exact native menu influence ownership. */
#include "scene/mesh_influence_asset.h"
#include "scene/mesh_palette_page.h"
#include "scene/mesh_part_palette.h"
#include "scene/mesh_owner.h"
#include "rendering/renderer_owner.h"
#include "rendering/renderer_internal.h"
#include <stdint.h>
#include <string.h>
static void put32(unsigned char *p,uint32_t v)
{p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);p[2]=(unsigned char)(v>>16);p[3]=(unsigned char)(v>>24);}
int ssx3_test_exact_menu_influences(struct ssx3_renderer *r)
{
 if(!r||!r->owner||!r->owner->world)return 0;
 unsigned char data[84]={0};
 put32(data,2);put32(data+4,60);
 put32(data+12,2);put32(data+16,68);
 put32(data+24,2);put32(data+28,60);
 put32(data+36,0);put32(data+40,0);
 put32(data+48,2);put32(data+52,64);
 data[60]=20;data[62]=2;data[64]=80;data[66]=3;
 data[68]=30;data[70]=2;data[72]=70;data[74]=3;
 struct ssx3_mesh_influence_asset a={0};
 if(ssx3_mesh_influence_asset_decode(&a,data,sizeof data,0,5)!=SSX3_INFLUENCE_ASSET_OK)return 0;
 struct ssx3_mesh_influence_view entries[8]={0};
 struct ssx3_mesh_local_influences local={entries,0,8};uint32_t offsets[]={0};
 int ok=ssx3_mesh_influence_asset_apply(&a,&local,offsets,1)==SSX3_INFLUENCE_ASSET_OK;
 if(ok)ok=local.count==4&&a.descriptors[0].mapped_index==0&&a.descriptors[1].mapped_index==1&&
  a.descriptors[2].mapped_index==0&&a.descriptors[3].mapped_index==2&&a.descriptors[4].mapped_index==3&&
  a.descriptors[4].view.values==a.descriptors[0].view.values+1&&data[60]==20&&data[68]==30;
 ssx3_mesh_influence_asset_close(&a);if(!ok)return 0;
 /* Real native palette page must grow beyond the old fixed 256 matrices. */
 struct ssx3_mesh_influence one={100,0,0};struct ssx3_mesh_influence_view many[257];
 for(size_t i=0;i<257;i++)many[i]=(struct ssx3_mesh_influence_view){1,&one,1};
 const float (*source)[16]=(const float (*)[16])&r->owner->world->identity_matrix;
 if(!ssx3_renderer_mesh_palette_build(r,source,1,many,257,0,0))return 0;
 if(r->mesh_palette_selector>=r->mesh_palette_count)return 0;
 const struct ssx3_mesh_palette *page=&r->mesh_palettes[r->mesh_palette_selector];
 if(page->count<257||!page->matrix||memcmp(page->matrix[0],page->matrix[256],sizeof page->matrix[0]))return 0;
 uint16_t indices[32];for(unsigned i=0;i<32;i++)indices[i]=(uint16_t)(225+i);
 struct ssx3_mesh_part part={.palette_and_strip_indices=indices,.palette_and_strip_count=32,.palette_count=32};
 struct ssx3_mesh_part_palette snapshot={0},saved={0};
 if(!ssx3_renderer_capture_part_palette(r,r->mesh_palette_selector,&part,&snapshot)||snapshot.count!=32)return 0;
 saved=snapshot;one.value=200;
 for(unsigned i=0;i<64;i++)if(!ssx3_renderer_mesh_palette_build(r,source,1,many,257,0,0))return 0;
 return !memcmp(&snapshot,&saved,sizeof saved);

}
