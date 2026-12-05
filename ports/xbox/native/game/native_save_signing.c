#include "native_save_signing.h"
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <errno.h>
#include <string.h>
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
int ssx3_native_title_executable_authenticate(const void *data,size_t bytes)
{
 static const unsigned char expected[32]={0x20,0x34,0x04,0x52,0x94,0x14,0x6f,0xb7,0x07,0x83,0x7e,0xd4,0xc4,0xf5,0x54,0x70,0xa5,0xa8,0x89,0x53,0x68,0xfd,0xfb,0xe2,0x97,0x3d,0x08,0xdb,0xba,0x68,0x00,0x97};
 if(!data||bytes<0x124)return EINVAL;
 unsigned char digest[EVP_MAX_MD_SIZE];unsigned size=0;
 if(!EVP_Digest(data,bytes,digest,&size,EVP_sha256(),NULL)){OPENSSL_cleanse(digest,sizeof digest);return EIO;}
 int e=size==sizeof expected&&!CRYPTO_memcmp(digest,expected,sizeof expected)?0:EBADMSG;
 OPENSSL_cleanse(digest,sizeof digest);return e;
}
static int certificate_seed(const void *data,size_t bytes,const unsigned char **seed)
{
 if(!data||!seed||bytes<0x124)return EINVAL;const unsigned char *p=data;
 if(memcmp(p,"XBEH",4))return EILSEQ;
 uint32_t base=word(p+0x104),headers=word(p+0x108),certificate=word(p+0x118);
 if(headers<0x124||headers>bytes||certificate<base)return EILSEQ;
 uint32_t offset=certificate-base;
 if(offset>headers||headers-offset<0xd0)return EILSEQ;
 uint32_t size=word(p+offset);
 if(size<0xd0||size>headers-offset||word(p+offset+8)!=UINT32_C(0x4541003c))return EILSEQ;
 int e=ssx3_native_title_executable_authenticate(data,bytes);if(e)return e;
 *seed=p+offset+0xc0;return 0;
}
int ssx3_native_save_signing_key_initialize(struct ssx3_native_save_signing_key *out,
 const void *executable,size_t bytes,const uint8_t *override,size_t override_bytes,
 const uint8_t *platform,size_t platform_bytes)
{
 if(!out||(override?override_bytes!=16:override_bytes!=0)||(platform?platform_bytes!=16:platform_bytes!=0))return EINVAL;
 if(out->initialized)return EBUSY;
 if(override){memcpy(out->bytes,override,sizeof out->bytes);out->present=out->initialized=1;return 0;}
 if(!platform){out->present=0;out->initialized=1;return 0;}
 const unsigned char *seed=NULL;int e=certificate_seed(executable,bytes,&seed);if(e)return e;
 unsigned char digest[EVP_MAX_MD_SIZE];unsigned size=0;
 if(!HMAC(EVP_sha1(),platform,16,seed,16,digest,&size)||size!=20){OPENSSL_cleanse(digest,sizeof digest);return EIO;}
 memcpy(out->bytes,digest,sizeof out->bytes);OPENSSL_cleanse(digest,sizeof digest);
 out->present=out->initialized=1;return 0;
}
void ssx3_native_save_signing_key_close(struct ssx3_native_save_signing_key *owner)
{if(owner)OPENSSL_cleanse(owner,sizeof *owner);}
