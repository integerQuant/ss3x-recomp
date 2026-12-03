#include "native_audio_config_parser.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
int ssx3_native_action_decimal_float(const char *,float *);
static int space(char c){return c==' '||c=='\t'||c=='\r'||c=='\n';}
static unsigned char fold(unsigned char c){return c>='A'&&c<='Z'?(unsigned char)(c+('a'-'A')):c;}
int ssx3_audio_config_equal(const char *a,size_t n,const char *b)
{size_t i=0;while(i<n&&b[i]&&fold((unsigned char)a[i])==fold((unsigned char)b[i]))i++;return i==n&&!b[i];}
static void skip(struct ssx3_audio_config_parser *p)
{
 for(;;){while(p->p<p->end&&space(*p->p))p->p++;
  if(p->p==p->end||(*p->p!='#'&&*p->p!=';'))return;
  while(p->p<p->end&&*p->p!='\r'&&*p->p!='\n')p->p++;
 }
}
int ssx3_audio_config_section(struct ssx3_audio_config_parser *p,const char **name,size_t *length)
{
 skip(p);
 while(p->p<p->end&&*p->p!='['){
  if(*p->p=='#'||*p->p==';')while(p->p<p->end&&*p->p!='\r'&&*p->p!='\n')p->p++;
  else p->p++;
 }
 if(p->p==p->end)return 0;
 *name=++p->p;while(p->p<p->end&&*p->p!=']')p->p++;
 if(p->p==p->end)return -1;
 *length=(size_t)(p->p-*name);p->p++;return 1;
}
int ssx3_audio_config_token(struct ssx3_audio_config_parser *p,const char **value,size_t *length)
{
 skip(p);if(p->p==p->end||*p->p=='[')return 0;
 *value=p->p;while(p->p<p->end&&!space(*p->p))p->p++;
 *length=(size_t)(p->p-*value);return 1;
}
int ssx3_audio_config_quoted(struct ssx3_audio_config_parser *p,char *destination,size_t capacity)
{
 skip(p);if(p->p==p->end||*p->p!='=')return EINVAL;p->p++;
 skip(p);if(p->p==p->end||*p->p!='"')return EINVAL;
 const char *start=++p->p;while(p->p<p->end&&*p->p!='"')p->p++;
 if(p->p==p->end)return EINVAL;size_t n=(size_t)(p->p-start);p->p++;
 if(n>=capacity)return ERANGE;memcpy(destination,start,n);destination[n]=0;return 0;
}
static int scalar(struct ssx3_audio_config_parser *p,char *buffer,size_t capacity)
{
 skip(p);if(p->p==p->end||*p->p!='=')return EINVAL;p->p++;
 skip(p);const char *start=p->p;
 while(p->p<p->end&&!space(*p->p)&&*p->p!='[')p->p++;
 size_t n=(size_t)(p->p-start);if(!n||n>=capacity)return ERANGE;
 memcpy(buffer,start,n);buffer[n]=0;return 0;
}
int ssx3_audio_config_integer_value(struct ssx3_audio_config_parser *p,int32_t *out)
{
 char buffer[64];int error=scalar(p,buffer,sizeof buffer);if(error)return error;
 const unsigned char *s=(const unsigned char *)buffer;int negative=0;
 if(*s=='+'||*s=='-'){negative=*s=='-';++s;}
 if(*s<'0'||*s>'9')return EINVAL;
 uint32_t magnitude=0,limit=negative?UINT32_C(2147483648):UINT32_C(2147483647);
 do{
  unsigned digit=(unsigned)(*s-'0');
  if(magnitude>(limit-digit)/10u)return ERANGE;
  magnitude=magnitude*10u+digit;++s;
 }while(*s>='0'&&*s<='9');
 /* sscanf %d accepts a numeric prefix; 101F90 already consumed the token.
  * Overflow remains an explicit unsupported source-admission case. */
 if(negative){uint32_t bits=0u-magnitude;memcpy(out,&bits,sizeof bits);}
 else *out=(int32_t)magnitude;
 return 0;
}
int ssx3_audio_config_float_value(struct ssx3_audio_config_parser *p,float *out)
{
 char buffer[128];int error=scalar(p,buffer,sizeof buffer);if(error)return error;
 char *s=buffer;if(*s=='+'||*s=='-')++s;
 unsigned digits=0;while(*s>='0'&&*s<='9'){++s;++digits;}
 if(*s=='.'){++s;while(*s>='0'&&*s<='9'){++s;++digits;}}
 if(!digits)return EINVAL;
 if(*s=='e'||*s=='E'){
  ++s;if(*s=='+'||*s=='-')++s;
  if(*s<'0'||*s>'9')return EINVAL;
  while(*s>='0'&&*s<='9')++s;
 }
 *s=0;
 return ssx3_native_action_decimal_float(buffer,out)?0:EINVAL;
}
