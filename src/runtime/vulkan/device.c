#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "platform/common/time.h"
#include "platform/common/frame_profile.h"
#include "runtime/vulkan/device.h"
#include <stdatomic.h>
#ifdef __linux__
#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform/common/thread.h"
#include <time.h>
#if defined(_WIN32) && (defined(__x86_64__) || defined(_M_X64))
#include <immintrin.h>
#endif

/* One creator MAIN thread serializes every handle and queue operation. These
 * private handles never imply guest GPU completion or presentation retirement. */
static atomic_uint_fast64_t cookies=1;
static enum ssx3_vk_status refuse(struct ssx3_vk_context *c,enum ssx3_vk_status status,const char *op,const char *detail){
 if(c&&c->error.status==SSX3_VK_OK){
  memset(&c->error,0,sizeof c->error);c->error.status=status;
  snprintf(c->error.operation,sizeof c->error.operation,"%s",op?op:"");
  snprintf(c->error.detail,sizeof c->error.detail,"%s",detail?detail:"");
 }
 return status;
}
/* Admit the actual native MAIN role once at context construction. A context
 * remains bound to that pthread for its entire owned device lifetime. */
static _Thread_local unsigned native_main_admitted;
static enum ssx3_vk_status authority(struct ssx3_vk_context *c){
 if(!c||c->original_self!=c||!c->initialized||!c->owner_cookie)return SSX3_VK_ARGUMENT;
 if(!native_main_admitted||!pthread_equal(c->creator,pthread_self()))return SSX3_VK_THREAD;
 return SSX3_VK_OK;
}
static enum ssx3_vk_status usable(struct ssx3_vk_context *c){
 enum ssx3_vk_status s=authority(c);if(s)return s;
 if(c->device_lost)return SSX3_VK_DEVICE_LOST;
 if(c->command_state==SSX3_VK_POISONED)return refuse(c,SSX3_VK_NATIVE,"core-state","Uncertain native execution is quarantined");
 if(c->closing)return refuse(c,SSX3_VK_BUSY,"core-state","Owner is closing");
 if(!c->device)return refuse(c,SSX3_VK_NOT_READY,"core-state","Required logical device is absent");
 return SSX3_VK_OK;
}
static void accepted(struct ssx3_vk_context *c){memset(&c->error,0,sizeof c->error);}
enum ssx3_vk_status ssx3_vk_native_error(struct ssx3_vk_context *c,VkResult r,const char *op,const char *detail){
 enum ssx3_vk_status s=authority(c);if(s)return s;
 if(r==VK_SUCCESS)return SSX3_VK_OK;
 s=r==VK_ERROR_DEVICE_LOST?SSX3_VK_DEVICE_LOST:r==VK_TIMEOUT?SSX3_VK_TIMEOUT:r==VK_NOT_READY?SSX3_VK_NOT_READY:SSX3_VK_NATIVE;
 if(r==VK_ERROR_DEVICE_LOST){c->device_lost=1;c->command_state=SSX3_VK_POISONED;}
 if(r==VK_ERROR_UNKNOWN||r==VK_ERROR_VALIDATION_FAILED_EXT)c->command_state=SSX3_VK_POISONED;
 if(c->error.status==SSX3_VK_OK){
  refuse(c,s,op,detail);c->error.result=r;c->error.has_result=1;
 }
 return s;
}
static int extension(const VkExtensionProperties *p,uint32_t n,const char *name){
 for(uint32_t i=0;i<n;i++)if(!strcmp(p[i].extensionName,name))return 1;
 return 0;
}
static enum ssx3_vk_status instance_extensions(struct ssx3_vk_context *c,VkExtensionProperties **out,uint32_t *count){
 for(unsigned retry=0;retry<4;retry++){
  uint32_t n=0;VkResult r=vkEnumerateInstanceExtensionProperties(NULL,&n,NULL);
  if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkEnumerateInstanceExtensionProperties/count",NULL);
  if(n>1024)return refuse(c,SSX3_VK_LIMIT,"instance-extensions","Actual extension count exceeds required bound1024");
  VkExtensionProperties *p=calloc(n?n:1,sizeof *p);if(!p)return refuse(c,SSX3_VK_NOMEM,"instance-extensions","Host extension roster allocation failed");
  r=vkEnumerateInstanceExtensionProperties(NULL,&n,p);
  if(r==VK_INCOMPLETE){free(p);continue;}
  if(r!=VK_SUCCESS){free(p);return ssx3_vk_native_error(c,r,"vkEnumerateInstanceExtensionProperties/list",NULL);}
  *out=p;*count=n;return SSX3_VK_OK;
 }
 return refuse(c,SSX3_VK_LIMIT,"instance-extensions","VK_INCOMPLETE persisted after4 bounded enumeration attempts");
}
static enum ssx3_vk_status device_extensions(struct ssx3_vk_context *c,VkPhysicalDevice physical,VkExtensionProperties **out,uint32_t *count){
 for(unsigned retry=0;retry<4;retry++){
  uint32_t n=0;VkResult r=vkEnumerateDeviceExtensionProperties(physical,NULL,&n,NULL);
  if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkEnumerateDeviceExtensionProperties/count",NULL);
  if(n>4096)return refuse(c,SSX3_VK_LIMIT,"device-extensions","Actual extension count exceeds required bound4096");
  VkExtensionProperties *p=calloc(n?n:1,sizeof *p);if(!p)return refuse(c,SSX3_VK_NOMEM,"device-extensions","Host extension roster allocation failed");
  r=vkEnumerateDeviceExtensionProperties(physical,NULL,&n,p);
  if(r==VK_INCOMPLETE){free(p);continue;}
  if(r!=VK_SUCCESS){free(p);return ssx3_vk_native_error(c,r,"vkEnumerateDeviceExtensionProperties/list",NULL);}
  *out=p;*count=n;return SSX3_VK_OK;
 }
 return refuse(c,SSX3_VK_LIMIT,"device-extensions","VK_INCOMPLETE persisted after4 bounded enumeration attempts");
}
uint64_t ssx3_vk_timing_clock(struct ssx3_vk_timing *t)
{
 if(!t||!t->pool)return 0;
 struct timespec now;if(ssx3_host_monotonic(&now)){t->clock_failed=1;return 0;}
 return (uint64_t)now.tv_sec*UINT64_C(1000000000)+(uint64_t)now.tv_nsec;
}
void ssx3_vk_timing_waited(struct ssx3_vk_timing *t,uint64_t start)
{
 uint64_t end=ssx3_vk_timing_clock(t);if(!start)return;if(end<start){t->clock_failed=1;return;}
 uint64_t delta=end-start;t->wait_ns=UINT64_MAX-t->wait_ns<delta?UINT64_MAX:t->wait_ns+delta;
}
enum ssx3_vk_status ssx3_vk_timing_begin(struct ssx3_vk_context *c,
 struct ssx3_vk_timing *t,VkCommandBuffer command,unsigned stream)
{
 enum ssx3_vk_status s=authority(c);if(s)return s;
 if(!t||!command||stream>1)return SSX3_VK_ARGUMENT;
 if(!c->device)return SSX3_VK_NOT_READY;
 if(!c->profiling_enabled)return SSX3_VK_OK;
 if(t->owner&&(t->owner!=c||t->cookie!=c->owner_cookie||t->stream!=stream))return SSX3_VK_ARGUMENT;
 if(t->pending)return SSX3_VK_BUSY;
 if(!t->owner){
  if(c->timing_generations==UINT64_MAX)return SSX3_VK_LIMIT;
  t->owner=c;t->cookie=c->owner_cookie;t->stream=stream;t->generation=++c->timing_generations;
  t->valid_bits=c->queue_timestamp_valid_bits;
  memcpy(&t->period_bits,&c->properties.limits.timestampPeriod,sizeof t->period_bits);
  if(!t->valid_bits||t->valid_bits>64){
   ssx3_frame_profile_write("NATIVE_GPU_TIMING_UNAVAILABLE stream=%u reason=timestamp_bits bits=%u\n",stream,t->valid_bits);
   return SSX3_VK_OK;
  }
 }
 if(!t->valid_bits||t->valid_bits>64)return SSX3_VK_OK;
 if(!t->pool){
  VkQueryPoolCreateInfo info={.sType=VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,.queryType=VK_QUERY_TYPE_TIMESTAMP,.queryCount=2+(!stream&&c->profile_draw_groups?SSX3_VK_DRAW_STAMPS:0)};
  VkQueryPool made=VK_NULL_HANDLE;VkResult r=vkCreateQueryPool(c->device,&info,NULL,&made);
  if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkCreateQueryPool/timing",NULL);
  t->pool=made;
 }
 t->clock_failed=0;t->record_start=ssx3_vk_timing_clock(t);t->record_end=0;t->submit_ns=0;t->wait_ns=0;
 t->recorded=1;
 vkCmdResetQueryPool(command,t->pool,0,2);
 vkCmdWriteTimestamp(command,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,t->pool,0);
 return SSX3_VK_OK;
}
void ssx3_vk_timing_end(struct ssx3_vk_timing *t,VkCommandBuffer command)
{
 if(!t||!t->pool||!t->recorded)return;
 vkCmdWriteTimestamp(command,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,t->pool,1);
 t->record_end=ssx3_vk_timing_clock(t);
}
static uint64_t timing_sum(uint64_t total,uint64_t value)
{return UINT64_MAX-total<value?UINT64_MAX:total+value;}
static void timing_totals(struct ssx3_vk_context *c,struct ssx3_vk_timing *t,uint64_t now)
{
 ssx3_frame_profile_write("NATIVE_GPU_TIMING_TOTALS context=%llu stream=%u generation=%llu monotonic_ns=%llu samples=%llu total_ticks=%llu max_ticks=%llu period_f32_bits=%08x cpu_samples=%llu cpu_record_ns=%llu cpu_submit_ns=%llu cpu_wait_ns=%llu\n",
  (unsigned long long)c->owner_cookie,t->stream,(unsigned long long)t->generation,(unsigned long long)now,(unsigned long long)t->samples,(unsigned long long)t->total_ticks,(unsigned long long)t->max_ticks,t->period_bits,
  (unsigned long long)t->cpu_samples,(unsigned long long)t->total_record_ns,(unsigned long long)t->total_submit_ns,(unsigned long long)t->total_wait_ns);
 t->last_report_ns=now;
}
enum ssx3_vk_status ssx3_vk_timing_retire(struct ssx3_vk_context *c,
 struct ssx3_vk_timing *t,VkResult retirement)
{
 enum ssx3_vk_status authority_status=authority(c);if(authority_status)return authority_status;
 if(!t)return SSX3_VK_ARGUMENT;
 if(t->owner&&(t->owner!=c||t->cookie!=c->owner_cookie))return SSX3_VK_ARGUMENT;
 if(!t->pending)return SSX3_VK_OK;
 if(retirement!=VK_SUCCESS&&retirement!=VK_ERROR_DEVICE_LOST)return SSX3_VK_BUSY;
 t->pending=0;t->recorded=0;
 if(retirement!=VK_SUCCESS||c->device_lost){
  ssx3_frame_profile_write("NATIVE_GPU_TIMING_UNAVAILABLE stream=%u serial=%llu reason=device_loss\n",t->stream,(unsigned long long)t->serial);return SSX3_VK_OK;
 }
 uint64_t values[4]={0};VkResult r=vkGetQueryPoolResults(c->device,t->pool,0,2,sizeof values,values,2*sizeof(uint64_t),VK_QUERY_RESULT_64_BIT|VK_QUERY_RESULT_WITH_AVAILABILITY_BIT);
 if(r!=VK_SUCCESS||!values[1]||!values[3]){
  ssx3_frame_profile_write("NATIVE_GPU_TIMING_UNAVAILABLE stream=%u serial=%llu result=%d availability=%llu/%llu\n",t->stream,(unsigned long long)t->serial,(int)r,(unsigned long long)values[1],(unsigned long long)values[3]);
  return r==VK_SUCCESS||r==VK_NOT_READY?SSX3_VK_OK:ssx3_vk_native_error(c,r,"vkGetQueryPoolResults/timing",NULL);
 }
 uint64_t mask=t->valid_bits==64?UINT64_MAX:(UINT64_C(1)<<t->valid_bits)-1;
 uint64_t recording=t->record_start&&t->record_end>=t->record_start?t->record_end-t->record_start:0;
 uint64_t ticks=(values[2]-values[0])&mask;
 if(t->samples<UINT64_MAX)t->samples++;
 t->total_ticks=UINT64_MAX-t->total_ticks<ticks?UINT64_MAX:t->total_ticks+ticks;
 if(ticks>t->max_ticks)t->max_ticks=ticks;
 uint64_t now=ssx3_vk_timing_clock(t);
 if(!t->clock_failed&&t->record_start&&t->record_end>=t->record_start&&now){
  t->cpu_samples=timing_sum(t->cpu_samples,1);
  t->total_record_ns=timing_sum(t->total_record_ns,recording);
  t->total_submit_ns=timing_sum(t->total_submit_ns,t->submit_ns);
  t->total_wait_ns=timing_sum(t->total_wait_ns,t->wait_ns);
 }
 if(now&&(!t->last_report_ns||(now>=t->last_report_ns&&now-t->last_report_ns>=UINT64_C(1000000000))))timing_totals(c,t,now);
 if(!c->profile_gpu_batches&&t->serial>8&&t->serial%120u&&t->wait_ns<UINT64_C(5000000)&&recording<UINT64_C(5000000)&&t->submit_ns<UINT64_C(5000000))return SSX3_VK_OK;
 ssx3_frame_profile_write("NATIVE_GPU_TIMING context=%llu stream=%u generation=%llu serial=%llu monotonic_ns=%llu gpu_begin=%llu gpu_end=%llu gpu_ticks=%llu valid_bits=%u period_f32_bits=%08x cpu_record_ns=%llu cpu_submit_ns=%llu cpu_wait_ns=%llu cpu_clock_valid=%u\n",(unsigned long long)c->owner_cookie,t->stream,(unsigned long long)t->generation,(unsigned long long)t->serial,(unsigned long long)now,(unsigned long long)(values[0]&mask),(unsigned long long)(values[2]&mask),(unsigned long long)((values[2]-values[0])&mask),t->valid_bits,t->period_bits,(unsigned long long)recording,(unsigned long long)t->submit_ns,(unsigned long long)t->wait_ns,!t->clock_failed);
 return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_timing_close(struct ssx3_vk_context *c,struct ssx3_vk_timing *t)
{
 enum ssx3_vk_status authority_status=authority(c);if(authority_status)return authority_status;
 if(!t)return SSX3_VK_ARGUMENT;
 if(t->pending)return SSX3_VK_BUSY;
 if(t->owner&&(t->owner!=c||t->cookie!=c->owner_cookie))return SSX3_VK_ARGUMENT;
 if(t->pool&&!c->device)return SSX3_VK_NOT_READY;
 if(t->pool){
  timing_totals(c,t,ssx3_vk_timing_clock(t));
  ssx3_frame_profile_write("NATIVE_GPU_TIMING_SUMMARY context=%llu stream=%u generation=%llu samples=%llu total_ticks=%llu max_ticks=%llu period_f32_bits=%08x\n",(unsigned long long)c->owner_cookie,t->stream,(unsigned long long)t->generation,(unsigned long long)t->samples,(unsigned long long)t->total_ticks,(unsigned long long)t->max_ticks,t->period_bits);
  vkDestroyQueryPool(c->device,t->pool,NULL);t->pool=VK_NULL_HANDLE;
 }
 memset(t,0,sizeof *t);return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_instance_open(struct ssx3_vk_context *c,uint32_t n,const char *const *names){
 if(!c||n>64||(n&&!names))return SSX3_VK_ARGUMENT;
 if(!ssx3_host_is_main_thread())return SSX3_VK_THREAD;
 native_main_admitted=1;
 if(c->original_self||c->owner_cookie||c->initialized||c->instance||c->physical||c->device||c->queue||c->command_pool||c->command||c->fence||c->child_count||c->memory_reserved_bytes||c->submission_in_use)return SSX3_VK_BUSY;
 memset(c,0,sizeof *c);
 uint_fast64_t cookie=atomic_load(&cookies);
 do{if(!cookie||cookie>=UINTPTR_MAX)return refuse(c,SSX3_VK_LIMIT,"context-cookie","No fresh context identity remains");}
 while(!atomic_compare_exchange_weak(&cookies,&cookie,cookie+1));
#ifdef _WIN32
 const char *spin=getenv("SSX3_VK_SPIN_US");
 c->fence_spin_us=350;
 if(spin&&*spin&&strlen(spin)<=3&&strspn(spin,"0123456789")==strlen(spin)){
  unsigned us=(unsigned)strtoul(spin,NULL,10);
  if(us<=500)c->fence_spin_us=us;
 }
#endif
 const char *profile=getenv("SSX3_PROFILE_FRAMES");c->profiling_enabled=profile&&!strcmp(profile,"1");
 const char *batches=getenv("SSX3_PROFILE_GPU_BATCHES");
 c->profile_gpu_batches=c->profiling_enabled&&batches&&!strcmp(batches,"1");
 const char *groups=getenv("SSX3_PROFILE_DRAW_GROUPS");
 c->profile_draw_groups=c->profiling_enabled&&groups&&!strcmp(groups,"1");
 const char *fragments=getenv("SSX3_PROFILE_FRAGMENTS");
 c->profile_fragments=fragments&&!strcmp(fragments,"1");
 c->profile_fragment_stride=1;
 if(c->profile_fragments){
  const char *stride=getenv("SSX3_PROFILE_FRAGMENT_STRIDE");
  if(stride&&*stride&&strlen(stride)<=5&&strspn(stride,"0123456789")==strlen(stride)){
   unsigned value=(unsigned)strtoul(stride,NULL,10);
   if(value>=1u&&value<=10000u)c->profile_fragment_stride=value;
  }
 }
 const char *lighting=getenv("SSX3_PROFILE_LIGHTING");
 c->profile_lighting=lighting&&!strcmp(lighting,"1");
 c->original_self=c;c->creator=pthread_self();c->initialized=1;c->memory_budget_bytes=SSX3_VK_MEMORY_BUDGET;c->owner_cookie=(uintptr_t)cookie;
 uint32_t loader=0;VkResult r=vkEnumerateInstanceVersion(&loader);
 if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkEnumerateInstanceVersion",NULL);
 if(loader<VK_API_VERSION_1_1){char d[128];snprintf(d,sizeof d,"Required loader api>=%u actual=%u",VK_API_VERSION_1_1,loader);return refuse(c,SSX3_VK_VERSION,"loader-api",d);}
 c->instance_api=loader>=VK_API_VERSION_1_2?VK_API_VERSION_1_2:VK_API_VERSION_1_1;
 VkExtensionProperties *available=NULL;uint32_t available_count=0;
 enum ssx3_vk_status s=instance_extensions(c,&available,&available_count);if(s)return s;
 unsigned surface=0,capabilities=0,maintenance=0;
 for(uint32_t i=0;i<n;i++){
  if(!names[i]||!names[i][0]||strnlen(names[i],VK_MAX_EXTENSION_NAME_SIZE)==VK_MAX_EXTENSION_NAME_SIZE){free(available);return refuse(c,SSX3_VK_ARGUMENT,"instance-extension","Extension name must be a bounded nonempty string");}
  for(uint32_t j=0;j<i;j++)if(!strcmp(names[i],names[j])){free(available);return refuse(c,SSX3_VK_ARGUMENT,"instance-extension","Duplicate extension requested");}
  if(!extension(available,available_count,names[i])){
   char d[256];snprintf(d,sizeof d,"Required instance extension absent: %s",names[i]);free(available);return refuse(c,SSX3_VK_EXTENSION,"instance-extension",d);
  }
  surface|=!strcmp(names[i],VK_KHR_SURFACE_EXTENSION_NAME);
  capabilities|=!strcmp(names[i],VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME);
  maintenance|=!strcmp(names[i],VK_EXT_SURFACE_MAINTENANCE_1_EXTENSION_NAME);
 }
 free(available);
 if(maintenance&&(!surface||!capabilities))return refuse(c,SSX3_VK_EXTENSION,"surface-maintenance","EXTsurfaceMaintenance1 requires explicit KHRsurface and KHRgetSurfaceCapabilities2");
 VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.pApplicationName="SSX3 Vulkan native",.apiVersion=c->instance_api};
 VkInstanceCreateInfo info={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app,.enabledExtensionCount=n,.ppEnabledExtensionNames=names};
 VkInstance instance=VK_NULL_HANDLE;r=vkCreateInstance(&info,NULL,&instance);
 if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkCreateInstance",NULL);
 c->instance=instance;
 c->surface_maintenance_ext=maintenance&&surface&&capabilities;
 return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_device_open(struct ssx3_vk_context *c,VkSurfaceKHR surface){
 enum ssx3_vk_status s=authority(c);if(s)return s;
 if(!c->instance)return refuse(c,SSX3_VK_NOT_READY,"device-open","Required instance is absent");
 if(c->device||c->command_pool||c->fence||c->closing||c->device_lost||c->command_state==SSX3_VK_POISONED)return refuse(c,SSX3_VK_BUSY,"device-open","Owner already contains device effects or is closing/quarantined");
 accepted(c);
 if(surface&&!c->surface_maintenance_ext)return refuse(c,SSX3_VK_EXTENSION,"device-open","Surface requires enabled EXTsurfaceMaintenance1 with dependencies");
 VkPhysicalDevice physicals[32];uint32_t count=0;VkResult r=VK_INCOMPLETE;
 for(unsigned retry=0;retry<4;retry++){
  count=0;r=vkEnumeratePhysicalDevices(c->instance,&count,NULL);
  if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkEnumeratePhysicalDevices/count",NULL);
  if(!count||count>32){char d[128];snprintf(d,sizeof d,"Required physical device count1..32 actual=%u",count);return refuse(c,SSX3_VK_ADAPTER,"physical-devices",d);}
  r=vkEnumeratePhysicalDevices(c->instance,&count,physicals);if(r!=VK_INCOMPLETE)break;
 }
 if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkEnumeratePhysicalDevices/list",NULL);
 VkExtensionProperties *extensions=NULL;uint32_t extension_count=0;
 unsigned software=0,driver_core=0;
 c->physical=VK_NULL_HANDLE;
 for(unsigned pass=0;pass<2&&!c->physical;pass++)for(uint32_t i=0;i<count;i++){
  VkPhysicalDevice gpu=physicals[i];
  VkPhysicalDeviceProperties p;vkGetPhysicalDeviceProperties(gpu,&p);
  if(p.deviceType==VK_PHYSICAL_DEVICE_TYPE_CPU){software=1;continue;}
  if(p.deviceType!=(pass?VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)||
     p.apiVersion<VK_API_VERSION_1_1)continue;
  uint32_t families=0;vkGetPhysicalDeviceQueueFamilyProperties(gpu,&families,NULL);
  if(!families||families>64)continue;
  VkQueueFamilyProperties queues[64];vkGetPhysicalDeviceQueueFamilyProperties(gpu,&families,queues);
  uint32_t q=0;
  for(;q<families;q++){
   if(!queues[q].queueCount||!(queues[q].queueFlags&VK_QUEUE_GRAPHICS_BIT))continue;
   if(surface){
    VkBool32 present=VK_FALSE;r=vkGetPhysicalDeviceSurfaceSupportKHR(gpu,q,surface,&present);
    if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkGetPhysicalDeviceSurfaceSupportKHR",NULL);
    if(!present)continue;
   }
   break;
  }
  if(q==families)continue;
  s=device_extensions(c,gpu,&extensions,&extension_count);if(s)return s;
  driver_core=c->instance_api>=VK_API_VERSION_1_2&&p.apiVersion>=VK_API_VERSION_1_2;
  int supported=driver_core||extension(extensions,extension_count,VK_KHR_DRIVER_PROPERTIES_EXTENSION_NAME);
  if(surface&&supported){
   supported=extension(extensions,extension_count,VK_KHR_SWAPCHAIN_EXTENSION_NAME)&&
             extension(extensions,extension_count,VK_EXT_SWAPCHAIN_MAINTENANCE_1_EXTENSION_NAME);
   if(supported){
    VkPhysicalDeviceSwapchainMaintenance1FeaturesEXT m={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SWAPCHAIN_MAINTENANCE_1_FEATURES_EXT};
    VkPhysicalDeviceFeatures2 features={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,.pNext=&m};
    vkGetPhysicalDeviceFeatures2(gpu,&features);supported=m.swapchainMaintenance1;
   }
  }
  if(!supported){free(extensions);extensions=NULL;continue;}
  c->physical=gpu;c->properties=p;c->queue_family=q;c->queue_timestamp_valid_bits=queues[q].timestampValidBits;
  break;
 }
 if(!c->physical)return refuse(c,software&&count==1?SSX3_VK_SOFTWARE:SSX3_VK_ADAPTER,"physical-device",
   "No compatible hardware Vulkan 1.1 graphics queue with required driver and presentation support");
 c->driver=(VkPhysicalDeviceDriverProperties){.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
 VkPhysicalDeviceProperties2 properties={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,.pNext=&c->driver};
 vkGetPhysicalDeviceProperties2(c->physical,&properties);c->properties=properties.properties;
 unsigned resolve_available=driver_core||(extension(extensions,extension_count,VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME)&&extension(extensions,extension_count,VK_KHR_DEPTH_STENCIL_RESOLVE_EXTENSION_NAME));
 VkPhysicalDeviceDepthStencilResolveProperties resolve_props={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_STENCIL_RESOLVE_PROPERTIES};
 if(resolve_available){VkPhysicalDeviceProperties2 rp={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,.pNext=&resolve_props};vkGetPhysicalDeviceProperties2(c->physical,&rp);}
 const char *enabled[12];uint32_t enabled_count=0;
#ifdef __linux__
 unsigned export_ready=0;
 if(surface&&extension(extensions,extension_count,VK_KHR_EXTERNAL_SEMAPHORE_FD_EXTENSION_NAME)){
  VkPhysicalDeviceExternalSemaphoreInfo query={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_SEMAPHORE_INFO,.handleType=VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT};
  VkExternalSemaphoreProperties props={.sType=VK_STRUCTURE_TYPE_EXTERNAL_SEMAPHORE_PROPERTIES};
  vkGetPhysicalDeviceExternalSemaphoreProperties(c->physical,&query,&props);
  if(props.externalSemaphoreFeatures&VK_EXTERNAL_SEMAPHORE_FEATURE_EXPORTABLE_BIT){
   enabled[enabled_count++]=VK_KHR_EXTERNAL_SEMAPHORE_FD_EXTENSION_NAME;export_ready=1;
  }
 }
#endif
 if(resolve_available&&!driver_core){enabled[enabled_count++]=VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME;enabled[enabled_count++]=VK_KHR_DEPTH_STENCIL_RESOLVE_EXTENSION_NAME;}
 if(!driver_core)enabled[enabled_count++]=VK_KHR_DRIVER_PROPERTIES_EXTENSION_NAME;
 VkPhysicalDeviceSwapchainMaintenance1FeaturesEXT maintenance={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SWAPCHAIN_MAINTENANCE_1_FEATURES_EXT};
 if(surface){
  maintenance.swapchainMaintenance1=VK_TRUE;
  enabled[enabled_count++]=VK_KHR_SWAPCHAIN_EXTENSION_NAME;enabled[enabled_count++]=VK_EXT_SWAPCHAIN_MAINTENANCE_1_EXTENSION_NAME;
 }
 VkPhysicalDeviceExtendedDynamicState3FeaturesEXT blend={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_3_FEATURES_EXT};
 VkPhysicalDeviceExtendedDynamicStateFeaturesEXT dynamic={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT,.pNext=&blend};
 unsigned use_dynamic=0;
 if(extension(extensions,extension_count,VK_EXT_EXTENDED_DYNAMIC_STATE_EXTENSION_NAME)&&
    extension(extensions,extension_count,VK_EXT_EXTENDED_DYNAMIC_STATE_3_EXTENSION_NAME)){
  VkPhysicalDeviceFeatures2 features={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,.pNext=&dynamic};
  vkGetPhysicalDeviceFeatures2(c->physical,&features);
  if(dynamic.extendedDynamicState&&blend.extendedDynamicState3ColorBlendEnable&&
     blend.extendedDynamicState3ColorBlendEquation&&blend.extendedDynamicState3ColorWriteMask){
   use_dynamic=1;
   enabled[enabled_count++]=VK_EXT_EXTENDED_DYNAMIC_STATE_EXTENSION_NAME;
   enabled[enabled_count++]=VK_EXT_EXTENDED_DYNAMIC_STATE_3_EXTENSION_NAME;
   blend=(VkPhysicalDeviceExtendedDynamicState3FeaturesEXT){
    .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_3_FEATURES_EXT,
    .extendedDynamicState3ColorBlendEnable=VK_TRUE,.extendedDynamicState3ColorBlendEquation=VK_TRUE,
    .extendedDynamicState3ColorWriteMask=VK_TRUE};
  }
 }
 unsigned use_fsr=0;
 uint32_t single_sample_rates=1u;
 VkPhysicalDeviceFragmentShadingRateFeaturesKHR fsr_enable={
  .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR
 };
 if((driver_core||resolve_available)&&
    extension(extensions,extension_count,VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME)){
  VkPhysicalDeviceFragmentShadingRateFeaturesKHR fsr_feat={
   .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR
  };
  VkPhysicalDeviceFeatures2 fsr_query={
   .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,.pNext=&fsr_feat
  };
  vkGetPhysicalDeviceFeatures2(c->physical,&fsr_query);
  PFN_vkGetPhysicalDeviceFragmentShadingRatesKHR get_fsr=
   (PFN_vkGetPhysicalDeviceFragmentShadingRatesKHR)vkGetInstanceProcAddr(
    c->instance,"vkGetPhysicalDeviceFragmentShadingRatesKHR");
  if(fsr_feat.pipelineFragmentShadingRate&&get_fsr){
   uint32_t rate_count=0;
   VkPhysicalDeviceFragmentShadingRateKHR rates[64];
   VkResult fr=VK_INCOMPLETE;
   for(unsigned retry=0;retry<4u;retry++){
    rate_count=0;
    fr=get_fsr(c->physical,&rate_count,NULL);
    if(fr!=VK_SUCCESS||!rate_count)break;
    if(rate_count>64u)rate_count=64u;
    for(uint32_t i=0;i<rate_count;i++)
     rates[i]=(VkPhysicalDeviceFragmentShadingRateKHR){
      .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_KHR
     };
    fr=get_fsr(c->physical,&rate_count,rates);
    if(fr!=VK_INCOMPLETE)break;
   }
   if(fr==VK_SUCCESS||fr==VK_INCOMPLETE){
    uint32_t mask=1u;
    for(uint32_t i=0;i<rate_count;i++){
     if(!(rates[i].sampleCounts&VK_SAMPLE_COUNT_1_BIT))continue;
     uint32_t w=rates[i].fragmentSize.width,h=rates[i].fragmentSize.height;
     if(w==1u&&h==1u)mask|=1u<<0;
     else if(w==2u&&h==1u)mask|=1u<<1;
     else if(w==1u&&h==2u)mask|=1u<<2;
     else if(w==2u&&h==2u)mask|=1u<<3;
    }
    if(mask&(1u<<3)){
     use_fsr=1u;
     single_sample_rates=mask;
     enabled[enabled_count++]=VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME;
     fsr_enable.pipelineFragmentShadingRate=VK_TRUE;
    }
   }
  }
 }
 free(extensions);vkGetPhysicalDeviceMemoryProperties(c->physical,&c->memory);
 memset(&c->enabled_features,0,sizeof c->enabled_features);
 VkPhysicalDeviceFeatures available_features;vkGetPhysicalDeviceFeatures(c->physical,&available_features);
 c->enabled_features.occlusionQueryPrecise=available_features.occlusionQueryPrecise;
 c->enabled_features.largePoints=available_features.largePoints;
 c->enabled_features.textureCompressionBC=available_features.textureCompressionBC;
 c->enabled_features.samplerAnisotropy=available_features.samplerAnisotropy;
 if(c->profile_fragments)
  c->enabled_features.pipelineStatisticsQuery=available_features.pipelineStatisticsQuery;
 void *device_pnext=NULL;
 if(surface){maintenance.pNext=device_pnext;device_pnext=&maintenance;}
 if(use_dynamic){blend.pNext=device_pnext;device_pnext=&dynamic;}
 if(use_fsr){fsr_enable.pNext=device_pnext;device_pnext=&fsr_enable;}
 float priority=1.0f;VkDeviceQueueCreateInfo queue={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=c->queue_family,.queueCount=1,.pQueuePriorities=&priority};
 VkDeviceCreateInfo info={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.pNext=device_pnext,.queueCreateInfoCount=1,.pQueueCreateInfos=&queue,.enabledExtensionCount=enabled_count,.ppEnabledExtensionNames=enabled,.pEnabledFeatures=&c->enabled_features};
 VkDevice device=VK_NULL_HANDLE;r=vkCreateDevice(c->physical,&info,NULL,&device);if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkCreateDevice",NULL);
 c->device=device;c->capture_fd=-1;
 c->fragment_shading_rate_enabled=use_fsr;
 c->single_sample_shading_rate_mask=single_sample_rates;
#ifdef __linux__
 c->draw_fd=-1;
 if(export_ready){
  PFN_vkGetSemaphoreFdKHR get_fd=(PFN_vkGetSemaphoreFdKHR)vkGetDeviceProcAddr(device,"vkGetSemaphoreFdKHR");
  if(get_fd){
   VkExportSemaphoreCreateInfo external={.sType=VK_STRUCTURE_TYPE_EXPORT_SEMAPHORE_CREATE_INFO,.handleTypes=VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT};
   VkSemaphoreCreateInfo create={.sType=VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,.pNext=&external};
   VkSemaphore ready=VK_NULL_HANDLE;
   r=vkCreateSemaphore(device,&create,NULL,&ready);
   if(r==VK_ERROR_DEVICE_LOST)return ssx3_vk_native_error(c,r,"vkCreateSemaphore/draw-ready",NULL);
   if(r==VK_SUCCESS){c->draw_ready=ready;c->export_ready=get_fd;}
  }
 }
#endif
 c->dynamic_draw=(struct ssx3_vk_dynamic_draw){0};
 if(use_dynamic){
  struct ssx3_vk_dynamic_draw commands={
   .CullMode=(PFN_vkCmdSetCullModeEXT)vkGetDeviceProcAddr(device,"vkCmdSetCullModeEXT"),
   .FrontFace=(PFN_vkCmdSetFrontFaceEXT)vkGetDeviceProcAddr(device,"vkCmdSetFrontFaceEXT"),
   .DepthTestEnable=(PFN_vkCmdSetDepthTestEnableEXT)vkGetDeviceProcAddr(device,"vkCmdSetDepthTestEnableEXT"),
   .DepthWriteEnable=(PFN_vkCmdSetDepthWriteEnableEXT)vkGetDeviceProcAddr(device,"vkCmdSetDepthWriteEnableEXT"),
   .DepthCompareOp=(PFN_vkCmdSetDepthCompareOpEXT)vkGetDeviceProcAddr(device,"vkCmdSetDepthCompareOpEXT"),
   .StencilTestEnable=(PFN_vkCmdSetStencilTestEnableEXT)vkGetDeviceProcAddr(device,"vkCmdSetStencilTestEnableEXT"),
   .StencilOp=(PFN_vkCmdSetStencilOpEXT)vkGetDeviceProcAddr(device,"vkCmdSetStencilOpEXT"),
   .ColorBlendEnable=(PFN_vkCmdSetColorBlendEnableEXT)vkGetDeviceProcAddr(device,"vkCmdSetColorBlendEnableEXT"),
   .ColorBlendEquation=(PFN_vkCmdSetColorBlendEquationEXT)vkGetDeviceProcAddr(device,"vkCmdSetColorBlendEquationEXT"),
   .ColorWriteMask=(PFN_vkCmdSetColorWriteMaskEXT)vkGetDeviceProcAddr(device,"vkCmdSetColorWriteMaskEXT"),
  };
  if(commands.CullMode&&commands.FrontFace&&commands.DepthTestEnable&&
     commands.DepthWriteEnable&&commands.DepthCompareOp&&commands.StencilTestEnable&&
     commands.StencilOp&&commands.ColorBlendEnable&&commands.ColorBlendEquation&&
     commands.ColorWriteMask)c->dynamic_draw=commands;
 }
 if(resolve_available){c->create_render_pass2=(PFN_vkCreateRenderPass2)vkGetDeviceProcAddr(device,driver_core?"vkCreateRenderPass2":"vkCreateRenderPass2KHR");c->depth_resolve_modes=resolve_props.supportedDepthResolveModes;c->stencil_resolve_modes=resolve_props.supportedStencilResolveModes;}
 c->wsi=surface!=VK_NULL_HANDLE;c->swapchain_maintenance_ext=c->wsi;
 vkGetDeviceQueue(c->device,c->queue_family,0,&c->queue);
 if(!c->queue)return refuse(c,SSX3_VK_NATIVE,"vkGetDeviceQueue","Native queue handle absent after device creation");
 VkCommandPoolCreateInfo pool={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,.queueFamilyIndex=c->queue_family};
 VkCommandPool command_pool=VK_NULL_HANDLE;r=vkCreateCommandPool(c->device,&pool,NULL,&command_pool);if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkCreateCommandPool",NULL);
 c->command_pool=command_pool;
 VkCommandBufferAllocateInfo alloc={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=c->command_pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};
 VkCommandBuffer command=VK_NULL_HANDLE;r=vkAllocateCommandBuffers(c->device,&alloc,&command);if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkAllocateCommandBuffers",NULL);
 c->command=command;
 VkFenceCreateInfo fence={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
 VkFence actual_fence=VK_NULL_HANDLE;r=vkCreateFence(c->device,&fence,NULL,&actual_fence);if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkCreateFence",NULL);
 c->fence=actual_fence;
 return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_child_open(struct ssx3_vk_context *c){
 enum ssx3_vk_status s=usable(c);if(s)return s;
 if(c->command_state==SSX3_VK_PENDING)return refuse(c,SSX3_VK_BUSY,"child-open","Pending command owns native resources");
 if(c->child_count==UINT32_MAX)return refuse(c,SSX3_VK_LIMIT,"child-open","Child counter exhausted");
 c->child_count++;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_child_close(struct ssx3_vk_context *c){
 enum ssx3_vk_status s=authority(c);if(s)return s;
 if(!c->child_count)return refuse(c,SSX3_VK_ARGUMENT,"child-close","Child counter underflow refused");
 s=ssx3_vk_retire_for_cleanup(c);if(s)return s;
 c->child_count--;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_memory_reserve(struct ssx3_vk_context *c,VkDeviceSize bytes){
 enum ssx3_vk_status s=usable(c);if(s)return s;
 if(c->command_state==SSX3_VK_PENDING)return refuse(c,SSX3_VK_BUSY,"memory-reserve","Pending command owns native allocations");
 if(c->memory_budget_bytes!=SSX3_VK_MEMORY_BUDGET||!bytes||c->memory_reserved_bytes>c->memory_budget_bytes||bytes>c->memory_budget_bytes-c->memory_reserved_bytes){
  if(c->memory_reservation_refusals<UINT64_MAX)c->memory_reservation_refusals++;
  char d[192];snprintf(d,sizeof d,"VkDeviceMemory reserve=%llu actualreserved=%llu requiredbudget=%llu",(unsigned long long)bytes,(unsigned long long)c->memory_reserved_bytes,(unsigned long long)c->memory_budget_bytes);return refuse(c,SSX3_VK_LIMIT,"memory-reserve",d);
 }
 c->memory_reserved_bytes+=bytes;
 if(c->memory_reserved_bytes>c->memory_peak_reserved_bytes)c->memory_peak_reserved_bytes=c->memory_reserved_bytes;
 return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_memory_release(struct ssx3_vk_context *c,VkDeviceSize bytes){
 enum ssx3_vk_status s=authority(c);if(s)return s;
 if(c->submission_in_use)return refuse(c,SSX3_VK_BUSY,"memory-release","Unretired submission still owns native allocations");
 if(!bytes||bytes>c->memory_reserved_bytes)return refuse(c,SSX3_VK_MEMORY,"memory-release","VkDeviceMemory reservation underflow refused");
 c->memory_reserved_bytes-=bytes;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_memory_type(struct ssx3_vk_context *c,uint32_t bits,VkMemoryPropertyFlags required,VkMemoryPropertyFlags preferred,uint32_t *out){
 enum ssx3_vk_status s=usable(c);if(s)return s;
 if(!out||!bits)return refuse(c,SSX3_VK_ARGUMENT,"memory-type","Required nonempty memoryTypeBits and output");
 uint32_t fallback=UINT32_MAX;
 for(uint32_t i=0;i<c->memory.memoryTypeCount;i++)if((bits&(1u<<i))&&(c->memory.memoryTypes[i].propertyFlags&required)==required){
  if((c->memory.memoryTypes[i].propertyFlags&preferred)==preferred){*out=i;return SSX3_VK_OK;}
  if(fallback==UINT32_MAX)fallback=i;
 }
 if(fallback!=UINT32_MAX){*out=fallback;return SSX3_VK_OK;}
 char d[192];snprintf(d,sizeof d,"No memory type: actualbits=%08x requiredflags=%08x preferred=%08x",bits,required,preferred);return refuse(c,SSX3_VK_MEMORY,"memory-type",d);
}
static enum ssx3_vk_status buffer_authority(struct ssx3_vk_context *c,struct ssx3_vk_buffer *b){
 enum ssx3_vk_status s=authority(c);if(s)return s;
 if(!b||b->original_self!=b||b->owner!=c||b->owner_cookie!=c->owner_cookie||!b->registered)return refuse(c,SSX3_VK_ARGUMENT,"buffer-authority","Required original buffer and matching live context cookie");
 return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_buffer_open(struct ssx3_vk_context *c,struct ssx3_vk_buffer *b,VkDeviceSize size,VkBufferUsageFlags usage,VkMemoryPropertyFlags required,VkMemoryPropertyFlags preferred){
 enum ssx3_vk_status s=usable(c);if(s)return s;
 if(!b||b->original_self||b->owner||b->buffer||b->memory||b->registered||!size||size>UINT64_C(1073741824)||!usage)return refuse(c,SSX3_VK_ARGUMENT,"buffer-open","Required empty original buffer, usage and size1..1GiB");
 s=ssx3_vk_child_open(c);if(s)return s;
 memset(b,0,sizeof *b);b->original_self=b;b->owner=c;b->owner_cookie=c->owner_cookie;b->registered=1;b->size=size;accepted(c);
 VkBufferCreateInfo info={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=size,.usage=usage,.sharingMode=VK_SHARING_MODE_EXCLUSIVE};
 VkBuffer buffer=VK_NULL_HANDLE;VkResult r=vkCreateBuffer(c->device,&info,NULL,&buffer);if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkCreateBuffer",NULL);
 b->buffer=buffer;
 VkMemoryRequirements requirements;vkGetBufferMemoryRequirements(c->device,b->buffer,&requirements);
 uint32_t type=0;s=ssx3_vk_memory_type(c,requirements.memoryTypeBits,required,preferred,&type);if(s)return s;
 s=ssx3_vk_memory_reserve(c,requirements.size);if(s)return s;
 VkMemoryAllocateInfo allocation={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=requirements.size,.memoryTypeIndex=type};
 VkDeviceMemory memory=VK_NULL_HANDLE;r=vkAllocateMemory(c->device,&allocation,NULL,&memory);
 if(r!=VK_SUCCESS){s=ssx3_vk_native_error(c,r,"vkAllocateMemory/buffer",NULL);(void)ssx3_vk_memory_release(c,requirements.size);return s;}
 b->memory=memory;b->allocation_size=requirements.size;b->properties=c->memory.memoryTypes[type].propertyFlags;
 r=vkBindBufferMemory(c->device,b->buffer,b->memory,0);if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkBindBufferMemory",NULL);
 if(b->properties&VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT){void *mapped=NULL;r=vkMapMemory(c->device,b->memory,0,VK_WHOLE_SIZE,0,&mapped);if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkMapMemory/buffer",NULL);b->mapped=mapped;}
 return SSX3_VK_OK;
}
static enum ssx3_vk_status buffer_access(struct ssx3_vk_context *c,struct ssx3_vk_buffer *b,VkDeviceSize offset,const void *p,VkDeviceSize bytes){
 enum ssx3_vk_status s=buffer_authority(c,b);if(s)return s;
 s=usable(c);if(s)return s;
 if(c->command_state==SSX3_VK_PENDING)return refuse(c,SSX3_VK_BUSY,"buffer-access","Pending command still owns buffer");
 if(!b->mapped||!(b->properties&VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT))return refuse(c,SSX3_VK_MEMORY,"buffer-access","Buffer is not actually host-visible and mapped");
 if(offset>b->size||bytes>b->size-offset||offset>SIZE_MAX||bytes>SIZE_MAX||(!p&&bytes))return refuse(c,SSX3_VK_LIMIT,"buffer-access","Required valid bounded host span and buffer range");
 return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_buffer_write(struct ssx3_vk_context *c,struct ssx3_vk_buffer *b,VkDeviceSize offset,const void *p,VkDeviceSize bytes){
 enum ssx3_vk_status s=buffer_access(c,b,offset,p,bytes);if(s)return s;accepted(c);
 if(bytes)memcpy((unsigned char*)b->mapped+(size_t)offset,p,(size_t)bytes);
 if(!(b->properties&VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)){
  VkMappedMemoryRange range={.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,.memory=b->memory,.offset=0,.size=VK_WHOLE_SIZE};
  VkResult r=vkFlushMappedMemoryRanges(c->device,1,&range);if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkFlushMappedMemoryRanges",NULL);
 }
 return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_buffer_read(struct ssx3_vk_context *c,struct ssx3_vk_buffer *b,VkDeviceSize offset,void *p,VkDeviceSize bytes){
 enum ssx3_vk_status s=buffer_access(c,b,offset,p,bytes);if(s)return s;accepted(c);
 if(!(b->properties&VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)){
  VkMappedMemoryRange range={.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,.memory=b->memory,.offset=0,.size=VK_WHOLE_SIZE};
  VkResult r=vkInvalidateMappedMemoryRanges(c->device,1,&range);if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkInvalidateMappedMemoryRanges",NULL);
 }
 if(bytes)memcpy(p,(unsigned char*)b->mapped+(size_t)offset,(size_t)bytes);
 return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_buffer_close(struct ssx3_vk_context *c,struct ssx3_vk_buffer *b){
 enum ssx3_vk_status s=authority(c);if(s)return s;
 if(b){if(!b->original_self&&!b->owner&&!b->owner_cookie&&!b->buffer&&!b->memory&&!b->mapped&&!b->size&&!b->allocation_size&&!b->properties&&!b->registered)return SSX3_VK_OK;}
 s=buffer_authority(c,b);if(s)return s;
 if(!c->device)return refuse(c,SSX3_VK_NOT_READY,"buffer-close","Parent logical device absent");
 s=ssx3_vk_retire_for_cleanup(c);if(s)return s;
 if(b->mapped){vkUnmapMemory(c->device,b->memory);b->mapped=NULL;}
 if(b->buffer){vkDestroyBuffer(c->device,b->buffer,NULL);b->buffer=VK_NULL_HANDLE;}
 if(b->memory){vkFreeMemory(c->device,b->memory,NULL);b->memory=VK_NULL_HANDLE;s=ssx3_vk_memory_release(c,b->allocation_size);if(s)return s;b->allocation_size=0;}
 s=ssx3_vk_child_close(c);if(s)return s;
 memset(b,0,sizeof *b);return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_command_begin(struct ssx3_vk_context *c){
 enum ssx3_vk_status s=usable(c);if(s)return s;
 if(c->submission_in_use||c->command_state!=SSX3_VK_IDLE)return refuse(c,SSX3_VK_BUSY,"command-begin","Required IDLE and no unretired submission");
 if(!c->command_pool||!c->command||!c->fence)return refuse(c,SSX3_VK_NOT_READY,"command-begin","Required complete command-pool/buffer/fence lifecycle");
 accepted(c);VkResult r=vkResetCommandPool(c->device,c->command_pool,0);
 if(r!=VK_SUCCESS){c->command_state=SSX3_VK_POISONED;return ssx3_vk_native_error(c,r,"vkResetCommandPool/begin",NULL);}
 VkCommandBufferBeginInfo info={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
 r=vkBeginCommandBuffer(c->command,&info);
 if(r!=VK_SUCCESS){c->command_state=SSX3_VK_EXECUTABLE;return ssx3_vk_native_error(c,r,"vkBeginCommandBuffer",NULL);}
 c->command_state=SSX3_VK_RECORDING;return ssx3_vk_timing_begin(c,&c->timing,c->command,0);
}
enum ssx3_vk_status ssx3_vk_command_submit(struct ssx3_vk_context *c,uint32_t waits,const VkSemaphore *wait_semaphores,const VkPipelineStageFlags *stages,uint32_t signals,const VkSemaphore *signal_semaphores){
 enum ssx3_vk_status s=usable(c);if(s)return s;
 if(c->command_state!=SSX3_VK_RECORDING)return refuse(c,SSX3_VK_BUSY,"command-submit","Required RECORDING command; submit retry is forbidden");
 if(waits>4||signals>4||(waits&&(!wait_semaphores||!stages))||(signals&&!signal_semaphores)||c->submitted==UINT64_MAX||c->attempted==UINT64_MAX||c->submission_in_use)return refuse(c,SSX3_VK_ARGUMENT,"command-submit","Required bounded<=4 valid wait/signal arrays and fresh submission ID");
 for(uint32_t i=0;i<waits;i++)if(!wait_semaphores[i]||!stages[i])return refuse(c,SSX3_VK_ARGUMENT,"command-submit","Required nonzero semaphore and destination stage mask");
 for(uint32_t i=0;i<signals;i++)if(!signal_semaphores[i])return refuse(c,SSX3_VK_ARGUMENT,"command-submit","Required nonzero signal semaphore");
 ssx3_vk_timing_end(&c->timing,c->command);
 VkResult r=vkEndCommandBuffer(c->command);c->command_state=SSX3_VK_EXECUTABLE;
 if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkEndCommandBuffer",NULL);
 r=vkResetFences(c->device,1,&c->fence);if(r!=VK_SUCCESS)return ssx3_vk_native_error(c,r,"vkResetFences/submit",NULL);
 VkSubmitInfo info={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.waitSemaphoreCount=waits,.pWaitSemaphores=wait_semaphores,.pWaitDstStageMask=stages,.commandBufferCount=1,.pCommandBuffers=&c->command,.signalSemaphoreCount=signals,.pSignalSemaphores=signal_semaphores};
 /* Exact raw-attempt identity exists even when native submit reports loss.
  * End/fence-reset failures above never create an attempt. */
 c->attempted++;c->submission_in_use=1;c->has_retirement_result=0;
 uint64_t timing_submit=ssx3_vk_timing_clock(&c->timing);
 if(c->timing.pool){c->timing.pending=1;c->timing.serial=c->attempted;}
 r=vkQueueSubmit(c->queue,1,&info,c->fence);
 uint64_t timing_after=ssx3_vk_timing_clock(&c->timing);
 if(timing_submit&&timing_after>=timing_submit)c->timing.submit_ns=timing_after-timing_submit;
 else if(timing_submit)c->timing.clock_failed=1;
 if(r!=VK_SUCCESS){
  if(r==VK_ERROR_OUT_OF_HOST_MEMORY||r==VK_ERROR_OUT_OF_DEVICE_MEMORY){c->submission_in_use=0;c->timing.pending=0;}
  else c->command_state=SSX3_VK_POISONED;
  return ssx3_vk_native_error(c,r,"vkQueueSubmit",r==VK_ERROR_OUT_OF_HOST_MEMORY||r==VK_ERROR_OUT_OF_DEVICE_MEMORY?"Guaranteed unsubmitted: resources/semaphores unaffected":"Execution uncertain; owner quarantined");
 }
 c->submitted++;c->command_state=SSX3_VK_PENDING;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_submit_draw_batch(struct ssx3_vk_context *c)
{
#ifdef __linux__
 if(c->export_ready&&c->service_pending&&c->capture_fd>=0){
  enum ssx3_vk_status status=ssx3_vk_command_submit(c,0,NULL,NULL,1,&c->draw_ready);
  if(status)return status;
  VkSemaphoreGetFdInfoKHR info={.sType=VK_STRUCTURE_TYPE_SEMAPHORE_GET_FD_INFO_KHR,.semaphore=c->draw_ready,.handleType=VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT};
  int fd=-1;
  VkResult result=c->export_ready(c->device,&info,&fd);
  if(result==VK_SUCCESS)c->draw_fd=fd;
  else{
   c->export_ready=NULL;
   if(result==VK_ERROR_DEVICE_LOST)return ssx3_vk_native_error(c,result,"vkGetSemaphoreFdKHR",NULL);
  }
  return SSX3_VK_OK;
 }
#endif
 return ssx3_vk_command_submit(c,0,NULL,NULL,0,NULL);
}
VkResult ssx3_vk_wait_fence(struct ssx3_vk_context *c,VkFence fence,uint64_t timeout,unsigned stream)
{
 const uint64_t slice=250000;
 if(!c->service_pending||c->closing||c->device_lost||timeout<=slice)
  return vkWaitForFences(c->device,1,&fence,VK_TRUE,timeout);
 struct timespec start;
 if(ssx3_host_monotonic(&start))return vkWaitForFences(c->device,1,&fence,VK_TRUE,timeout);
 uint64_t begin=(uint64_t)start.tv_sec*1000000000u+start.tv_nsec,remaining=timeout;
 unsigned serviced=0,waits=0,wakes=0;
 VkResult result;
#ifdef __linux__
 if(!stream&&fence==c->fence&&c->draw_fd>=0&&c->capture_fd>=0){
  struct pollfd events[2]={{c->draw_fd,POLLIN,0},{c->capture_fd,POLLIN,0}};
  for(;;){
   uint64_t budget=remaining<1000000?remaining:1000000;
   struct timespec interval={0,(long)budget};
   int n=ppoll(events,2,&interval,NULL);
   if(!n&&remaining>budget)serviced+=c->service_pending(c->wait_context)!=0;
   if(n>0&&(events[1].revents&POLLIN)){
    eventfd_t count;
    if(eventfd_read(c->capture_fd,&count)==0){
     ++waits;
     if(c->service_pending(c->wait_context)){++serviced;++wakes;}
    }else n=-1;
   }
   struct timespec now;
   if(ssx3_host_monotonic(&now))break;
   uint64_t end=(uint64_t)now.tv_sec*1000000000u+now.tv_nsec;
   if(end<begin)break;
   remaining=end-begin>=timeout?0:timeout-(end-begin);
   if(!remaining||n<=0||events[0].revents||events[1].revents!=POLLIN)break;
  }
 }
#endif
 for(;;){
  uint64_t span=waits<16?slice:1000000;
  if(span>remaining)span=remaining;
  result=vkWaitForFences(c->device,1,&fence,VK_TRUE,span);
  if(result!=VK_TIMEOUT||span==remaining)break;
  ++waits;
  serviced+=c->service_pending(c->wait_context)!=0;
  struct timespec now;
  if(ssx3_host_monotonic(&now))return vkWaitForFences(c->device,1,&fence,VK_TRUE,remaining-span);
  uint64_t end=(uint64_t)now.tv_sec*1000000000u+now.tv_nsec;
  if(end<begin||end-begin>=timeout)break;
  remaining=timeout-(end-begin);
 }
 if(waits&&c->profiling_enabled){
  uint64_t end=ssx3_frame_profile_clock(CLOCK_MONOTONIC);
  ssx3_frame_profile_log("NATIVE_FENCE_SERVICE stream=%u start_ns=%llu monotonic_ns=%llu intervals=%u captures=%u result=%d wake_captures=%u\n",
   stream,(unsigned long long)begin,(unsigned long long)end,waits,serviced,(int)result,wakes);
 }
 return result;
}
/* A real fence return qualifies only this attempt. Global cached loss alone
 * never means pending buffers/allocations may be freed. Cleanup callers obtain
 * disposal permission, not output/known-layout/publication authority. */
static VkResult wait_command_fence(struct ssx3_vk_context *c,uint64_t timeout_ns,unsigned cleanup){
 unsigned service=timeout_ns==SSX3_VK_WAIT_NS&&!cleanup&&!c->closing&&!c->device_lost;
 if(c->fence_spin_us&&service){
  struct timespec start,now;
  if(!ssx3_host_monotonic(&start)){
   const unsigned limit=16384;
   for(unsigned i=0;i<limit;i++){
    VkResult r=vkWaitForFences(c->device,1,&c->fence,VK_TRUE,0);
    if(r!=VK_TIMEOUT){
     if(r==VK_SUCCESS)c->fence_spin_ready++;
     return r;
    }
#if defined(_WIN32) && (defined(__x86_64__) || defined(_M_X64))
    _mm_pause();
#endif
    if((i&3u)!=3u)continue;
    if(ssx3_host_monotonic(&now))break;
    uint64_t elapsed=(uint64_t)(now.tv_sec-start.tv_sec)*UINT64_C(1000000000)+now.tv_nsec-start.tv_nsec;
    if(elapsed>=c->fence_spin_us*1000u||i+1==limit){
     timeout_ns=elapsed<timeout_ns?timeout_ns-elapsed:0;
     break;
    }
   }
   c->fence_spin_fallback++;
  }
 }
 if(service)return ssx3_vk_wait_fence(c,c->fence,timeout_ns,0);
 return vkWaitForFences(c->device,1,&c->fence,VK_TRUE,timeout_ns);
}
static enum ssx3_vk_status wait_attempt(struct ssx3_vk_context *c,uint64_t timeout_ns,unsigned cleanup){
 if(!c->device||!c->fence||!c->submission_in_use)return refuse(c,SSX3_VK_NOT_READY,"retirement-wait","Required actual attempted submission and its live device/fence");
 uint64_t timing_wait=ssx3_vk_timing_clock(&c->timing);
 VkResult r=wait_command_fence(c,timeout_ns,cleanup);
 ssx3_vk_timing_waited(&c->timing,timing_wait);
 c->retirement_result=r;c->has_retirement_result=1;
 if(r==VK_SUCCESS||r==VK_ERROR_DEVICE_LOST){
#ifdef __linux__
  if(c->draw_fd>=0){close(c->draw_fd);c->draw_fd=-1;}
#endif
  c->submission_in_use=0;c->retired_attempt=c->attempted;
  enum ssx3_vk_status timing=ssx3_vk_timing_retire(c,&c->timing,r);
  if(r==VK_ERROR_DEVICE_LOST)(void)ssx3_vk_native_error(c,r,cleanup?"vkWaitForFences/cleanup":"vkWaitForFences/command","Attempt retired for disposal only; output undefined");
  if(c->device_lost){c->command_state=SSX3_VK_POISONED;return cleanup?SSX3_VK_OK:SSX3_VK_DEVICE_LOST;}
  if(timing&&c->command_state==SSX3_VK_POISONED)return timing;
  c->command_state=SSX3_VK_IDLE;
  if(!cleanup)c->completed=c->submitted;
  return cleanup?SSX3_VK_OK:timing;
 }
 /* First cause remains in error; this actual return is separately observable
  * even when the first cause was DEVICE_LOST and this wait times out. */
 return ssx3_vk_native_error(c,r,cleanup?"vkWaitForFences/cleanup":"vkWaitForFences/command",NULL);
}
enum ssx3_vk_status ssx3_vk_command_wait(struct ssx3_vk_context *c,uint64_t timeout_ns){
 enum ssx3_vk_status s=authority(c);if(s)return s;
 if(timeout_ns>SSX3_VK_WAIT_NS)return refuse(c,SSX3_VK_LIMIT,"command-wait","Required finite timeout<=5000000000ns");
 if(c->command_state==SSX3_VK_POISONED&&!c->device_lost)return refuse(c,SSX3_VK_NATIVE,"command-wait","Uncertain nonlost execution remains quarantined");
 if(!c->submission_in_use||(c->command_state!=SSX3_VK_PENDING&&!c->device_lost))return refuse(c,c->device_lost?SSX3_VK_DEVICE_LOST:SSX3_VK_BUSY,"command-wait","Required actual unretired submission; never wait a known unqueued OOM fence");
 return wait_attempt(c,timeout_ns,0);
}
enum ssx3_vk_status ssx3_vk_command_discard(struct ssx3_vk_context *c){
 enum ssx3_vk_status s=authority(c);if(s)return s;
 if(c->device_lost)return SSX3_VK_DEVICE_LOST;
 if(c->submission_in_use||c->command_state==SSX3_VK_PENDING||c->command_state==SSX3_VK_POISONED)return refuse(c,SSX3_VK_BUSY,"command-discard","Pending/uncertain native work cannot be discarded");
 if(c->command_state==SSX3_VK_IDLE)return SSX3_VK_OK;
 VkResult r=vkResetCommandPool(c->device,c->command_pool,0);
 if(r!=VK_SUCCESS){c->command_state=SSX3_VK_POISONED;return ssx3_vk_native_error(c,r,"vkResetCommandPool/discard",NULL);}
 c->command_state=SSX3_VK_IDLE;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_retire_for_cleanup(struct ssx3_vk_context *c){
 enum ssx3_vk_status s=authority(c);if(s)return s;
 if(c->command_state==SSX3_VK_POISONED&&!c->device_lost)return refuse(c,SSX3_VK_NATIVE,"retire-for-cleanup","Uncertain nonlost execution remains quarantined");
 if(c->submission_in_use)return wait_attempt(c,SSX3_VK_WAIT_NS,1);
 /* Lost creates/begin/end/reset have no queue attempt. Wait-loss may already
  * have retired this attempt; never manufacture another wait or reset on loss. */
 if(c->device_lost)return SSX3_VK_OK;
 if(c->command_state==SSX3_VK_PENDING)return refuse(c,SSX3_VK_BUSY,"retire-for-cleanup","Pending state without tracked attempt is inconsistent");
 s=ssx3_vk_command_discard(c);
 if(s==SSX3_VK_DEVICE_LOST&&!c->submission_in_use)return SSX3_VK_OK;
 return s;
}
enum ssx3_vk_status ssx3_vk_msaa_capabilities(struct ssx3_vk_context*c,uint32_t*out){
 enum ssx3_vk_status s=usable(c);if(s)return s;if(!out)return refuse(c,SSX3_VK_ARGUMENT,"msaa-capabilities","output required");
 if(c->msaa_mask_known){*out=c->msaa_mask;return SSX3_VK_OK;}
 uint32_t mask=0;
 if(c->create_render_pass2&&(c->depth_resolve_modes&VK_RESOLVE_MODE_SAMPLE_ZERO_BIT)&&(c->stencil_resolve_modes&VK_RESOLVE_MODE_SAMPLE_ZERO_BIT)){
  VkImageFormatProperties color,depth;VkFormatProperties color_features,depth_features;
  vkGetPhysicalDeviceFormatProperties(c->physical,VK_FORMAT_R8G8B8A8_UNORM,&color_features);
  vkGetPhysicalDeviceFormatProperties(c->physical,VK_FORMAT_D32_SFLOAT_S8_UINT,&depth_features);
  VkFormatFeatureFlags cf=VK_FORMAT_FEATURE_TRANSFER_SRC_BIT|VK_FORMAT_FEATURE_TRANSFER_DST_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT|VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT|VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT;
  VkFormatFeatureFlags df=VK_FORMAT_FEATURE_TRANSFER_SRC_BIT|VK_FORMAT_FEATURE_TRANSFER_DST_BIT|VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT;
  VkResult a=vkGetPhysicalDeviceImageFormatProperties(c->physical,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_TYPE_2D,VK_IMAGE_TILING_OPTIMAL,VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,0,&color);
  VkResult b=vkGetPhysicalDeviceImageFormatProperties(c->physical,VK_FORMAT_D32_SFLOAT_S8_UINT,VK_IMAGE_TYPE_2D,VK_IMAGE_TILING_OPTIMAL,VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,0,&depth);
  if(a!=VK_SUCCESS&&a!=VK_ERROR_FORMAT_NOT_SUPPORTED)return ssx3_vk_native_error(c,a,"msaa-color-format",NULL);
  if(b!=VK_SUCCESS&&b!=VK_ERROR_FORMAT_NOT_SUPPORTED)return ssx3_vk_native_error(c,b,"msaa-depth-format",NULL);
  if(a==VK_SUCCESS&&b==VK_SUCCESS&&(color_features.optimalTilingFeatures&cf)==cf&&(depth_features.optimalTilingFeatures&df)==df&&(color.sampleCounts&VK_SAMPLE_COUNT_1_BIT)&&(depth.sampleCounts&VK_SAMPLE_COUNT_1_BIT)){
   VkSampleCountFlags counts=color.sampleCounts&depth.sampleCounts&c->properties.limits.framebufferColorSampleCounts&c->properties.limits.framebufferDepthSampleCounts&c->properties.limits.framebufferStencilSampleCounts;
   if(counts&VK_SAMPLE_COUNT_2_BIT)mask|=1u<<2;
   if(counts&VK_SAMPLE_COUNT_4_BIT)mask|=1u<<4;
  }
 }
 c->msaa_mask=mask;c->msaa_mask_known=1;*out=mask;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_device_close(struct ssx3_vk_context *c){
 if(c&&!c->original_self&&!c->owner_cookie&&!c->initialized&&!c->instance&&!c->physical&&!c->device&&!c->queue&&!c->command_pool&&!c->command&&!c->fence&&!c->child_count&&!c->memory_reserved_bytes&&!c->submission_in_use){
  if(!ssx3_host_is_main_thread())return SSX3_VK_THREAD;
  return SSX3_VK_OK;
 }
 enum ssx3_vk_status s=authority(c);if(s)return s;
 if(c->child_count||c->memory_reserved_bytes){char d[192];snprintf(d,sizeof d,"Required children=0 reserved=0; actual children=%u reserved=%llu",c->child_count,(unsigned long long)c->memory_reserved_bytes);return refuse(c,SSX3_VK_BUSY,"device-close",d);}
 c->closing=1;
 if(!c->device)return SSX3_VK_OK;
 s=ssx3_vk_retire_for_cleanup(c);if(s)return s;
 if(c->device){
  if(c->timing.pending)return SSX3_VK_BUSY;
#ifdef __linux__
  if(c->draw_ready){vkDestroySemaphore(c->device,c->draw_ready,NULL);c->draw_ready=VK_NULL_HANDLE;c->export_ready=NULL;}
#endif
  if(c->fence){vkDestroyFence(c->device,c->fence,NULL);c->fence=VK_NULL_HANDLE;}
  if(c->command_pool){vkDestroyCommandPool(c->device,c->command_pool,NULL);c->command_pool=VK_NULL_HANDLE;c->command=VK_NULL_HANDLE;}
  s=ssx3_vk_timing_close(c,&c->timing);if(s)return s;
  if(c->profiling_enabled)fprintf(stderr,"NATIVE_FENCE_POLL us=%u ready=%llu fallback=%llu\n",
   c->fence_spin_us,(unsigned long long)c->fence_spin_ready,(unsigned long long)c->fence_spin_fallback);
  if(c->profiling_enabled)fprintf(stderr,"NATIVE_BC_TEXTURES bc1=%llu bc2=%llu bc3=%llu uploaded=%llu expanded=%llu fallback=%llu\n",
   (unsigned long long)c->bc_images[0],(unsigned long long)c->bc_images[1],(unsigned long long)c->bc_images[2],
   (unsigned long long)c->bc_upload_bytes,(unsigned long long)c->bc_expanded_bytes,(unsigned long long)c->bc_fallbacks);
  fprintf(stderr,"NATIVE_VULKAN_RESOURCES peak_reserved_bytes=%llu budget_bytes=%llu reserve_refusals=%llu geometry_arena_fallbacks=%llu uniform_arena_fallbacks=%llu\n",(unsigned long long)c->memory_peak_reserved_bytes,(unsigned long long)c->memory_budget_bytes,(unsigned long long)c->memory_reservation_refusals,(unsigned long long)c->geometry_arena_fallbacks,(unsigned long long)c->uniform_arena_fallbacks);
  vkDestroyDevice(c->device,NULL);c->device=VK_NULL_HANDLE;c->queue=VK_NULL_HANDLE;
 }
 c->wsi=0;c->swapchain_maintenance_ext=0;c->create_render_pass2=NULL;c->depth_resolve_modes=0;c->stencil_resolve_modes=0;c->msaa_mask=0;c->msaa_mask_known=0;c->fragment_stat_sequence=0;c->fragment_stat_unavailable_logged=0;return SSX3_VK_OK;
}
enum ssx3_vk_status ssx3_vk_instance_close(struct ssx3_vk_context *c){
 if(c&&!c->original_self&&!c->owner_cookie&&!c->initialized&&!c->instance&&!c->physical&&!c->device&&!c->queue&&!c->command_pool&&!c->command&&!c->fence&&!c->child_count&&!c->memory_reserved_bytes&&!c->submission_in_use){
  if(!ssx3_host_is_main_thread())return SSX3_VK_THREAD;
  return SSX3_VK_OK;
 }
 enum ssx3_vk_status s=authority(c);if(s)return s;
 if(c->device||c->child_count||c->memory_reserved_bytes||c->submission_in_use)return refuse(c,SSX3_VK_BUSY,"instance-close","Required actual device/children/memory closed; borrowed surface owner must close surface first");
 if(c->instance)vkDestroyInstance(c->instance,NULL);
 struct ssx3_vk_error error=c->error;memset(c,0,sizeof *c);c->error=error;return SSX3_VK_OK;
}
