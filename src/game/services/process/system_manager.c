#include "services/process/system_manager.h"
#include "services/process/game_loop.h"
#include <errno.h>
#include <limits.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

static int32_t signed_bits(uint32_t x)
{
 int32_t result;
 memcpy(&result,&x,sizeof result);
 return result;
}
static int32_t add32(int32_t a,int32_t b)
{return signed_bits((uint32_t)a+(uint32_t)b);}
static int month_length(int32_t month,int32_t year)
{
 if(month==2)
  return 28+(year%4==0 && (year%100!=0 || year%400==0));
 if(month>7)month=add32(month,1);
 return 30+(month%2!=0);
}
/* 1225B0: negative carries do not alter the calendar. */
static void add_days(struct ssx3_native_system_manager *m,int32_t days)
{
 while(days>0){
  int32_t limit=month_length(m->month,m->year);
  int32_t sum=add32(m->day,days);
  if(sum<=limit){m->day=sum;break;}
  days=signed_bits((uint32_t)days+(uint32_t)m->day-(uint32_t)limit-1u);
  m->day=1;m->month=add32(m->month,1);
  if(m->month>12){m->month=1;m->year=add32(m->year,1);}
 }
}
static int32_t add_seconds(struct ssx3_native_system_manager *m,int32_t seconds)
{
 uint32_t bits=(((uint32_t)m->hour*60u+(uint32_t)m->minute)*60u+
                (uint32_t)m->second+(uint32_t)seconds);
 int32_t total=signed_bits(bits), remainder=total%86400;
 m->hour=(remainder/3600)%24;
 m->minute=(remainder/60)%60;
 m->second=remainder%60;
 return total/86400;
}
int ssx3_system_manager_open(struct ssx3_native_system_manager **out,
 struct ssx3_native_game_loop *loop,const struct ssx3_system_preferences *preferences,
 const struct ssx3_system_calendar_service *calendar)
{
 if(!out||!loop||!preferences)return EINVAL;
 if(*out)return EBUSY;
 struct ssx3_native_system_manager *m=calloc(1,sizeof *m);
 if(!m)return ENOMEM;
 *out=m;m->loop=loop;
 /* Consume the native preference owner's values after allocation. Its real
  * acquisition and original service effects remain the provider's boundary. */
 m->video_mode=preferences->video_mode;m->construction_stage=1;
 m->audio_mode=preferences->audio_mode;m->audio_option=preferences->audio_option;m->construction_stage=2;
 m->language=preferences->language;
 if(preferences->language_requires_region){
  const struct ssx3_native_game_region_service *region=preferences->region;
  if(!region||!region->read)return ENOTSUP;
  uint32_t value=0;int success=0;
  int error=region->read(region->owner,&value,&success);if(error)return error;
  m->language=success&&value==2?0:1;
 }
 m->construction_stage=3;
 if(!calendar||!calendar->read_local)return ENOTSUP;
 struct ssx3_system_calendar value;
 int error=calendar->read_local(calendar->owner,&value);if(error)return error;
 m->year=value.year;m->month=value.month;m->day=value.day;
 m->hour=value.hour;m->minute=value.minute;m->second=value.second;
 m->last_update=atomic_load_explicit(&loop->game_updates,memory_order_relaxed);
 m->construction_stage=4;return 0;
}
void ssx3_system_manager_close(struct ssx3_native_system_manager **owner)
{if(owner){free(*owner);*owner=NULL;}}
int ssx3_system_manager_refresh(struct ssx3_native_system_manager *m)
{
 if(!m||!m->loop||m->construction_stage!=4)return EINVAL;
 uint32_t current=atomic_load_explicit(&m->loop->game_updates,memory_order_relaxed);
 int32_t delta=signed_bits(current-m->last_update), frequency=m->loop->frequency;
 /* The original IDIV faults for these inputs; never invent a time result. */
 if(frequency==0)return EDOM;
 if(delta==INT32_MIN&&frequency==-1)return ERANGE;
 int32_t elapsed=delta/frequency;
 if(elapsed){m->last_update=current;int32_t days=add_seconds(m,elapsed);if(days)add_days(m,days);}
 return 0;
}
int ssx3_system_manager_time(struct ssx3_native_system_manager *m,
 int32_t *hour,int32_t *minute,int32_t *second)
{
 if(!second||!minute||!hour)return EINVAL;
 int error=ssx3_system_manager_refresh(m);if(error)return error;
 *hour=m->hour;*minute=m->minute;*second=m->second;return 0;
}
int ssx3_system_manager_date(struct ssx3_native_system_manager *m,
 int32_t *day,int32_t *month,int32_t *year)
{
 if(!year||!month||!day)return EINVAL;
 int error=ssx3_system_manager_refresh(m);if(error)return error;
 *day=m->day;*month=m->month;*year=m->year;return 0;
}
