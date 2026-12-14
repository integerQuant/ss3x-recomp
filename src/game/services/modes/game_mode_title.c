#include "media/title_data.h"
#include "services/modes/game_mode_selection.h"
#include <errno.h>
#include <string.h>
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int32_t i32(uint32_t n){int32_t out;memcpy(&out,&n,sizeof out);return out;}
static int within(size_t n,size_t at,size_t len){return at<=n&&len<=n-at;}
int ssx3_game_mode_title_decode(struct ssx3_game_mode_title_data *out,const void *source,size_t bytes)
{
 struct ssx3_title_data t;
 if(!out||ssx3_title_data_open(&t,source,bytes)||!t.values.data)return EINVAL;
 const unsigned char *p=t.values.data;
 size_t length=t.values.size;
 if(!within(length,0x2378,3u*67u)||!within(length,0x2448,7u*60u)||!within(length,0x25f0,14u*84u)||!within(length,0x5658,21u*4u))return EINVAL;
 struct ssx3_game_mode_title_data value;
 memcpy(value.category_enabled,p+0x2378,3u*67u);
 for(unsigned j=0;j<3;j++){const unsigned char *name=p+0x2378+j*67u+7u;
  if(!memchr(name,0,60))return EINVAL;memcpy(value.session_name[j],name,60);}
 for(unsigned j=0;j<7;j++){const unsigned char *name=p+0x2448+j*60u;
  if(!memchr(name,0,60))return EINVAL;memcpy(value.category_name[j],name,60);}

 for(unsigned j=0;j<14;j++){
  const unsigned char *row=p+0x25f0+j*84u;
  value.event_category[j]=i32(u32(row));
  if(!memchr(row+4,0,80))return EINVAL;
  memcpy(value.event_name[j],row+4,80);
 }
 for(unsigned mode=0;mode<3;mode++)for(unsigned category=0;category<7;category++)
  value.limit[mode][category]=i32(u32(p+0x5658+4u*(mode*7u+category)));
 *out=value;return 0;
}
