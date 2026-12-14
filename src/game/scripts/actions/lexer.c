#include "scripts/actions/lexer.h"
#include "scripts/actions/builtins.h"
#include "scripts/actions/operators.h"
#include <string.h>

static int alpha(unsigned char c)
{return (c>='a'&&c<='z')||(c>='A'&&c<='Z');}
static int digit(unsigned char c){return c>='0'&&c<='9';}
static int blank(unsigned char c){return c==' '||c=='\t'||c=='\r'||c=='\n';}
void ssx3_action_lexer_initialize(struct ssx3_action_lexer *lexer,const void *bytes,size_t size)
{memset(lexer,0,sizeof *lexer);lexer->bytes=bytes;lexer->size=size;lexer->line=1;}

/* 1FDB40 consumes preprocessor source markers before returning game tokens.
 * Malformed marker lines are skipped after the source diagnostic point. */
static void source_marker(struct ssx3_action_lexer *l)
{
 size_t p=++l->position;uint32_t line=0;size_t length=0;
 while(p<l->size&&blank(l->bytes[p]))p++;
 if(p==l->size||!digit(l->bytes[p]))goto malformed;
 do{line=line*10u+(uint32_t)(l->bytes[p++]-'0');}while(p<l->size&&digit(l->bytes[p]));
 while(p<l->size&&blank(l->bytes[p])&&l->bytes[p]!='\n')p++;
 if(p==l->size||l->bytes[p++]!='"')goto malformed;
 while(p<l->size&&l->bytes[p]!='"'&&l->bytes[p]!='\n'){
  if(length<sizeof l->source-1)l->source[length++]=(char)l->bytes[p];
  p++;
 }
 l->source[length]=0;
 if(p==l->size||l->bytes[p]!='"')goto malformed;
 p++;l->line=line;
 goto skip;
malformed:
 l->had_error=1;
skip:
 while(p<l->size&&l->bytes[p]!='\n')p++;
 if(p<l->size)p++;
 l->position=p;
}

static int number_token(struct ssx3_action_lexer *l)
{
 size_t n=0,p=l->position;
#define TAKE() do{if(n==sizeof l->spelling-1){l->spelling[n]=0;l->token=1;l->had_error=1;l->position=p;return 1;}l->spelling[n++]=(char)l->bytes[p++];}while(0)
 while(p<l->size&&digit(l->bytes[p]))TAKE();
 if(p<l->size&&l->bytes[p]=='.'){
  TAKE();while(p<l->size&&digit(l->bytes[p]))TAKE();
 }
 if(p<l->size&&(l->bytes[p]=='e'||l->bytes[p]=='E')){
  TAKE();if(p<l->size&&(l->bytes[p]=='+'||l->bytes[p]=='-'))TAKE();
  if(p==l->size||!digit(l->bytes[p])){l->spelling[n]=0;l->position=p;l->token=1;l->had_error=1;return 1;}
  while(p<l->size&&digit(l->bytes[p]))TAKE();
 }
 if(p<l->size&&l->bytes[p]=='f')p++;
 l->spelling[n]=0;l->position=p;
 if(!ssx3_native_action_decimal_float(l->spelling,&l->number))return 0;
 l->token=11;return 1;
#undef TAKE
}

int ssx3_action_lexer_next(struct ssx3_action_lexer *l)
{
 if(!l||(!l->bytes&&l->size))return 0;
 for(;;){
  if(l->position==l->size){l->token=0;l->spelling[0]=0;return 1;}
  unsigned char c=l->bytes[l->position];
  if(blank(c)){l->position++;if(c=='\n')l->line++;continue;}
  if(c=='#'){source_marker(l);continue;}
  if(c=='/'&&l->position+1<l->size&&l->bytes[l->position+1]=='/'){
   l->position+=2;while(l->position<l->size&&l->bytes[l->position]!='\n')l->position++;
   continue;
  }
  if(alpha(c)||c=='_'){
   size_t n=0;
   do{
    if(n==sizeof l->spelling-1){l->spelling[n]=0;l->token=1;l->had_error=1;return 1;}
    l->spelling[n++]=(char)l->bytes[l->position++];
    if(l->position==l->size)break;
    c=l->bytes[l->position];
   }while(alpha(c)||digit(c)||c=='_');
   l->spelling[n]=0;l->token=ssx3_action_identifier_token(l->spelling);return 1;
  }
  if(digit(c))return number_token(l);
  size_t consumed=0;uint32_t token=ssx3_action_operator_token(l->bytes+l->position,l->size-l->position,&consumed);
  if(token){l->spelling[0]=(char)c;if(consumed==2)l->spelling[1]=(char)l->bytes[l->position+1];
   l->spelling[consumed]=0;l->position+=consumed;l->token=token;if(token==1)l->had_error=1;return 1;}
  l->spelling[0]=(char)c;l->spelling[1]=0;l->position++;l->token=1;l->had_error=1;return 1;
 }
}
