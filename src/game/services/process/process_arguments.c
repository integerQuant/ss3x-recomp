#include "services/process/process_arguments.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* 214816 compares each of these ASCII option names without case. Bytes
 * outside ASCII cannot equal an ASCII byte in any recognized option. */
static int option(const char *a,const char *b)
{
 for(;;++a,++b){
  unsigned char x=(unsigned char)*a,y=(unsigned char)*b;
  if(x>='A'&&x<='Z')x=(unsigned char)(x+('a'-'A'));
  if(x!=y)return 0;
  if(!x)return 1;
 }
}
static int assign(char **owner,const char *text,size_t length,int *error)
{
 if(length>INT32_MAX){*error=EOVERFLOW;return 0;}
 char *copy=NULL;
 if(length){
  copy=malloc(length+1);
  if(!copy){*error=ENOMEM;return 0;}
  memcpy(copy,text,length);copy[length]=0;
 }
 free(*owner);*owner=copy;return 1;
}
static int track_name(char **owner,const char *text,int *error)
{
 size_t length=strlen(text);
 if(length>INT32_MAX){*error=EOVERFLOW;return 0;}
 /* 2032F0/2130B0 selects the last '/', '\\' or ':'. 203290/212EC0
  * subsequently selects the first '.' in that basename, not the last. */
 const char *base=text;
 for(size_t i=0;i<length;i++)
  if(text[i]=='/'||text[i]=='\\'||text[i]==':')base=text+i+1;
 const char *dot=strchr(base,'.');
 return assign(owner,base,dot?(size_t)(dot-base):length-(size_t)(base-text),error);
}
void ssx3_native_process_arguments_init(struct ssx3_native_process_arguments *o)
{
 /* E0A3E/E0A41 in E0990; the three preceding string constructors use
  * the shared empty string. HUD suppression is published later by E1750. */
 *o=(struct ssx3_native_process_arguments){.real_frontend=1,.hud_enabled=1};
}
int ssx3_native_process_arguments_apply(struct ssx3_native_process_arguments *o,
 int32_t argc,const char *const *argv,int *error)
{
 if(!o||!error)return 0;
 *error=0;
 if(argc>1){
  if(!argv){*error=EINVAL;return 0;}
  /* Admission establishes the borrowed argument list before mutation. The
   * actual CRT producer supplies these disjoint, stable native strings. */
  for(int32_t i=1;i<argc;i++)if(!argv[i]){*error=EINVAL;return 0;}
  for(int32_t i=1;i<argc;i++){
   const char *a=argv[i];if(*a!='-')continue;++a;
   if(option(a,"track")){
    if(++i>=argc)break;
    if(!track_name(&o->track,argv[i],error))return 0;
   }else if(option(a,"username")){
    if(++i>=argc)break;
    if(!assign(&o->username,argv[i],strlen(argv[i]),error))return 0;
   }else if(option(a,"password")){
    if(++i>=argc)break;
    if(!assign(&o->password,argv[i],strlen(argv[i]),error))return 0;
   }else if(option(a,"realfe"))o->real_frontend=1;
   else if(option(a,"nohud"))o->hud_enabled=0;
  }
 }
 /* E1909..E1915: this publication also occurs for argc<=1 or a missing
  * trailing option value. The original byte flag is not normalized early. */
 o->hud_suppressed=o->hud_enabled==0;
 return 1;
}
void ssx3_native_process_arguments_close(struct ssx3_native_process_arguments *o)
{
 if(!o)return;
 free(o->username);free(o->password);free(o->track);
 memset(o,0,sizeof *o);
}
