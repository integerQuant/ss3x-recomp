#include "scripts/actions/builtins.h"
#include <stddef.h>
#include <string.h>

static unsigned char lower_ascii(unsigned char c)
{return c>='A'&&c<='Z'?(unsigned char)(c+('a'-'A')):c;}
static int prefix(const char *name,const char *word)
{
 while(*word){if(!*name||lower_ascii((unsigned char)*name)!=(unsigned char)*word)return 0;++name;++word;}
 return 1;
}
static int exact(const char *name,const char *word)
{
 while(*word){if(!*name||lower_ascii((unsigned char)*name)!=(unsigned char)*word)return 0;++name;++word;}
 return !*name;
}
/* Source digit accumulation is 32-bit wrapping arithmetic. Its spelling
 * boundary rejects letters and underscore following the decimal digits. */
static int32_t decimal_suffix(const char *p,uint32_t limit,uint32_t bias)
{
 if(*p<'0'||*p>'9')return -1;
 uint32_t value=0;
 do{value=value*10u+(uint32_t)(*p-'0');++p;}while(*p>='0'&&*p<='9');
 unsigned char tail=(unsigned char)*p;
 if((tail>='a'&&tail<='z')||(tail>='A'&&tail<='Z')||tail=='_')return -1;
 int32_t signed_value;memcpy(&signed_value,&value,sizeof signed_value);
 if(signed_value>=(int32_t)limit)return -1;
 value+=bias;memcpy(&signed_value,&value,sizeof signed_value);return signed_value;
}
int32_t ssx3_action_builtin_button(const char *name)
{return name&&prefix(name,"button")?decimal_suffix(name+6,0x39c,0):-1;}
int32_t ssx3_action_builtin_argument(const char *name)
{
 if(!name)return -1;
 if(exact(name,"padtype"))return 0;
 if(prefix(name,"arg"))return decimal_suffix(name+3,8,1);
 if(prefix(name,"config"))return decimal_suffix(name+6,23,9);
 return -1;
}
uint32_t ssx3_action_identifier_token(const char *name)
{
 static const char *const keywords[]={
  "max","min","pow","atan2","atan","sin","cos","exp","log",
  "floor","ceil","abs","sqrt","minradian"
 };
 if(name)for(uint32_t i=0;i<sizeof keywords/sizeof keywords[0];i++)
  if(exact(name,keywords[i]))return 0x19u+i;
 return 2;
}
