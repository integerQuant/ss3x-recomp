#include "native_speech_banks.h"
#include "native_speech_archive.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
int ssx3_speech_banks_open(struct ssx3_speech_banks *owner)
{
 if(!owner||owner->slots)return EINVAL;
 owner->slots=calloc(500,sizeof *owner->slots);if(!owner->slots)return ENOMEM;
 owner->count=500;return 0;
}
static int add_bytes(struct ssx3_speech_banks *owner,struct ssx3_speech_archive *archive,const unsigned char *input,size_t size,uint32_t selector,int32_t *game_slot)
{
 if(!owner||!owner->slots||!input||!game_slot)return EINVAL;*game_slot=-1;
 if(size<12)return EINVAL;
 unsigned flags=input[4],records=input[5],voices=input[6],layers=flags&15u;
 size_t base=(((size_t)(layers+2)*records+15u)&~(size_t)3)+layers*4u;
 size_t masks=(((size_t)(layers+2)*records+15u)&~(size_t)3);
 if(masks>size||layers>(size-masks)/4)return EINVAL;
 size_t selection_bytes=(flags&0x80u)?((records+7u)/8u):0;
 if(voices){
  size_t status=base+((flags&0x80u)?selection_bytes+1:0);
  if(base>size||status>=size||voices>size-status-1)return EINVAL;
  if(input[status]!=0)return 0;
  for(unsigned i=0;i<voices;i++)if(input[status+1+i]!=0xff)return 0;
 }
 size_t slot=0;while(slot<owner->count&&owner->slots[slot])++slot;
 if(slot==owner->count)return 0;
 struct ssx3_speech_bank *bank=calloc(1,sizeof *bank);if(!bank)return ENOMEM;
 for(unsigned i=0;i<layers;i++){const unsigned char *p=input+masks+i*4;
  bank->layer_masks[i]=(uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
 if(records){
  size_t stride=(size_t)layers+2u;
  if(size<12||stride*records>size-12){free(bank);return EINVAL;}
  bank->records=calloc(records,sizeof *bank->records);if(!bank->records){free(bank);return ENOMEM;}
  uint32_t unit=((uint32_t)input[7]+1u)<<8;
  for(unsigned i=0;i<records;i++){
   const unsigned char *record=input+12+stride*i;
   for(unsigned j=0;j<layers;j++)bank->records[i].layers[j]=record[2+j];
   unsigned position=i;
   if(record[0]&0x80u){position=record[1];if(position>=records){free(bank->records);free(bank);return EINVAL;}record=input+12+stride*position;}
   uint32_t start=((uint32_t)record[0]*256u+record[1])*unit;
   unsigned next=position+1;while(next<records&&(input[12+stride*next]&0x80u))++next;
   uint32_t end=next==records?((uint32_t)input[8]|(uint32_t)input[9]<<8)*unit:
    ((uint32_t)input[12+stride*next]*256u+input[13+stride*next])*unit;
   bank->records[i].start=start;bank->records[i].length=end-start;
  }
  bank->layer_count=(uint8_t)layers;
 }
 if(voices){bank->history=malloc(voices);if(!bank->history){free(bank->records);free(bank);return ENOMEM;}
  memset(bank->history,0xff,voices);}
 if(flags&0x80u){
  if(base>=size||selection_bytes>size-base-1){free(bank->history);free(bank->records);free(bank);return EINVAL;}
  bank->selection=selection_bytes?malloc(selection_bytes):NULL;
  if(selection_bytes&&!bank->selection){free(bank->history);free(bank->records);free(bank);return ENOMEM;}
  if(selection_bytes)memcpy(bank->selection,input+base+1,selection_bytes);
  unsigned groups=input[base];
  bank->selection_groups=(uint8_t)groups;
  if(groups){uint32_t group=selector%groups;
   unsigned start=(records*group)/groups,end=(records*(group+1))/groups;
   for(unsigned i=start;i<end;i++)bank->selection[i/8]|=(uint8_t)(1u<<(i%8));}
 }
 if(archive&&archive->bank_uses==SIZE_MAX){free(bank->selection);free(bank->history);free(bank->records);free(bank);return EOVERFLOW;}
 if(archive)++archive->bank_uses;bank->archive=archive;bank->encoded=input;bank->encoded_size=size;
 bank->history_count=voices;bank->selection_bytes=selection_bytes;bank->flags=flags;bank->record_count=(uint8_t)records;bank->slot=(int32_t)slot;
 bank->identity=(uint16_t)(input[0]|input[1]<<8);bank->variant=(uint16_t)(input[2]|input[3]<<8);
 bank->selector_limit=(uint16_t)(input[10]|input[11]<<8);
 bank->variant_stride=((uint32_t)input[8]|(uint32_t)input[9]<<8)*(((uint32_t)input[7]+1u)<<8);
 if(bank->selector_limit!=UINT16_MAX){
  size_t at=base+((flags&0x80u)?selection_bytes+1:0)+(voices?(size_t)voices+1:0);
  size_t bytes=((size_t)bank->selector_limit*records+7)/8;
  if(at>size||bytes>size-at){if(archive)--archive->bank_uses;free(bank->selection);free(bank->history);free(bank->records);free(bank);return EINVAL;}
  bank->selector_bits=bytes?malloc(bytes):NULL;
  if(bytes&&!bank->selector_bits){if(archive)--archive->bank_uses;free(bank->selection);free(bank->history);free(bank->records);free(bank);return ENOMEM;}
  if(bytes)memcpy(bank->selector_bits,input+at,bytes);bank->selector_bytes=bytes;
 }
 owner->slots[slot]=bank;*game_slot=(int32_t)slot;return 0;
}
int ssx3_speech_banks_add_archive(struct ssx3_speech_banks *owner,struct ssx3_speech_archive *archive,const struct ssx3_speech_archive_entry *entry,uint32_t selector,int32_t *game_slot)
{
 if(!archive||!entry||entry->offset>archive->file.size||entry->size>archive->file.size-entry->offset)return EINVAL;
 return add_bytes(owner,archive,archive->file.bytes+entry->offset,entry->size,selector,game_slot);
}
int ssx3_speech_banks_add_file_bytes(struct ssx3_speech_banks *owner,const unsigned char *bytes,size_t size,uint32_t selector,int32_t *game_slot)
{return add_bytes(owner,NULL,bytes,size,selector,game_slot);}
int ssx3_speech_banks_remove(struct ssx3_speech_banks *owner,int32_t slot)
{
 if(!owner||!owner->slots||slot<0||(size_t)slot>=owner->count)return EINVAL;
 struct ssx3_speech_bank *bank=owner->slots[slot];if(!bank)return 0;
 if(bank->operations)return EBUSY;
 owner->slots[slot]=NULL;if(bank->archive&&bank->archive->bank_uses)--bank->archive->bank_uses;
 free(bank->history);free(bank->selection);free(bank->selector_bits);free(bank->records);free(bank);return 0;
}
const struct ssx3_speech_bank_record *ssx3_speech_bank_record(const struct ssx3_speech_bank *bank,size_t index)
{return bank&&index<bank->record_count?&bank->records[index]:NULL;}
int32_t ssx3_speech_banks_find(const struct ssx3_speech_banks *owner,uint16_t identity,uint16_t variant,int match_variant)
{
 if(!owner||!owner->slots)return -1;
 for(size_t i=0;i<owner->count;i++){const struct ssx3_speech_bank *bank=owner->slots[i];
  if(bank&&bank->identity==identity&&(!match_variant||bank->variant==variant))return (int32_t)i;}
 return -1;
}
int ssx3_speech_banks_set_selector(struct ssx3_speech_banks *owner,uint32_t *live_selector,uint32_t value)
{
 if(!owner||!live_selector)return EINVAL;*live_selector=value;
 if(!owner->slots)return 0;
 for(size_t i=0;i<owner->count;i++){struct ssx3_speech_bank *bank=owner->slots[i];
  if(!bank||!(bank->flags&0x80u)||!bank->selection_groups)continue;
  if(bank->selection_bytes)memset(bank->selection,0,bank->selection_bytes);
  uint32_t group=value%bank->selection_groups;
  unsigned start=(bank->record_count*group)/bank->selection_groups;
  unsigned end=(bank->record_count*(group+1))/bank->selection_groups;
  for(unsigned j=start;j<end;j++)bank->selection[j/8]|=(uint8_t)(1u<<(j%8));
 }
 return 0;
}
int ssx3_speech_bank_operation_begin(struct ssx3_speech_banks *owner,int32_t slot,struct ssx3_speech_bank **out)
{
 if(!owner||!owner->slots||slot<0||(size_t)slot>=owner->count||!out)return EINVAL;
 struct ssx3_speech_bank *bank=owner->slots[slot];if(!bank)return ENOENT;
 if(bank->operations==SIZE_MAX)return EOVERFLOW;++bank->operations;*out=bank;return 0;
}
void ssx3_speech_bank_operation_end(struct ssx3_speech_bank *bank)
{if(bank&&bank->operations)--bank->operations;}
int ssx3_speech_banks_close(struct ssx3_speech_banks *owner)
{
 if(!owner)return EINVAL;if(owner->slots)for(size_t i=0;i<owner->count;i++)if(owner->slots[i])return EBUSY;
 free(owner->slots);memset(owner,0,sizeof *owner);return 0;
}
