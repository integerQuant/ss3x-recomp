#include "gameplay/hud/notice.h"
#include "frontend/ui/first_state_context.h"
#include "rendering/fonts/font_resource.h"
#include "rendering/fonts/font_measure.h"
#include "services/numeric/game_random.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/ui/locale.h"
#include <errno.h>
#include <string.h>

/* A69C0 mutates the embedded UTF16 string at icon delimiters. Chunks borrow
 * the actual process button descriptors, which outlive every HUD instance. */
static int text_initialize(struct ssx3_hud_text *t,struct ssx3_hud_notice *h,const uint16_t *src,const float scale[2])
{
 if(!h->fe_font||!h->fe_font->constructed)return ENODATA;
 size_t n=0;while(src[n]){if(n>=127)return EOVERFLOW;t->text[n]=src[n];++n;}t->text[n]=0;
 t->font=h->fe_font;t->scale_x=scale[0];t->scale_y=scale[1];
 struct ssx3_native_font_instance *f=&t->font->style;
 f->scale_x=ssx3_native_original_mul_f32(scale[0],f->base_scale_x);
 f->scale_y=ssx3_native_original_mul_f32(scale[1],f->base_scale_y);
 t->piece_count=0;t->width=0;float icon_height=0;size_t start=0,i=0;
 while(t->text[i]){
  if(t->text[i]!='@'){++i;continue;}
  t->text[i++]=0;
  if(t->piece_count==6)return EOVERFLOW;
  float w=0;
  if(t->text[start]){
   w=ssx3_native_font_measure16(f,f->scale_x,f->scale_y,&t->text[start],NULL,1);
   t->width=ssx3_native_original_add_f32(t->width,w);
  }
  t->pieces[t->piece_count++]=(struct ssx3_hud_text_piece){w,&t->text[start],NULL};
  char key[128];size_t k=0;
  while(t->text[i]&&t->text[i]!=' '){if(k>=sizeof key-1)return EOVERFLOW;key[k++]=(char)t->text[i++];}
  key[k]=0;uint32_t id=ssx3_ui_name_id(key);struct ssx3_hud_button_asset *b=NULL;
  for(unsigned j=0;j<9;j++)if(h->process->buttons[j].label_id==id){b=&h->process->buttons[j];break;}
  if(!b)return ENODATA;
  if(t->piece_count==6)return EOVERFLOW;
  t->pieces[t->piece_count++]=(struct ssx3_hud_text_piece){b->width,NULL,b};
  t->width=ssx3_native_original_add_f32(t->width,b->width);
  if(ssx3_native_original_compare_f32(b->height,icon_height)==SSX3_NUM_GREATER)icon_height=b->height;
  start=i;
 }
 if(t->text[start]){
  if(t->piece_count==6)return EOVERFLOW;
  float w=ssx3_native_font_measure16(f,f->scale_x,f->scale_y,&t->text[start],NULL,0);
  t->pieces[t->piece_count++]=(struct ssx3_hud_text_piece){w,&t->text[start],NULL};
  t->width=ssx3_native_original_add_f32(t->width,w);
 }
 double fh=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(t->font->data.line_height),f->base_scale_y);
 float font_height=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(fh,scale[1]));
 t->height=ssx3_native_original_compare_f32(icon_height,font_height)==SSX3_NUM_GREATER?icon_height:font_height;
 t->y_offset=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
  ssx3_native_pc24_sub_extended(t->height,font_height),0.5f));
 return 0;
}
static int ascii(struct ssx3_hud_text *t,struct ssx3_hud_notice *h,const char *text,const float scale[2])
{
 uint16_t wide[128];size_t i=0;while(text[i]){if(i>=127)return EOVERFLOW;wide[i]=(uint8_t)text[i];++i;}wide[i]=0;
 return text_initialize(t,h,wide,scale);
}
int ssx3_hud_notice_update_uber_text(struct ssx3_hud_notice *h,uint32_t flags)
{
 if(!h||!h->process||h->source_55c>1)return EINVAL;
 static const char *const uber[3][2]={{"UBER TRICK = @l1 + @y","UBER TRICK = @l1 + @b"},
  {"UBER TRICK = @g + @y","UBER TRICK = @g + @b"},{"UBER TRICK = @i + @y","UBER TRICK = @i + @b"}};
 unsigned mode=flags&UINT32_C(0x01c00000),kind=mode==UINT32_C(0x00400000)?1:mode==UINT32_C(0x00c00000)?2:0;
 return ascii(&h->text_objects[0],h,uber[kind][h->source_55c],h->process->text_scale);
}
int ssx3_hud_notice_initialize_text_objects(struct ssx3_hud_notice *h,struct ssx3_game_random *rng,struct ssx3_ui_locale *locale,uint32_t flags)
{
 if(!h||!rng||!locale)return EINVAL;
 static const char *const uber[3][2]={{"UBER TRICK = @l1 + @y","UBER TRICK = @l1 + @b"},
  {"UBER TRICK = @g + @y","UBER TRICK = @g + @b"},{"UBER TRICK = @i + @y","UBER TRICK = @i + @b"}};
 static const char *const recover[]={"RECOVER = @l1","RECOVER = @g","RECOVER = @i"};
 h->source_55c=ssx3_game_random_next(rng)&1u;
 unsigned mode=flags&UINT32_C(0x01c00000),kind=mode==UINT32_C(0x00400000)?1:mode==UINT32_C(0x00c00000)?2:0;
 int e=ascii(&h->text_objects[0],h,uber[kind][h->source_55c],h->process->text_scale);if(e)return e;
 e=ascii(&h->text_objects[1],h,"RECOVER = @x",h->process->text_scale);if(e)return e;
 e=ascii(&h->text_objects[2],h,recover[kind],h->process->text_scale);if(e)return e;
 const uint16_t *skip,*press;int error=0;
 if(!ssx3_ui_locale_lookup(locale,ssx3_ui_name_id("kT_OVRCMNToSkip"),&skip,&error))return error?error:EIO;
 if(!ssx3_ui_locale_lookup(locale,ssx3_ui_name_id("kT_OVRCMNPress"),&press,&error))return error?error:EIO;
 uint16_t wide[128];size_t n=0;const uint16_t *parts[3]={press,(const uint16_t[]){' ','@','s','k','i','p',' ',0},skip};
 for(unsigned j=0;j<3;j++)for(size_t i=0;parts[j][i];i++){if(n>=127)return EOVERFLOW;wide[n++]=parts[j][i];}
 wide[n]=0;return text_initialize(&h->text_objects[3],h,wide,h->process->skip_scale);
}
