#include "platform/common/art.h"
#include "frontend/ui/fonts.h"
#include "frontend/ui/first_state_context.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
void ssx3_ui_fonts_construct(struct ssx3_ui_fonts *fonts)
{
 memset(fonts,0,sizeof *fonts);
 fonts->entries[0].path="data/fonts/fefont.ffn";fonts->entries[0].name=ssx3_ui_name_id("fefont");
 fonts->entries[1].path="data/fonts/hudfont.ffn";fonts->entries[1].name=ssx3_ui_name_id("hudfont");
 fonts->count=2;
}
int ssx3_ui_fonts_load(struct ssx3_ui_fonts *fonts,struct ssx3_renderer *renderer,
 struct ssx3_native_file_channel *channel,const int32_t *priority,int *error)
{
 if(!fonts||!renderer||!channel||!priority||!error){if(error)*error=EINVAL;return 0;}
 while(fonts->load_cursor<fonts->count){
  struct ssx3_ui_font_entry *entry=&fonts->entries[fonts->load_cursor];
  if(entry->pending||entry->file.bytes||entry->file.file){*error=EBUSY;return 0;}
  entry->pending=malloc(sizeof *entry->pending);
  /* 1A7D69 publishes a NULL font on object allocation failure and continues
   * with the next registered slot. Consumers observe that real absent font. */
  if(!entry->pending){entry->font=NULL;++fonts->load_cursor;continue;}
  ssx3_native_font_resource_initialize(entry->pending);
  const char *key=fonts->load_cursor?"hudfont":"fefont";
  unsigned char *custom=NULL;size_t custom_size=0;
  int art=ssx3_host_art_read("fonts",key,"ffn",&custom,&custom_size);
  if(art&&art!=ENOENT){*error=art;return 0;}
  if(!custom&&!ssx3_ui_lui_file_load(&entry->file,channel,entry->path,*priority)){
   *error=entry->file.result.native_error?entry->file.result.native_error:EIO;return 0;
  }
  int ok=ssx3_native_font_resource_load(renderer,entry->pending,key,custom?custom:entry->file.bytes,custom?custom_size:entry->file.size,&entry->outcome);
  free(custom);
  if(!ok){
   /* The complete native texture outcome remains in the entry. */
   *error=EIO;return 0;
  }
  if(art==ENOENT&&!ssx3_ui_file_close(&entry->file,channel,*priority)){
   *error=entry->file.result.native_error?entry->file.result.native_error:EIO;return 0;
  }
  entry->font=entry->pending;entry->pending=NULL;++fonts->load_cursor;
 }
 return 1;
}
int ssx3_ui_fonts_close(struct ssx3_ui_fonts *fonts,struct ssx3_renderer *renderer,
 struct ssx3_native_file_channel *channel,int *error)
{
 if(!fonts||!renderer||!channel||!error){if(error)*error=EINVAL;return 0;}
 while(fonts->close_cursor<fonts->count){
  struct ssx3_ui_font_entry *entry=&fonts->entries[fonts->close_cursor];
  if(entry->loan_count){*error=EBUSY;return 0;}
  if(entry->file.file||entry->file.bytes){
   if(!ssx3_ui_file_close(&entry->file,channel,entry->file.scope_priority)){
    *error=entry->file.result.native_error?entry->file.result.native_error:EIO;return 0;
   }
  }
  struct ssx3_native_font_resource *font=entry->font?entry->font:entry->pending;
  if(font){if(!ssx3_native_font_resource_close(renderer,font)){*error=EIO;return 0;}
   free(font);entry->font=entry->pending=NULL;}
  entry->path=NULL;entry->name=0;
  ++fonts->close_cursor;
 }
 fonts->count=0;return 1;
}

int ssx3_ui_fonts_lookup_loan(struct ssx3_ui_fonts *fonts,uint32_t name,struct ssx3_ui_font_loan *loan)
{
 if(!fonts||!loan||loan->entry)return EINVAL;
 for(unsigned i=0;i<fonts->count;i++)if(fonts->entries[i].name==name){
  struct ssx3_ui_font_entry *entry=&fonts->entries[i];
  if(entry->loan_count==SIZE_MAX)return EOVERFLOW;
  ++entry->loan_count;*loan=(struct ssx3_ui_font_loan){entry,entry->font};return 0;
 }
 /* 1A7C30 returns NULL if the key is not registered. */
 return 0;
}
void ssx3_ui_fonts_release_loan(struct ssx3_ui_font_loan *loan)
{if(!loan)return;if(loan->entry&&loan->entry->loan_count)--loan->entry->loan_count;memset(loan,0,sizeof *loan);}
