#ifndef SSX3_HOST_FRAME_PROFILE_H
#define SSX3_HOST_FRAME_PROFILE_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform/common/time.h"
#include <stdarg.h>
#include <errno.h>
#ifdef _WIN32
#include "platform/windows/frame_trace.h"
#endif
struct ssx3_frame_profile_stamp {uint64_t wall_ns,cpu_ns;};
static inline int ssx3_frame_profile_enabled(void)
{
 static _Thread_local int enabled=-1;
 if(enabled<0){int saved=errno;const char *value=getenv("SSX3_PROFILE_TIMESERIES");enabled=value&&!strcmp(value,"1");errno=saved;}
 return enabled;
}
static inline uint64_t ssx3_frame_profile_clock(clockid_t clock)
{
 int saved=errno;struct timespec now;int e=clock==CLOCK_MONOTONIC?ssx3_host_monotonic(&now):clock_gettime(clock,&now);errno=saved;
 return e?0:(uint64_t)now.tv_sec*UINT64_C(1000000000)+(uint64_t)now.tv_nsec;
}
static inline struct ssx3_frame_profile_stamp ssx3_frame_profile_now(void)
{
 struct ssx3_frame_profile_stamp value={0};
 if(ssx3_frame_profile_enabled()){value.wall_ns=ssx3_frame_profile_clock(CLOCK_MONOTONIC);value.cpu_ns=ssx3_frame_profile_clock(CLOCK_THREAD_CPUTIME_ID);}
 return value;
}
static inline uint64_t ssx3_frame_profile_delta(uint64_t start,uint64_t end)
{return start&&end>=start?end-start:0;}
static inline unsigned ssx3_frame_profile_valid(struct ssx3_frame_profile_stamp start,struct ssx3_frame_profile_stamp end)
{return (start.wall_ns&&end.wall_ns>=start.wall_ns?1u:0u)|(start.cpu_ns&&end.cpu_ns>=start.cpu_ns?2u:0u);}
static inline uint64_t ssx3_frame_profile_sum(uint64_t total,uint64_t value)
{return UINT64_MAX-total<value?UINT64_MAX:total+value;}
static inline void ssx3_frame_profile_write(const char *format,...)
{
 int saved=errno;
 va_list args;
 va_start(args,format);
#ifdef _WIN32
 /* MinGW vfprintf can issue one Windows write per character on stderr.
  * Send a complete trace row through stdio in one call. Keep the original
  * arguments available for unbounded output if a future row grows. */
 char row[1024];
 va_list copy;
 va_copy(copy,args);
 int n=vsnprintf(row,sizeof row,format,copy);
 va_end(copy);
 if(n>=0&&(size_t)n<sizeof row){
  if(!ssx3_windows_frame_trace_append(row,(size_t)n))fwrite(row,1,(size_t)n,stderr);
 }
 else vfprintf(stderr,format,args);
#else
 vfprintf(stderr,format,args);
#endif
 va_end(args);
 errno=saved;
}
#define ssx3_frame_profile_log(...) do { if(ssx3_frame_profile_enabled())ssx3_frame_profile_write(__VA_ARGS__); } while(0)
#endif
