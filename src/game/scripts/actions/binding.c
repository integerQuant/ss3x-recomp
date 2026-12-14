#include "scripts/actions/binding.h"
#include "scripts/actions/parser.h"
#include "scripts/actions/codegen.h"
#include <errno.h>
#include <stdlib.h>

int ssx3_native_action_binding_open(struct ssx3_native_action_binding *owner,
 struct ssx3_native_file_channel *channel,const int32_t *priority,const char *path,int method_on_lt)
{
 if(!owner||!channel||!priority||!path||owner->channel)return 0;
 owner->channel=channel;
 if(!ssx3_action_text_load(&owner->text,channel,path,priority))return 0;
 struct ssx3_action_parser *parser=calloc(1,sizeof *parser);
 if(!parser){owner->native_error=ENOMEM;return 0;}
 ssx3_action_parser_initialize(parser,owner->text.bytes,owner->text.size);
 int ok=ssx3_action_parse_program(parser)&&ssx3_action_compile_map(parser,&owner->map,method_on_lt);
 if(!ok)owner->native_error=parser->native_error?parser->native_error:EINVAL;
 free(parser);
 if(!ssx3_action_text_close(&owner->text,channel))return 0;
 return ok;
}
int ssx3_native_action_binding_close(struct ssx3_native_action_binding *owner)
{
 if(!owner)return 0;
 if(!owner->channel)return 1;
 if(!ssx3_action_text_close(&owner->text,owner->channel))return 0;
 ssx3_native_action_close(&owner->map);
 owner->channel=NULL;owner->native_error=0;return 1;
}
