#define _POSIX_C_SOURCE 200809L
#include "services/process/system_timezone.h"
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include "platform/windows/path.h"
#include <pthread.h>
#endif
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static int32_t i32(uint32_t v)
{int32_t x;memcpy(&x,&v,sizeof x);return x;}
int ssx3_native_system_timezone_decode(struct ssx3_native_system_timezone *out,const unsigned char *bytes,size_t size)
{
 if(!out||!bytes||size!=256)return EINVAL;
 uint64_t sum=0;for(unsigned i=0x60;i<0xc0;i+=4)sum+=u32(bytes+i);
 sum=(sum&UINT32_MAX)+(sum>>32);sum=(sum&UINT32_MAX)+(sum>>32);
 int erased=1;for(unsigned i=0;i<256;i++)if(bytes[i]!=0xff){erased=0;break;}
 struct ssx3_native_system_timezone z={0};
 if(erased||sum!=UINT32_MAX){*out=z;return 0;}
 const unsigned char *u=bytes+0x60;
 z.settings_available=1;
 z.bias=i32(u32(u+4));z.standard_bias=i32(u32(u+0x28));z.daylight_bias=i32(u32(u+0x2c));
 z.standard=(struct ssx3_native_timezone_transition){u[0x18],u[0x19],u[0x1a],u[0x1b]};
 z.daylight=(struct ssx3_native_timezone_transition){u[0x1c],u[0x1d],u[0x1e],u[0x1f]};
 z.daylight_enabled=(~u32(u+0x58)>>1)&1u;
 *out=z;return 0;
}
/* Proleptic Gregorian day number relative to 1970-01-01. */
static int64_t days_from_civil(int year,unsigned month,unsigned day)
{
 year-=month<=2;int era=(year>=0?year:year-399)/400;
 unsigned y=(unsigned)(year-era*400), mp=month+(month>2?-3:9);
 unsigned d=(153*mp+2)/5+day-1, doe=y*365+y/4-y/100+d;
 return (int64_t)era*146097+(int64_t)doe-719468;
}
static int leap(int year){return year%4==0&&(year%100!=0||year%400==0);}
static int transition(const struct ssx3_native_timezone_transition *r,int year,int64_t *seconds)
{
 if(r->month<1||r->month>12||r->week<1||r->week>5||r->hour>23)return EINVAL;
 static const unsigned lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
 unsigned length=lengths[r->month-1]+(r->month==2&&leap(year));
 int64_t first=days_from_civil(year,r->month,1);int weekday=(int)((first+4)%7);if(weekday<0)weekday+=7;
 int difference=(int)r->weekday-weekday;if(difference<0)difference+=7;
 unsigned day=1u+(unsigned)difference;
 for(unsigned week=1;week<r->week;week++){
  unsigned next=day+7u;if(next>length)break;day=next;
 }
 if(day>length)return EINVAL;
 *seconds=days_from_civil(year,r->month,day)*86400+(int64_t)r->hour*3600;return 0;
}
static int current_bias(const struct ssx3_native_system_timezone *z,int32_t *out)
{
 struct timespec comparison;
 int32_t bias=0;
 if(z->settings_available){
  if(clock_gettime(CLOCK_REALTIME,&comparison))return errno;
  bias=z->bias;
  if(z->daylight_enabled&&z->standard.month&&z->daylight.month){
  struct tm utc;
  if(!gmtime_r(&comparison.tv_sec,&utc))return EOVERFLOW;
  int64_t standard,daylight;
  if(!transition(&z->standard,utc.tm_year+1900,&standard)&&!transition(&z->daylight,utc.tm_year+1900,&daylight)){
   int32_t standard_total=i32((uint32_t)z->bias+(uint32_t)z->standard_bias);
   int32_t daylight_total=i32((uint32_t)z->bias+(uint32_t)z->daylight_bias);
   int64_t start=daylight+(int64_t)i32((uint32_t)z->bias*60u)
      +(int64_t)i32((uint32_t)z->standard_bias*60u);
   int64_t end=standard+(int64_t)i32((uint32_t)z->bias*60u)
      +(int64_t)i32((uint32_t)z->daylight_bias*60u);
   __int128 now=(__int128)comparison.tv_sec*10000000+comparison.tv_nsec/100;
   __int128 start_ticks=(__int128)start*10000000, end_ticks=(__int128)end*10000000;
   int in_daylight=start_ticks<end_ticks?(now>=start_ticks&&now<end_ticks):(now>=start_ticks||now<end_ticks);
   bias=in_daylight?daylight_total:standard_total;
  }
  }
 }
 *out=bias;return 0;
}
#ifdef _WIN32
static int host_calendar(uint64_t ticks,struct ssx3_system_calendar *out)
{
 if(ticks>INT64_MAX)return EOVERFLOW;
 FILETIME time={(DWORD)ticks,(DWORD)(ticks>>32)};
 SYSTEMTIME utc,local;
 DYNAMIC_TIME_ZONE_INFORMATION zone;
 if(!FileTimeToSystemTime(&time,&utc))return EOVERFLOW;
 if(GetDynamicTimeZoneInformation(&zone)==TIME_ZONE_ID_INVALID)return ssx3_windows_error(GetLastError());
 if(!SystemTimeToTzSpecificLocalTimeEx(&zone,&utc,&local))return ssx3_windows_error(GetLastError());
 *out=(struct ssx3_system_calendar){local.wYear,local.wMonth,local.wDay,local.wHour,local.wMinute,local.wSecond};
 return 0;
}
#else
static int host_calendar(time_t t,struct ssx3_system_calendar *out)
{
 struct tm fields;
 if(!localtime_r(&t,&fields)||fields.tm_year < -1900||fields.tm_year>UINT16_MAX-1900)return EOVERFLOW;
 *out=(struct ssx3_system_calendar){fields.tm_year+1900,fields.tm_mon+1,fields.tm_mday,fields.tm_hour,fields.tm_min,fields.tm_sec};
 return 0;
}
#endif
static int read_calendar(const struct ssx3_native_system_timezone *z,struct ssx3_system_calendar *out,unsigned *milliseconds)
{
 if(!z||!out)return EINVAL;
#ifdef _WIN32
 if(z->host_local){
  FILETIME time;
  GetSystemTimePreciseAsFileTime(&time);
  uint64_t ticks=((uint64_t)time.dwHighDateTime<<32)|time.dwLowDateTime;
  *milliseconds=(unsigned)(ticks/10000%1000);
  return host_calendar(ticks,out);
 }
#endif
 struct timespec sample;
 if(clock_gettime(CLOCK_REALTIME,&sample))return errno;
 *milliseconds=(unsigned)(sample.tv_nsec/1000000);
#ifndef _WIN32
 if(z->host_local)return host_calendar(sample.tv_sec,out);
#endif
 int32_t bias=0;int error=current_bias(z,&bias);if(error)return error;
 int64_t local=(int64_t)sample.tv_sec-(int64_t)i32((uint32_t)bias*60u);
 time_t t=(time_t)local;if((int64_t)t!=local)return EOVERFLOW;
 struct tm fields;if(!gmtime_r(&t,&fields)||fields.tm_year+1900<0||fields.tm_year+1900>UINT16_MAX)return EOVERFLOW;
 *out=(struct ssx3_system_calendar){(uint16_t)(fields.tm_year+1900),(uint16_t)(fields.tm_mon+1),(uint16_t)fields.tm_mday,(uint16_t)fields.tm_hour,(uint16_t)fields.tm_min,(uint16_t)fields.tm_sec};return 0;
}
int ssx3_native_system_local_calendar(void *owner,struct ssx3_system_calendar *out)
{
 unsigned milliseconds;
 return read_calendar(owner,out,&milliseconds);
}
int ssx3_native_system_calendar_seed(const struct ssx3_native_system_timezone *z,uint32_t *out)
{
 if(!out)return EINVAL;
 struct ssx3_system_calendar c;unsigned milliseconds;
 int e=read_calendar(z,&c,&milliseconds);if(e)return e;
 uint32_t seed=(uint32_t)c.hour*256u+c.minute+c.day;
 seed=seed*256u+c.month;
 *out=seed*256u+milliseconds+c.year;
 return 0;
}
int ssx3_native_system_file_calendar(void *owner,uint64_t ticks,struct ssx3_system_calendar *out)
{
 if(!owner||!out)return EINVAL;
 if(((struct ssx3_native_system_timezone *)owner)->host_local){
#ifdef _WIN32
  return host_calendar(ticks,out);
#else
  if(ticks>INT64_MAX)return EOVERFLOW;
  return host_calendar((int64_t)(ticks/UINT64_C(10000000))-INT64_C(11644473600),out);
#endif
 }
 int32_t bias=0;int error=current_bias(owner,&bias);if(error)return error;
 /* 17ED10 subtracts the timezone offset in wrapping 64-bit FILETIME
  * arithmetic; ordinal 305 receives the resulting signed LARGE_INTEGER.
  * Its negative-input behavior is not yet authenticated, so refuse it
  * rather than interpreting the high bit as a positive timestamp. */
 int32_t bias_seconds=i32((uint32_t)bias*60u);
 uint64_t local_ticks=ticks-(uint64_t)((int64_t)bias_seconds*INT64_C(10000000));
 if(local_ticks>INT64_MAX)return ENOTSUP;
 int64_t seconds=(int64_t)(local_ticks/UINT64_C(10000000))-INT64_C(11644473600);
 time_t t=(time_t)seconds;if((int64_t)t!=seconds)return EOVERFLOW;
 struct tm fields;if(!gmtime_r(&t,&fields)||fields.tm_year+1900<0||fields.tm_year+1900>UINT16_MAX)return EOVERFLOW;
 *out=(struct ssx3_system_calendar){(uint16_t)(fields.tm_year+1900),(uint16_t)(fields.tm_mon+1),(uint16_t)fields.tm_mday,(uint16_t)fields.tm_hour,(uint16_t)fields.tm_min,(uint16_t)fields.tm_sec};return 0;
}

/* 181940/1818FE/1818C4 and 1226F0: decode at load boundary. */
int ssx3_native_system_preferences_decode(struct ssx3_native_system_preferences_owner *out,
 const unsigned char *bytes,size_t size,uint32_t boot_video_mode,const struct ssx3_native_game_region_service *region,
 const struct ssx3_native_original_preferences_override *overrides)
{
 if(!out)return EINVAL;
 struct ssx3_native_system_preferences_owner result;
 int error=ssx3_native_system_timezone_decode(&result.timezone,bytes,size);if(error)return error;
 uint64_t factory_sum=0;for(unsigned i=0x30;i<0x60;i+=4)factory_sum+=u32(bytes+i);
 factory_sum=(factory_sum&UINT32_MAX)+(factory_sum>>32);
 factory_sum=(factory_sum&UINT32_MAX)+(factory_sum>>32);
 unsigned erased=1;for(unsigned i=0;i<256;i++)if(bytes[i]!=0xff){erased=0;break;}
 /* 184A4F takes byte one of the factory word; failed query returns zero. */
 uint32_t av_mode=(!erased&&factory_sum==UINT32_MAX)?bytes[0x59]:0;
 uint32_t video=result.timezone.settings_available?((overrides?overrides->video:u32(bytes+0x94))>>16)&0x5fu:0;
 if(boot_video_mode!=1||av_mode==3)video&=0xf1u;
 result.preferences.video_mode=(video&1)?SSX3_SYSTEM_VIDEO_MODE_1:
  ((video&0x10)?SSX3_SYSTEM_VIDEO_MODE_2:SSX3_SYSTEM_VIDEO_STANDARD);
 uint32_t audio=result.timezone.settings_available?(overrides?overrides->audio:u32(bytes+0x98)):0;
 if(boot_video_mode==3)audio=1;else if(boot_video_mode==6)audio&=0xffffu;
 result.preferences.audio_mode=(audio&0xffffu)==1?SSX3_SYSTEM_AUDIO_MONO:
  ((audio&0xffffu)==2?SSX3_SYSTEM_AUDIO_SURROUND:SSX3_SYSTEM_AUDIO_DEFAULT);
 result.preferences.audio_option=(audio>>17)&1u;
 uint32_t language=result.timezone.settings_available?(overrides?overrides->language:u32(bytes+0x90)):0;
 result.preferences.language_requires_region=language>9;
 result.preferences.region=region;
 static const int32_t language_map[10]={1,1,0,4,2,3,5,9,8,7};
 result.preferences.language=language>9?1:language_map[language];*out=result;return 0;
}
