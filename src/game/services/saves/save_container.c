#include "services/saves/save_container.h"
#include <errno.h>
#include <openssl/evp.h>
#include <string.h>

enum { TIME_OFFSET=16, NAME_OFFSET=24, HASH_OFFSET=280 };
static const unsigned char magic[8]={'S','S','3','X','S','A','V',2};

int ssx3_save_trailer_build(struct ssx3_save_trailer *trailer,const uint16_t *name,
 const void *payload,size_t length,uint64_t original_time)
{
 if(!trailer||!name||!*name||(!payload&&length))return EINVAL;
 unsigned char *p=trailer->bytes;
 memset(p,0,sizeof trailer->bytes);
 memcpy(p,magic,sizeof magic);
 for(unsigned i=0;i<8;i++)p[8+i]=(unsigned char)((uint64_t)length>>(8*i));
 for(unsigned i=0;i<8;i++)p[TIME_OFFSET+i]=(unsigned char)(original_time>>(8*i));
 for(unsigned i=0;name[i];i++){
  if(i>=127)return ENAMETOOLONG;
  p[NAME_OFFSET+2*i]=(unsigned char)name[i];
  p[NAME_OFFSET+2*i+1]=(unsigned char)(name[i]>>8);
 }
 EVP_MD_CTX *ctx=EVP_MD_CTX_new();
 if(!ctx)return ENOMEM;
 unsigned size=0;
 int ok=EVP_DigestInit_ex(ctx,EVP_sha256(),NULL)&&EVP_DigestUpdate(ctx,p,HASH_OFFSET)&&
  (!length||EVP_DigestUpdate(ctx,payload,length))&&EVP_DigestFinal_ex(ctx,p+HASH_OFFSET,&size);
 EVP_MD_CTX_free(ctx);
 return ok&&size==32?0:EIO;
}
uint64_t ssx3_save_trailer_time(const struct ssx3_save_trailer *trailer)
{
 uint64_t time=0;
 for(unsigned i=0;i<8;i++)time|=(uint64_t)trailer->bytes[TIME_OFFSET+i]<<(8*i);
 return time;
}
int ssx3_save_trailer_name(struct ssx3_native_save_file *file,uint16_t name[128],uint64_t *original_time)
{
 uint64_t size=0;
 int error=ssx3_native_save_file_size(file,&size);
 if(error)return error;
 if(size<SSX3_SAVE_TRAILER_BYTES)return EILSEQ;
 uint64_t payload=size-SSX3_SAVE_TRAILER_BYTES;
 struct ssx3_save_trailer trailer;unsigned char *p=trailer.bytes;size_t got=0;
 error=ssx3_native_save_file_read(file,payload,p,HASH_OFFSET,&got);
 if(error)return error;
 if(got!=HASH_OFFSET||memcmp(p,magic,sizeof magic))return EILSEQ;
 for(unsigned i=0;i<8;i++)if(p[8+i]!=(unsigned char)(payload>>(8*i)))return EILSEQ;
 unsigned end=0;
 for(unsigned i=0;i<128;i++){
  name[i]=(uint16_t)(p[NAME_OFFSET+2*i]|(uint16_t)p[NAME_OFFSET+2*i+1]<<8);
  if(!name[i])end=1;
  else if(end)return EILSEQ;
 }
 if(!name[0]||!end)return EILSEQ;
 if(original_time)*original_time=ssx3_save_trailer_time(&trailer);
 return 0;
}
void ssx3_save_trailer_token(const struct ssx3_save_trailer *trailer,void *out)
{
 memcpy(out,"SSN2",4);
 memcpy((unsigned char *)out+4,trailer->bytes+HASH_OFFSET,16);
}
