#include "native_music_player_name.h"
#include <errno.h>
#include <string.h>
int ssx3_music_player_workspace(void *workspace,size_t bytes,size_t tracks,void **remaining,size_t *remaining_bytes)
{
 if(!workspace||!remaining||!remaining_bytes)return EINVAL;
 if(tracks>(SIZE_MAX-0x110u)/16u)return EOVERFLOW;
 size_t prefix=0x110u+16u*tracks;
 if(prefix>SIZE_MAX-16u)return EOVERFLOW;
 prefix=(prefix&~(size_t)15u)+16u;
 if(prefix>bytes)return ENOSPC;
 *remaining=(unsigned char *)workspace+prefix;*remaining_bytes=bytes-prefix;return 0;
}
int ssx3_music_player_display_name(uint32_t mask,const char *path,char out[12])
{
 if(!path||!out)return EINVAL;
 const char *base=path;
 for(const char *p=path;*p;p++)if(*p=='/'||*p=='\\'||*p==':')base=p+1;
 /* The original temporary name has 32 bytes, including prefix and NUL. */
 if(strlen(base)>30)return ENAMETOOLONG;
 unsigned variant=0;while(variant<4&&!(mask&(UINT32_C(0x10000000)<<variant)))variant++;
 out[0]=(char)('1'+variant);
 int padding=0;
 for(unsigned i=1;i<11;i++){
  unsigned char ch=padding?0:(unsigned char)*base;
  if(ch)base++;
  unsigned char lower=(unsigned char)(ch|0x20u);
  if(!ch||!((lower>='a'&&lower<='z')||(lower>='0'&&lower<='9')))padding=1;
  out[i]=padding?' ':(char)ch;
 }
 out[11]=0;return 0;
}
