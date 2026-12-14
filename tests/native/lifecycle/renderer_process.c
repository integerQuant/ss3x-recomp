#include "lifecycle_host.h"
#include "media/media.h"
#include "media/package.h"
#include "platform/common/thread.h"
#include "shared_fixture_selection.h"
#include <SDL.h>
#include "frontend/ui/context_registration.h"
#include "services/game/game_music.h"
#include "player/manager/manager.h"
#include "player/manager/state3_pose_frame.h"
#include "gameplay/session/owner.h"
#include "frontend/riders/character_select.h"
#include "frontend/menus/bonus.h"
#include "audio/process/sound_process.h"
#include "frontend/startup/sound.h"
#include "frontend/ui/delegate.h"
#include "frontend/ui/progress.h"
#include "frontend/ui/text.h"
#include "frontend/ui/graph.h"
/* Focused native renderer construction fixture. MAIN owns the window and pumps
 * actual Vulkan requests; the Source thread owns the producer, process actor,
 * real file worker and all renderer/service objects. No game startup path. */
#include "rendering/startup/process.h"
#include "services/process/game_process_context.h"
#include "services/process/process_state_retirement.h"
#include "services/game/game_start_services.h"
#include "scene/lighting/palette_file.h"
#include "services/process/outer_process.h"
#include "media/save_signing.h"
#include "services/saves/autoload_context.h"
#include "services/saves/save_manager.h"
#include "services/saves/save_device.h"
#include <openssl/crypto.h>
#include "services/process/process_ui.h"
#include "services/modes/game_mode.h"
#include "rendering/textures/map_textures.h"
#include "services/process/process_startup.h"
#include "services/process/system_timezone.h"
#include "rendering/startup/graphics_owner.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "services/game/game_score_defaults.h"
#include "services/game/game_configuration.h"
#include "services/saves/game_save_encode.h"
#include "services/io/file_channel.h"
#include "services/io/async_file_load.h"
#include "services/process/game_scheduler.h"
#include "audio/movie/owner.h"
#include "rendering/frames/frame.h"
#include "rendering/scene/camera.h"
#include "scene/spatial/view_matrix_stack.h"
#include "rendering/startup/process_lights.h"
#include "rendering/frames/drain.h"
#include <string.h>
#include "services/process/process_callbacks.h"
#include "services/process/process_services.h"
#include "services/process/timer_service.h"
#include "services/numeric/renderer_numeric.h"
#include "services/process/execution_manager.h"
#include "input/input_engine.h"
#include "services/process/process_ui.h"
#include "rendering/textures/texture_table.h"
#include "rendering/frames/source.h"
#include <errno.h>
#include "media/startup_file.h"
#include "media/image_fs.h"
#include "startup/graphics.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

/* Measure the necessary integration run without changing any service clock. */
static void fixture_phase(const char *phase)
{
 struct timespec now;
 if(!clock_gettime(CLOCK_MONOTONIC,&now))
  fprintf(stderr,"FIXTURE_PHASE %s monotonic_s=%.6f\n",phase,
   (double)now.tv_sec+(double)now.tv_nsec/1000000000.0);
}

#include <limits.h>
#ifndef _WIN32
#include <sys/stat.h>
#include <sys/sysmacros.h>
#define DEVICE_IDENTITY "sysfs"
#else
#define DEVICE_IDENTITY "instance_id"
#endif

static atomic_int hud47_physical_request,hud47_physical_status;
int ssx3_test_hud47_physical_input(unsigned request)
{
 if(request){atomic_store(&hud47_physical_status,0);atomic_store(&hud47_physical_request,1);}
 return atomic_load(&hud47_physical_status);
}
static int hud47_physical_device(const char *path,unsigned *bus,char resolved[PATH_MAX])
{
#ifdef _WIN32
 return ssx3_test_controller(path,bus,resolved,PATH_MAX);
#else
 struct stat st;if(!path||stat(path,&st)||!S_ISCHR(st.st_mode))return ENODEV;
 char sys[128];int n=snprintf(sys,sizeof sys,"/sys/dev/char/%u:%u/device",major(st.st_rdev),minor(st.st_rdev));
 if(n<0||(size_t)n>=sizeof sys)return EOVERFLOW;
 if(!realpath(sys,resolved))return errno?errno:ENODEV;
 if(strstr(resolved,"/virtual/"))return ENOTSUP;
 char entry[PATH_MAX];n=snprintf(entry,sizeof entry,"%s/id/bustype",resolved);
 if(n<0||(size_t)n>=sizeof entry)return EOVERFLOW;
 FILE *file=fopen(entry,"r");
 if(file){int ok=fscanf(file,"%x",bus)==1;int error=ferror(file)?EIO:0;fclose(file);if(error)return error;if(!ok)return EINVAL;}
 else {
  n=snprintf(entry,sizeof entry,"%s/uevent",resolved);if(n<0||(size_t)n>=sizeof entry)return EOVERFLOW;
  file=fopen(entry,"r");if(!file)return errno?errno:ENODEV;
  char line[256];int found=0;while(fgets(line,sizeof line,file))if(sscanf(line,"HID_ID=%x:",bus)==1){found=1;break;}
  int error=ferror(file)?EIO:0;fclose(file);if(error)return error;if(!found)return ENODATA;
 }
 return *bus==3||*bus==5?0:ENOTSUP;
#endif
}
static void hud47_fixture_port_snapshot(ssx3_startup_native_graphics *core)
{
 static ssx3_host_input_selection bound;static uint64_t bound_token;static int failed;
 const char *enabled=getenv("SSX3_NATIVE_TEST_HUD47_DEVICE_MAP");if(!enabled||strcmp(enabled,"1")||failed)return;
 ssx3_host_input_selection selected={0};uint64_t token=0;
 if(ssx3_startup_native_graphics_input_port_snapshot(core,0,&selected,&token).code||!selected.id||!token){
  if(bound.id){fprintf(stderr,"HUD47_FIXTURE_PORT_LOST port=0\n");fflush(stderr);failed=1;}return;
 }
 if(bound.id){
  if(bound.id!=selected.id||bound.kind!=selected.kind||bound_token!=token){fprintf(stderr,"HUD47_FIXTURE_PORT_LOST port=0\n");fflush(stderr);failed=1;}return;
 }
 SDL_JoystickID instance=(SDL_JoystickID)(selected.id-1);int index=-1;
 for(int i=0;i<SDL_NumJoysticks();i++)if(SDL_JoystickGetDeviceInstanceID(i)==instance){index=i;break;}
 if(index<0||!SDL_GameControllerFromInstanceID(instance))return;
 const char *name=SDL_JoystickNameForIndex(index),*path=SDL_JoystickPathForIndex(index);
 char resolved[PATH_MAX];
#ifdef _WIN32
 if(!name||ssx3_test_controller(path,NULL,resolved,sizeof resolved)){
  fprintf(stderr,"HUD47_FIXTURE_PORT_LOST port=0\n");fflush(stderr);failed=1;return;
 }
#else
 struct stat st;char sys[128];
 if(!name||!path||stat(path,&st)||!S_ISCHR(st.st_mode)){fprintf(stderr,"HUD47_FIXTURE_PORT_LOST port=0\n");fflush(stderr);failed=1;return;}
 int n=snprintf(sys,sizeof sys,"/sys/dev/char/%u:%u/device",major(st.st_rdev),minor(st.st_rdev));
 if(n<0||(size_t)n>=sizeof sys||!realpath(sys,resolved)){fprintf(stderr,"HUD47_FIXTURE_PORT_LOST port=0\n");fflush(stderr);failed=1;return;}
#endif
 bound=selected;bound_token=token;
 fprintf(stderr,"HUD47_FIXTURE_PORT port=0 instance=%d id=%llu kind=%u token=%llu name=%s path=%s " DEVICE_IDENTITY "=%s\n",instance,(unsigned long long)selected.id,(unsigned)selected.kind,(unsigned long long)token,name,path,resolved);fflush(stderr);
}
static void hud47_physical_snapshot(ssx3_startup_native_graphics *core)
{
 static ssx3_host_input_selection bound;static uint64_t bound_token;
 const char *enabled=getenv("SSX3_NATIVE_TEST_HUD47_PHYSICAL");if(!enabled||strcmp(enabled,"1"))return;
 if(atomic_exchange(&hud47_physical_request,0)){bound=(ssx3_host_input_selection){0};bound_token=0;atomic_store(&hud47_physical_status,1);}
 int phase=atomic_load(&hud47_physical_status);if(phase<1||phase>=4)return;
 ssx3_host_input_selection selected={0};uint64_t token=0;
 if(ssx3_startup_native_graphics_input_port_snapshot(core,0,&selected,&token).code||!selected.id||!token){
  if(bound.id)atomic_store(&hud47_physical_status,-ENODEV);return;
 }
 SDL_JoystickID instance=(SDL_JoystickID)(selected.id-1);
 SDL_GameController *controller=SDL_GameControllerFromInstanceID(instance);
 if(!controller){atomic_store(&hud47_physical_status,-ENODEV);return;}
 if(bound.id&&(bound.id!=selected.id||bound.kind!=selected.kind||bound_token!=token)){atomic_store(&hud47_physical_status,-ESTALE);return;}
 if(!bound.id){
  int index=-1;for(int i=0;i<SDL_NumJoysticks();i++)if(SDL_JoystickGetDeviceInstanceID(i)==instance){index=i;break;}
  if(selected.kind!=SSX3_HOST_INPUT_PHYSICAL||index<0||SDL_JoystickIsVirtual(index)){atomic_store(&hud47_physical_status,-ENOTSUP);return;}
  const char *path=SDL_JoystickPathForIndex(index);char resolved[PATH_MAX];unsigned bus=0;
  int error=hud47_physical_device(path,&bus,resolved);if(error){atomic_store(&hud47_physical_status,-error);return;}
  bound=selected;bound_token=token;const char *name=SDL_JoystickNameForIndex(index);
  fprintf(stderr,"HUD47_PHYSICAL_DEVICE port=0 instance=%d id=%llu token=%llu bus=%x vendor=%04x product=%04x name=%s path=%s " DEVICE_IDENTITY "=%s\n",instance,(unsigned long long)bound.id,(unsigned long long)token,bus,(unsigned)SDL_JoystickGetDeviceVendor(index),(unsigned)SDL_JoystickGetDeviceProduct(index),name?name:"?",path,resolved);fflush(stderr);
 }
 int down=SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_A)!=0;
 int next=phase==1&&!down?2:phase==2&&down?3:phase==3&&!down?4:phase;
 if(next!=phase){fprintf(stderr,"HUD47_PHYSICAL_EDGE port=0 instance=%d phase=%d->%d A=%d ms=%llu\n",instance,phase,next,down,(unsigned long long)SDL_GetTicks64());fflush(stderr);atomic_store(&hud47_physical_status,next);}
}

int ssx3_test_grid_setting(struct ssx3_renderer_process *,
 const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t);
int ssx3_test_grid_stream(struct ssx3_renderer_process *,struct ssx3_native_file_channel *,struct ssx3_native_game_scheduler *,const void *,size_t,const void *,size_t,struct ssx3_course_progress *,const void *,size_t,struct ssx3_game_services_owner *,struct ssx3_command_banks *,const struct ssx3_game_mode_selection *);
int ssx3_test_player_speech_loan(struct ssx3_native_sound_context *,struct ssx3_command_banks *,const struct ssx3_game_mode_selection *,const int *,struct ssx3_game_services_data *,struct ssx3_native_game_action_owner *,int score_scope);
int ssx3_test_grid_metadata(struct ssx3_renderer_process *,
 const void *,size_t,const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t,const void *,size_t,const void *,size_t);
int ssx3_test_grid_metadata_complete(struct ssx3_renderer_process *,
 const void *,size_t,const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t,const void *,size_t);
int ssx3_test_grid_light(struct ssx3_renderer_process *,const void *,size_t,
 const void *,size_t,const void *,size_t);
int ssx3_test_grid_property(struct ssx3_renderer_process *,
 const void *,size_t,const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t,const void *,size_t,const void *,size_t,
 const void *,size_t,const void *,size_t);
static void cue104_input_snapshot(ssx3_startup_native_graphics *core)
{
 static uint64_t last;static unsigned samples;
 if(!ssx3_startup_native_graphics_input_attached(core))return;
 const char *enabled=getenv("SSX3_NATIVE_TEST_AUDIO46_CUE104");
 if(!enabled||strcmp(enabled,"1")||samples>=300)return;
 uint64_t now=SDL_GetTicks64();if(samples&&now-last<1000)return;
 last=now;++samples;
 ssx3_host_input_sdl_device_info items[SSX3_HOST_INPUT_MAX_DEVICES];uint32_t count=0;int error=0;
 struct ssx3_native_gpu_window_outcome outcome=ssx3_startup_native_graphics_input_roster(core,items,SSX3_HOST_INPUT_MAX_DEVICES,&count);
 ssx3_host_input_code code=outcome.input.host;error=outcome.input.native_error;
 struct timespec monotonic={0};clock_gettime(CLOCK_MONOTONIC,&monotonic);
 fprintf(stderr,"AUDIO46_INPUT_MAIN monotonic=%lld.%09ld sample=%u ms=%llu key_focus_any=%d focus_window_flags=%x roster_result=%d host_code=%d error=%d count=%u\n",(long long)monotonic.tv_sec,monotonic.tv_nsec,samples,(unsigned long long)now,SDL_GetKeyboardFocus()!=NULL,SDL_GetKeyboardFocus()?(unsigned)SDL_GetWindowFlags(SDL_GetKeyboardFocus()):0u,(int)outcome.code,(int)code,error,count);
 if(!outcome.code&&code==SSX3_HOST_INPUT_OK&&!error)for(uint32_t i=0;i<count;i++){
  const char *path=NULL;int n=SDL_NumJoysticks();for(int j=0;j<n;j++)if(SDL_JoystickGetDeviceInstanceID(j)==items[i].instance_id){path=SDL_JoystickPathForIndex(j);break;}
  fprintf(stderr,"AUDIO46_INPUT_ROSTER sample=%u instance=%d id=%llu kind=%u gamecontroller=%u name=%s path=%s\n",samples,items[i].instance_id,(unsigned long long)items[i].selection.id,(unsigned)items[i].selection.kind,items[i].is_game_controller,items[i].name_available?items[i].name:"?",path?path:"?");
 }
 for(unsigned port=0;port<4;port++){
  ssx3_host_input_selection selection={0};uint64_t token=0;
  if(ssx3_startup_native_graphics_input_port_snapshot(core,port,&selection,&token).code)continue;
  SDL_GameController *controller=selection.id?SDL_GameControllerFromInstanceID((SDL_JoystickID)(selection.id-1)):NULL;
  unsigned buttons=0;int axis[SDL_CONTROLLER_AXIS_MAX]={0};
  if(controller){for(int i=0;i<SDL_CONTROLLER_BUTTON_MAX&&i<32;i++)if(SDL_GameControllerGetButton(controller,(SDL_GameControllerButton)i))buttons|=1u<<i;
   for(int i=0;i<SDL_CONTROLLER_AXIS_MAX;i++)axis[i]=SDL_GameControllerGetAxis(controller,(SDL_GameControllerAxis)i);}
  fprintf(stderr,"AUDIO46_INPUT_PORT sample=%u port=%u id=%llu kind=%u token=%llu sdl_open=%d buttons=%x axes=%d,%d,%d,%d,%d,%d\n",samples,port,(unsigned long long)selection.id,(unsigned)selection.kind,(unsigned long long)token,controller!=NULL,buttons,axis[0],axis[1],axis[2],axis[3],axis[4],axis[5]);
 }
 fflush(stderr);
}
struct fixture_asset {void *bytes;size_t size;};
struct fixture { struct ssx3_native_execution_manager **execution_slot; struct fixture_asset grid[34];
 struct ssx3_native_process_state_retirement state_retirement;
 struct ssx3_native_execution_manager *state_execution,*state_previous_execution;
 unsigned state_workers_joined,state_execution_borrowed,input_worker_cancelled;int state_retirement_error;
 struct ssx3_game_services_data *service_data;
 ssx3_startup_native_graphics *core; ssx3_image_fs *fs;
 const void *xbe; size_t xbe_bytes; const char *settings_path; atomic_int done, failed;
 ssx3_host_directory save_fd;unsigned char *save_key,*save_platform_key;size_t save_key_bytes,save_platform_key_bytes;
 atomic_int capture_arm,capture_armed,capture_movie,capture_seen,capture_nonblack,close_probe;
 atomic_int model_capture_request,model_capture_seen;
 unsigned char *model_baseline;size_t model_baseline_bytes,model_changed_pixels;
 uint32_t model_width,model_height;size_t model_stride;
 double model_cpu_ms[2],model_wall_ms[2];
 const char *model_capture_folder;
 int player_score_scope; /* Separate real fixture-owner lifetime. */
 struct ssx3_native_process_services *process_services;
};
static void fail(struct fixture *f,const char *where,int detail)
{ if(!atomic_exchange(&f->failed,1))fprintf(stderr,"%s: %d\n",where,detail); }
static void check_model_pixels(struct fixture *f,const ssx3_native_window_view *view,int mode)
{
 const struct ssx3_frame_present_receipt *receipt=view->receipt;
 uint32_t width=receipt?receipt->width:0,height=receipt?receipt->height:0;
 if(!receipt||receipt->source.kind!=SSX3_FRAME_PRESENT_JOB_IMAGE||!view->pixel_defined||
    !view->rgba||!width||!height||width>view->row_stride/4||height>view->bytes/view->row_stride){
  fail(f,"model composite readback",mode);return;
 }
 if(mode==1){
  f->model_baseline=malloc(view->bytes);if(!f->model_baseline){fail(f,"model baseline allocation",ENOMEM);return;}
  memcpy(f->model_baseline,view->rgba,view->bytes);f->model_baseline_bytes=view->bytes;
  f->model_width=width;f->model_height=height;f->model_stride=view->row_stride;
 }else{
  if(!f->model_baseline||f->model_baseline_bytes!=view->bytes||f->model_width!=width||
     f->model_height!=height||f->model_stride!=view->row_stride){fail(f,"model capture extent changed",mode);return;}
  for(uint32_t y=0;y<height;y++)for(uint32_t x=0;x<width;x++){
   size_t at=(size_t)y*view->row_stride+(size_t)x*4;
   if(memcmp(f->model_baseline+at,view->rgba+at,3))++f->model_changed_pixels;
  }
  free(f->model_baseline);f->model_baseline=NULL;
 }
 if(f->model_capture_folder){
  char path[4096];int n=snprintf(path,sizeof path,"%s/%s",f->model_capture_folder,
   mode==1?"frontend-ui-only.ppm":"frontend-model-ui.ppm");
  if(n<0||(size_t)n>=sizeof path){fail(f,"model capture pathname",EOVERFLOW);return;}
  FILE *out=ssx3_test_capture(path,0);if(!out){fail(f,"model capture open",errno);return;}
  unsigned char *row=malloc((size_t)width*3);
  if(!row){fclose(out);fail(f,"model capture row",ENOMEM);return;}
  int okay=fprintf(out,"P6\n%u %u\n255\n",width,height)>0;
  for(uint32_t y=0;okay&&y<height;y++){
   for(uint32_t x=0;x<width;x++)memcpy(row+x*3,view->rgba+(size_t)y*view->row_stride+(size_t)x*4,3);
   okay=fwrite(row,3,width,out)==width;
  }
  free(row);if(fclose(out))okay=0;if(!okay)fail(f,"model capture write",EIO);
 }
}
/* Stack inputs are deliberately overwritten before the real MAIN batch runs. */
static int queue_owned_quads(struct ssx3_renderer *r)
{
 float matrix[16];ssx3_native_original_orthographic(matrix,0,640,480,0,0,1);
 const struct ssx3_graphics_material_inputs inputs={0};
 for(unsigned n=0;n<8;n++){
  struct ssx3_vk_glyph_vertex v[4]={0};struct ssx3_vk_glyph_uniforms u={0};
  for(unsigned row=0;row<4;row++)for(unsigned col=0;col<4;col++)u.final_transform[row][col]=matrix[col*4+row];
  memcpy(u.viewport_scale,r->uploaded_viewport_scale,sizeof u.viewport_scale);memcpy(u.viewport_bias,r->uploaded_viewport_bias,sizeof u.viewport_bias);
  for(unsigned i=0;i<4;i++){v[i].position[0]=(n&1u?320.0f:0.0f)+(i&1u?320.0f:0.0f);v[i].position[1]=i&2u?480.0f:0.0f;v[i].color_argb=n&1u?0xff0000ffu:0xffff0000u;}
  struct ssx3_vk_runtime_draw_request q={0};if(!ssx3_renderer_draw_request(r,&q))return 0;
  q.vertices=v;q.vertex_count=4;q.vertex_layout=SSX3_VK_VERTEX_GLYPH;q.glyph_uniforms=&u;
  q.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;q.fragment_kind=SSX3_VK_FRAGMENT_LINE_FOG;q.fog_enabled=0;
  if(!ssx3_graphics_queue_draw(r->graphics,&q,&inputs))return 0;
  memset(v,0,sizeof v);memset(&u,0,sizeof u);
 }
 return r->graphics->packet_count==8;
}
/* Leave a real admitted draw owner for process retirement to consume. */
static int leave_draw_for_retirement(struct ssx3_renderer *r)
{
 float matrix[16];ssx3_native_original_orthographic(matrix,0,640,480,0,0,1);
 struct ssx3_vk_glyph_vertex v[4]={0};struct ssx3_vk_glyph_uniforms u={0};
 for(unsigned row=0;row<4;row++)for(unsigned col=0;col<4;col++)u.final_transform[row][col]=matrix[col*4+row];
 memcpy(u.viewport_scale,r->uploaded_viewport_scale,sizeof u.viewport_scale);
 memcpy(u.viewport_bias,r->uploaded_viewport_bias,sizeof u.viewport_bias);
 for(unsigned i=0;i<4;i++){v[i].position[0]=i&1u?640.0f:0.0f;v[i].position[1]=i&2u?480.0f:0.0f;v[i].color_argb=0xffffffffu;}
 struct ssx3_vk_runtime_draw_request q={0};
 if(!ssx3_renderer_set_targets(r,r->default_color_target,r->default_depth_target)||!ssx3_renderer_draw_request(r,&q))return 0;
 q.vertices=v;q.vertex_count=4;q.vertex_layout=SSX3_VK_VERTEX_GLYPH;q.glyph_uniforms=&u;
 q.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;q.fragment_kind=SSX3_VK_FRAGMENT_LINE_FOG;q.fog_enabled=0;
 const struct ssx3_graphics_material_inputs inputs={0};
 return ssx3_graphics_draw_begin_material(r->graphics,&q,&inputs)&&r->graphics->draw_active;
}
static void check_packet_pixels(struct fixture *f,const ssx3_native_window_view *view,unsigned inverse)
{
 const struct ssx3_frame_present_receipt *r=view->receipt;
 if(!r||!view->pixel_defined||!view->rgba||!r->viewport_width||!r->viewport_height){fail(f,"GPU packet pixels unavailable",0);return;}
 uint32_t y=r->viewport_y+r->viewport_height/2;
 for(unsigned side=0;side<2;side++){
  uint32_t x=r->viewport_x+r->viewport_width*(side?3u:1u)/4u;size_t offset=(size_t)y*view->row_stride+(size_t)x*4;
  if(offset+4>view->bytes){fail(f,"GPU packet capture bounds",0);return;}
  unsigned expected[4]={side?0u:255u,0u,side?255u:0u,255u};
  for(unsigned i=0;i<3;i++)if(inverse)expected[i]=255u-expected[i];
  for(unsigned i=0;i<4;i++)if(abs((int)view->rgba[offset+i]-(int)expected[i])>2){fail(f,"GPU packet or gamma color",(int)(side*4+i));return;}
 }
}

static uint32_t retained_callback(void *context,uint32_t argument,uint32_t late)
{ (void)context;(void)argument;(void)late;return 0; }
static void prior_file_failure(void *context)
{ atomic_fetch_add((atomic_uint *)context,1); }
static ssx3_native_graphics_outcome settle(ssx3_startup_native_graphics_producer *p,
 ssx3_native_graphics_outcome o,ssx3_native_graphics_receipt *receipt)
{
 while(ssx3_startup_native_graphics_operation_pending(p)==1 &&
       (o.code==SSX3_NATIVE_GRAPHICS_TIMEOUT || o.code==SSX3_NATIVE_GRAPHICS_BUSY)) {
  struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
  o=ssx3_startup_native_graphics_resume(p,receipt);
 }
 return o;
}
/* Exercise actual worker service/file/decode/upload consumers, with the task
 * and all output storage alive until the real execution manager joins them. */
struct resource_task {
 struct ssx3_native_execution_task task;
 struct ssx3_game_services_owner *services;
 struct ssx3_native_first_state_process *frontend;
 struct ssx3_native_first_state *ui;
 struct ssx3_game_configuration *first,*second;
 const struct ssx3_map_texture_catalog *course_catalog;
 unsigned fonts,completed;
};
static void load_resources(struct ssx3_native_execution_task *base)
{
 struct resource_task *task=(struct resource_task *)base;int error=0;
 if(!ssx3_game_services_configuration(task->services,&task->first,&error)||
    !ssx3_game_services_configuration(task->services,&task->second,&error)){
  base->native_error=error?error:EIO;return;
 }
 if(task->course_catalog){
  struct ssx3_course_descriptor row;int32_t count=0;uint32_t bits;
  error=ssx3_game_services_course_count(task->services,task->course_catalog->maps[0].key,&count);
  if(!error)error=ssx3_game_services_course_descriptor(task->services,task->course_catalog->maps[0].key,&row);
  memcpy(&bits,&count,4);
  if(error||bits!=task->course_catalog->maps[0].tail[0]||memcmp(&row,&task->course_catalog->maps[0],sizeof row)){base->native_error=error?error:EIO;return;}
 }
 if(task->fonts){
  error=ssx3_renderer_texture_marks_snapshot(task->frontend->renderer);
  if(error){base->native_error=error;return;}
  if(!ssx3_native_process_fonts_start(task->frontend,&error)){
   base->native_error=error?error:EIO;return;
  }
 }
 if(task->ui){
  if(!ssx3_native_first_state_locale_frontend(task->ui,&error)||
     !ssx3_native_first_state_ui_load(task->ui)){base->native_error=error?error:EIO;return;}
 }
 task->completed=1;
}
/* Exercise shutdown while the existing real worker owns a task and has
 * completed a Source loan. The context remains live through the actual join. */
struct quiesce_task {
 struct ssx3_native_execution_task task;
 struct ssx3_native_execution_manager *manager;
 atomic_int parked,stop_seen;
 int reentry_result,reentry_error,reentry_stopping,reentry_pending,reentry_status;
};
static int quiesce_deadline(struct timespec *deadline)
{
 if(clock_gettime(CLOCK_MONOTONIC,deadline))return errno;
 deadline->tv_sec+=10;return 0;
}
static int quiesce_pause(const struct timespec *deadline)
{
 struct timespec now,delay={0,1000000};
 if(clock_gettime(CLOCK_MONOTONIC,&now))return errno;
 if(now.tv_sec>deadline->tv_sec||
    (now.tv_sec==deadline->tv_sec&&now.tv_nsec>=deadline->tv_nsec))return ETIMEDOUT;
 if(nanosleep(&delay,NULL)&&errno!=EINTR)return errno;
 return 0;
}
static void quiesce_reentry(void *context)
{
 struct quiesce_task *test=context;
 test->reentry_result=ssx3_native_execution_manager_quiesce(test->manager,NULL,NULL,&test->reentry_error);
 test->reentry_stopping=ssx3_native_execution_manager_stopping(test->manager);
 test->reentry_pending=ssx3_native_execution_manager_pending(test->manager)==&test->task;
 test->reentry_status=ssx3_native_execution_manager_status(test->manager);
}
static void quiesce_worker(struct ssx3_native_execution_task *base)
{
 struct quiesce_task *test=(struct quiesce_task *)base;int error=0;
 if(!ssx3_native_execution_manager_call_source(test->manager,quiesce_reentry,test,&error)){
  base->native_error=error?error:EIO;return;
 }
 struct timespec deadline;error=quiesce_deadline(&deadline);
 if(error){base->native_error=error;return;}
 atomic_store(&test->parked,1);
 while(!ssx3_native_execution_manager_stopping(test->manager)){
  error=quiesce_pause(&deadline);if(error){base->native_error=error;return;}
 }
 atomic_store(&test->stop_seen,1);
}
struct quiesce_pump {struct ssx3_native_file_channel *files;struct timespec deadline;};
static int quiesce_file_pump(void *context,int *error)
{
 struct quiesce_pump *pump=context;
 if(!ssx3_native_file_pump_actor(pump->files,error))return 0;
 *error=quiesce_pause(&pump->deadline);return !*error;
}
int ssx3_test_loader30_fatal_verified(void);
static int retire_lifecycle_states(struct fixture *f,struct ssx3_native_first_state_process *p,
 unsigned input_shutdown,int *done)
{
 *done=0;
 struct ssx3_native_game_process_context *process=p->process_context;
 struct ssx3_native_game_process_input *engine=process?process->engine:NULL;
 if(!engine){
  if(f->state_retirement.engine||p->published_frontend||p->published_next_frontend||p->constructing_frontend)return EBUSY;
  *done=1;return 0;
 }
 if(!f->state_retirement.engine&&!engine->loop.current&&!engine->loop.next&&
    !p->published_frontend&&!p->published_next_frontend&&!p->constructing_frontend&&
    !process->module_owner&&!process->gameplay&&!process->published_game_module&&
    !(input_shutdown&&engine->input)){*done=1;return 0;}
 struct quiesce_pump pump={.files=p->files};int error=quiesce_deadline(&pump.deadline);
 if(error)return error;
 if(!f->state_workers_joined){
  struct ssx3_native_execution_manager *actual=engine->input?
   ssx3_native_process_input_execution(engine->input):engine->loop.execution;
  if(engine->input&&actual!=engine->loop.execution)return EBUSY;
  if(f->state_execution&&f->state_execution!=actual)return EBUSY;
  if(actual&&f->execution_slot&&!f->state_execution){
   struct ssx3_native_execution_manager *previous=*f->execution_slot;
   if(previous!=actual){
    if(previous&&ssx3_native_execution_manager_pending(previous))return EBUSY;
    f->state_previous_execution=previous;f->state_execution_borrowed=1;*f->execution_slot=actual;
   }
   f->state_execution=actual;
  }
  if(actual){
   if(!p->files)return ENODEV;
   int joined=0,worker_error=0;
   if(engine->input&&(!engine->run_completed||engine->native_failure)){
    struct ssx3_native_game_process_input_result result={0};
    joined=ssx3_native_game_process_abort_workers(engine,&result);worker_error=result.native_error;
   }else joined=ssx3_native_execution_manager_quiesce(actual,quiesce_file_pump,&pump,&worker_error);
   if(!joined)return worker_error?worker_error:EBUSY;
   int expected_cancel=worker_error==ECANCELED&&((engine->input&&f->input_worker_cancelled)||engine->loop.host_cancelled||
    (p->published_frontend&&p->published_frontend->worker_host_cancelled));
   if(expected_cancel&&engine->input)f->input_worker_cancelled=1;
   int expected_fatal=worker_error==ERANGE&&getenv("SSX3_NATIVE_TEST_LOADER30_FATAL")&&ssx3_test_loader30_fatal_verified();
   if(worker_error&&!expected_cancel&&!expected_fatal&&!f->state_retirement_error)f->state_retirement_error=worker_error;
  }
  f->state_workers_joined=1;
 }
 for(;;){
  struct ssx3_renderer_process *render=process->startup?process->startup->renderer_process:NULL;
  error=0;
  if(render&&render->renderer&&!render->renderer->fatal_quiesced&&
     (ssx3_renderer_has_error(&render->renderer->renderer)||
      (render->renderer->renderer.graphics&&render->renderer->renderer.graphics->failed)))
   error=ssx3_renderer_process_quiesce_failure(render);
  if(!error)error=ssx3_native_process_state_retirement_continue(&f->state_retirement,engine,p,done);
  if(f->state_retirement.consumed_error&&!f->state_retirement_error)
   f->state_retirement_error=f->state_retirement.consumed_error;
  if(*done){
   if(error&&!f->state_retirement_error)f->state_retirement_error=error;
   if(f->state_execution_borrowed){
    if(!f->execution_slot||*f->execution_slot!=f->state_execution){*done=0;return EBUSY;}
    *f->execution_slot=f->state_previous_execution;
   }
   int closed=ssx3_native_process_state_retirement_close(&f->state_retirement);
   if(closed){*done=0;return closed;}
   error=f->state_retirement_error;f->state_retirement_error=0;f->state_workers_joined=0;
   f->state_execution=NULL;f->state_previous_execution=NULL;f->state_execution_borrowed=0;return error;
  }
  if(error!=EAGAIN&&error!=EBUSY)return error?error:EIO;
  if(!p->files)return ENODEV;
  int native=0;if(!ssx3_native_file_pump_actor(p->files,&native))return native?native:EIO;
  native=quiesce_pause(&pump.deadline);if(native)return native;
 }
}
static int check_execution_quiesce(struct ssx3_native_execution_manager *manager,
 struct ssx3_native_file_channel *files,int *error)
{
 struct quiesce_task test={.task={.run=quiesce_worker},.manager=manager};
 atomic_init(&test.parked,0);atomic_init(&test.stop_seen,0);
 struct quiesce_pump pump={.files=files};int failure=quiesce_deadline(&pump.deadline);
 if(failure){*error=failure;return 0;}
 if(!ssx3_native_execution_manager_submit(manager,&test.task,error))return 0;
 while(!atomic_load(&test.parked)){
  if(!ssx3_native_execution_manager_service_callback(manager,&failure)||
     !ssx3_native_file_pump_actor(files,&failure))break;
  if(!ssx3_native_execution_manager_pending(manager)){failure=test.task.native_error?test.task.native_error:EIO;break;}
  failure=quiesce_pause(&pump.deadline);if(failure)break;
 }
 if(!failure&&(!atomic_load(&test.parked)||test.reentry_result||
    test.reentry_error!=EDEADLK||test.reentry_stopping||!test.reentry_pending||
    test.reentry_status||
    ssx3_native_execution_manager_stopping(manager)))failure=EIO;
 /* Even on a failed assertion, join before releasing the borrowed task. */
 int join_error=quiesce_deadline(&pump.deadline);
 if(join_error){fprintf(stderr,"execution quiesce clock: %d\n",join_error);_Exit(1);}
 if(!ssx3_native_execution_manager_quiesce(manager,quiesce_file_pump,&pump,&join_error)){
  *error=join_error?join_error:EIO;
  /* A failed join leaves the worker borrowing this stack. */
  fprintf(stderr,"execution quiesce retained task: %d\n",*error);_Exit(1);
 }
 if(!failure&&join_error)failure=join_error;
 if(!failure&&(!atomic_load(&test.stop_seen)||test.task.native_error||
    ssx3_native_execution_manager_pending(manager)))failure=EIO;
 struct quiesce_task rejected={.task={.run=quiesce_worker},.manager=manager};int rejected_error=0;
 atomic_init(&rejected.parked,0);atomic_init(&rejected.stop_seen,0);
 if(!failure&&(ssx3_native_execution_manager_submit(manager,&rejected.task,&rejected_error)||
    rejected_error!=ECANCELED)){
  /* An erroneously accepted task retains this stack in a dead worker. */
  fprintf(stderr,"execution quiesce admission: %d\n",rejected_error);_Exit(1);
 }
 *error=failure;return !failure;
}
static int join_resources(struct ssx3_native_execution_manager *execution,
 struct resource_task *task,int *error)
{
 if(!ssx3_native_execution_manager_submit(execution,&task->task,error))return 0;
 while(ssx3_native_execution_manager_pending(execution)){
  if(!ssx3_native_execution_manager_service_callback(execution,error))return 0;
  if(ssx3_native_execution_manager_pending(execution)&&
     !ssx3_native_execution_manager_wait(execution,error))return 0;
 }
 *error=ssx3_native_execution_manager_status(execution);
 return !*error&&task->completed;
}
/* Real FE assets, profile/character dispatch, model drawing and retirement.
 * This composes components without entering the title startup/game loop. */
int ssx3_test_fe_bonus(struct ssx3_native_first_state *,struct ssx3_command_banks *);
int ssx3_test_fe_profile(struct ssx3_native_first_state *,struct ssx3_command_banks *,uint8_t);
int ssx3_test_loading_frontend(struct ssx3_native_first_state *);
int ssx3_test_alt_frontend(struct ssx3_native_first_state *,struct ssx3_renderer_process *);
int ssx3_test_fe_save_load(struct ssx3_native_first_state *,struct ssx3_command_banks *,struct ssx3_renderer_process *);
int ssx3_test_character_actor(struct ssx3_native_first_state *,struct ssx3_command_banks *,
 int (*)(struct ssx3_native_first_state *,struct ssx3_renderer_process *,struct ssx3_native_file_provider *,void *),void *,int score_scope);
int ssx3_test_exact_menu_influences(struct ssx3_renderer *);
int ssx3_test_fe_controller_options_session(struct ssx3_native_first_state *,struct ssx3_command_banks *,struct ssx3_renderer_process *,struct ssx3_game_services_data *,ssx3_startup_native_graphics *,struct ssx3_native_timer_service *,uint32_t,int (*)(struct ssx3_native_first_state *,struct ssx3_renderer_process *,void *),void *,struct ssx3_native_process_services *,int,const void *,size_t);
int ssx3_test_fe_sound_options(struct ssx3_native_first_state *,struct ssx3_command_banks *,struct ssx3_renderer_process *);
int ssx3_test_fe_hud_options(struct ssx3_native_first_state *,struct ssx3_command_banks *,struct ssx3_renderer_process *);
int ssx3_test_hud47_options_producer(struct ssx3_native_first_state *);
int ssx3_test_fe_audio_purchase(struct ssx3_native_first_state *);
int ssx3_test_fe_credits(struct ssx3_native_first_state *,struct ssx3_command_banks *,struct ssx3_renderer_process *);
int ssx3_test_fe_game_options(struct ssx3_native_first_state *,struct ssx3_command_banks *);
int ssx3_test_fe_character_setup(struct ssx3_native_first_state *,struct ssx3_command_banks *,struct ssx3_renderer_process *,const struct ssx3_map_texture_catalog *,struct ssx3_native_file_provider *);
static int check_character_composite(struct ssx3_native_first_state *s,
 struct ssx3_renderer_process *render,struct ssx3_native_file_provider *rewards,void *context)
{
 struct fixture *f=context;int error=0;
 if(f->player_score_scope==2)return 0;
 if(f->player_score_scope||ssx3_native_fixture_case()||getenv("SSX3_NATIVE_TEST_AUDIO46")||(getenv("SSX3_NATIVE_TEST_AUDIO46_PULSE23")||getenv("SSX3_NATIVE_TEST_HUD47_INPUT")||getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME"))){
  fixture_phase(getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME")?"audio46_first_Player_callbacks":"scoring_Player_callbacks");
  error=ssx3_test_player_speech_loan(s->process->audio->owner,&s->process->renderer_owner->commands,
   &s->process->process_context->game_mode.selection,s->process->file_priority,f->service_data,s->process->actions,f->player_score_scope);
  fixture_phase(getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME")?"audio46_first_Player_callbacks_done":"scoring_Player_callbacks_done");return error;
 }
 for(int mode=1;mode<=2;mode++){
  /* These are the production visibility operations, not injected draw flags.
   * Leave the two real frame banks time to retire before capturing each state. */
  ssx3_menu_actor_request_active(&s->actors[0],mode==2);
  struct timespec wall_before,cpu_before,wall_after,cpu_after;
  if(clock_gettime(CLOCK_MONOTONIC,&wall_before))return errno;
  if((error=ssx3_test_cpu_time(&cpu_before)))return error;
  for(unsigned i=0;i<3;i++)if((error=ssx3_native_first_state_draw_frontend(s,render)))return error;
  if((error=ssx3_test_cpu_time(&cpu_after)))return error;
  if(clock_gettime(CLOCK_MONOTONIC,&wall_after))return errno;
  f->model_cpu_ms[mode-1]=((cpu_after.tv_sec-cpu_before.tv_sec)*1000.0+(cpu_after.tv_nsec-cpu_before.tv_nsec)/1000000.0)/3.0;
  f->model_wall_ms[mode-1]=((wall_after.tv_sec-wall_before.tv_sec)*1000.0+(wall_after.tv_nsec-wall_before.tv_nsec)/1000000.0)/3.0;
  atomic_store(&f->model_capture_request,mode);
  if((error=ssx3_native_first_state_draw_frontend(s,render)))return error;
  for(unsigned i=0;i<1000&&!atomic_load(&f->failed)&&atomic_load(&f->model_capture_seen)<mode;i++){
   if(!ssx3_native_file_pump_actor(s->process->files,&error))return error?error:EIO;
   struct timespec wait={0,1000000};if(nanosleep(&wait,NULL))return errno;
  }
  if(atomic_load(&f->failed))return EIO;
  if(atomic_load(&f->model_capture_seen)<mode)return ETIMEDOUT;
 }
 if(f->model_changed_pixels<100){fprintf(stderr,"frontend model invisible in composed GPU frame: changed_pixels=%zu\n",f->model_changed_pixels);return EIO;}
 fprintf(stderr,"FRONTEND_COMPOSITE_PASS model_changed_pixels=%zu UI_cpu_ms=%.3f UI_wall_ms=%.3f model_UI_cpu_ms=%.3f model_UI_wall_ms=%.3f timing_frames=3_each\n",
  f->model_changed_pixels,f->model_cpu_ms[0],f->model_wall_ms[0],f->model_cpu_ms[1],f->model_wall_ms[1]);
 struct ssx3_map_texture_catalog maps;
 error=ssx3_map_texture_catalog_decode(&maps,f->xbe,f->xbe_bytes);if(error)return error;
 error=ssx3_test_fe_character_setup(s,&s->process->renderer_owner->commands,render,&maps,rewards);
 if(error)return error;
 /* New Game reuses both real actors: retain this callback's animation,
  * scene, effect and file owners until the whole save-menu cycle retires. */
 error=ssx3_test_fe_save_load(s,&s->process->renderer_owner->commands,render);
 if(error)return error;
 /* The component input session owns the production input execution
  * manager. Bind these idle fixture-owned slots to that same real manager
  * for the state tasks, then restore before either manager retires. */
 struct ssx3_native_game_process_input *engine=s->process->process_context->engine;
 struct ssx3_native_process_startup *startup=s->process->process_context->startup;
 struct ssx3_native_execution_manager *active=ssx3_native_process_input_execution(engine->input);
 if(!active||!f->execution_slot||!(*f->execution_slot)||
    ssx3_native_execution_manager_pending(active)||ssx3_native_execution_manager_pending(*f->execution_slot))return EBUSY;
 struct ssx3_native_execution_manager *previous=*f->execution_slot,*previous_loop=engine->loop.execution;
 struct ssx3_native_game_process_input *previous_input=startup->input;
 *f->execution_slot=active;engine->loop.execution=active;startup->input=engine;
  error=ssx3_test_alt_frontend(s,render);
 if(!error)error=ssx3_test_loading_frontend(s);
  startup->input=previous_input;engine->loop.execution=previous_loop;*f->execution_slot=previous;
  /* This separate component publishes a real GameModule until Sound retires.
   * Run after frontend actions, which correctly choose different game branches
   * when GameModule exists; retain the actual model archives through this call. */
  if(!error){
   fixture_phase("baseline_Player_callbacks");
   error=ssx3_test_player_speech_loan(s->process->audio->owner,&s->process->renderer_owner->commands,
    &s->process->process_context->game_mode.selection,s->process->file_priority,f->service_data,s->process->actions,0);
   fixture_phase("baseline_Player_callbacks_done");
  }
  return error;
}
static int check_character_with_input(struct ssx3_native_first_state *state,struct ssx3_renderer_process *render,void *opaque)
{
 struct fixture *f=opaque;struct ssx3_native_first_state_process *process=state->process;
 int error=0;const char *phase="construct";
 phase="construct";if(!ssx3_fe_character_select_construct(&state->character_select,state,0,&error))goto done;
 struct ssx3_ui_context *context=ssx3_fe_character_select_context(state->character_select);
 /* The actual constructor must publish its concrete native operations. */
 if(context->ops!=ssx3_fe_character_select_operations()){error=EINVAL;goto done;}
 /* The actual particle continuation consumes the active primary owner. */
 phase="character primary owner";if(ssx3_ui_engine_register_primary(state->ui_engine,context)!=SSX3_UI_ENGINE_OK){error=EINVAL;goto done;}
 phase="activate";if(!context->ops->activate(context,&error))goto done;
 phase="screen_event";if(!ssx3_ui_context_tick_screens(context)){error=state->ui_engine->native_error?state->ui_engine->native_error:EIO;goto done;}
 int complete=1;
 phase="transition";
 if(!context->ops->transition(context,1,&complete,&error)||complete){if(!error)error=EINVAL;goto done;}
 phase="apply";if(!context->ops->apply_activation(context,0,&error))goto done;
 phase="owner_contracts";
 int32_t requested_group=state->actors[0].requested_asset_group,actual_character=-1;
 if(f->player_score_scope&&!ssx3_game_services_current_character(process->services,0,&actual_character,&error))goto done;
 if(context->identity!=9||!context->first_screen||context->controller_mask!=0xff||
    requested_group!=4||state->actors[0].requested_mode){
  fprintf(stderr,"character owner identity=%d screen=%d mask=%u requested_group=%d actual_character=%d mode=%u score_scope=%d\n",
   context->identity,context->first_screen!=NULL,context->controller_mask,requested_group,actual_character,state->actors[0].requested_mode,f->player_score_scope);
  error=EINVAL;goto done;
 }
 unsigned bars=0;
 for(size_t i=0;i<context->first_screen->graph.count;i++){
  struct ssx3_ui_object *object=context->first_screen->graph.objects[i];
  if(object&&object->definition&&object->definition->node_kind==9){
   struct ssx3_ui_progress *progress=(struct ssx3_ui_progress *)object;
   if(!progress->background||!progress->fill||progress->background->parent!=object||progress->fill->parent!=object){error=EINVAL;goto done;}
   ++bars;
  }
 }
 if(bars!=8){error=EINVAL;goto done;}
 if(f->player_score_scope)fprintf(stderr,"PLAYER_SCORE_FRONTEND actual_character=%d requested_group=%d\n",actual_character,requested_group);
 phase="native influence/palette backing";if(!ssx3_test_exact_menu_influences(process->renderer)){error=EIO;goto done;}
 phase="real character load/pose/draw";error=ssx3_test_character_actor(state,&process->renderer_owner->commands,check_character_composite,f,f->player_score_scope?f->player_score_scope:(ssx3_native_fixture_case()||getenv("SSX3_NATIVE_TEST_AUDIO46")||(getenv("SSX3_NATIVE_TEST_AUDIO46_PULSE23")||getenv("SSX3_NATIVE_TEST_HUD47_INPUT")||getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME")))?1:0);
done:
 if(error)fprintf(stderr,"character input fixture phase=%s error=%d engine=%d\n",phase,error,state->ui_engine->native_error);
 return error;
}
static int check_character_ui(struct ssx3_native_execution_manager *execution,
 struct ssx3_game_services_owner *services,struct ssx3_native_first_state_process *process,
 struct ssx3_render_world *world,struct fixture *f,struct ssx3_game_services_data *data,
 struct ssx3_native_timer_service *timers,ssx3_startup_native_graphics_producer *producer)
{
 int error=0,actors=0,ui_attempted=0,preferences_open=0,locale_attempted=0;const char *phase="initialize";struct ssx3_ui_engine engine;
 if(process->locale)return EBUSY;
 ssx3_ui_engine_construct(&engine);
 struct ssx3_native_first_state *state=NULL;
 error=ssx3_native_first_state_process_shared_construct(process,world);if(error)return error;
 if(!ssx3_native_first_state_storage_open(&state,process,&error))return error?error:EIO;
 state->ui_engine=&engine;
 struct ssx3_fe_ui_delegate delegate;
 int32_t *previous_cursor=process->selected_cursor;
 float *previous_initial=process->ui_object_initial;
 struct ssx3_ui_text_globals *previous_text=process->text_globals;
 struct ssx3_game_services_owner *previous_services=process->services;
 process->selected_cursor=&process->selected_cursor_storage;
 process->ui_object_initial=world->zero_vector;process->text_globals=&ssx3_native_process_ui_text;process->services=services;
 ssx3_fe_ui_delegate_construct(&delegate,NULL);state->fe_delegate=&delegate;
 ssx3_fe_ui_delegate_publish(&delegate,&engine);
 ssx3_native_game_camera_construct(&state->camera,world->unit_axes[0]);
 ssx3_native_game_camera_configure(&state->camera,0x1.921fb6p-1f,5.0f,5000.0f,world->unit_axes[0],world->game_camera_basis);
 if(!ssx3_menu_actor_pair_construct(state->actors,world->initial_actor_transform)){error=EINVAL;goto cleanup;}
 actors=1;
 /* Actual82C20 data admitted at worker phase4, before this UI component. */
 state->actors[0].asset_category=0;state->actors[1].asset_category=1;
 struct resource_task task={.task={.run=load_resources},.services=services,.frontend=process,.ui=state};
 phase="process locale";locale_attempted=1;
 if(!ssx3_native_process_locale_settings(process,&error))goto cleanup;
 phase="preferences";if(!ssx3_native_first_state_preferences_open(state,&error))goto cleanup;preferences_open=1;
 phase="sound owner";if(!ssx3_native_first_state_ui_sound_install(state,&error))goto cleanup;
 phase="asset_load";ui_attempted=1;if(!join_resources(execution,&task,&error)){if(!error)error=EIO;goto cleanup;}
 if(!ssx3_native_first_state_bind_fonts(state)||!ssx3_native_first_state_bind_locale(state)||engine.textures!=&state->ui_textures){error=EINVAL;goto cleanup;}
 if(!f->player_score_scope&&getenv("SSX3_NATIVE_TEST_HUD47_UNRESTRICTED")&&getenv("SSX3_NATIVE_TEST_HUD47_INPUT")){
  phase="actual HUD options before unrestricted split input";
  error=ssx3_test_fe_hud_options(state,&process->renderer_owner->commands,process->process_context->startup->renderer_process);if(error)goto cleanup;
 }
 if(!f->player_score_scope&&!ssx3_native_fixture_case()&&!getenv("SSX3_NATIVE_TEST_AUDIO46")&&!(getenv("SSX3_NATIVE_TEST_AUDIO46_PULSE23")||getenv("SSX3_NATIVE_TEST_HUD47_INPUT")||getenv("SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME"))){
 phase="bonus/movie caller owners";error=ssx3_test_fe_bonus(state,&process->renderer_owner->commands);if(error)goto cleanup;
 phase="profile load/screen/overlay owners";error=ssx3_test_fe_profile(state,&process->renderer_owner->commands,1);if(error)goto cleanup;
 phase="game options/reset/audio reload owners";error=ssx3_test_fe_game_options(state,&process->renderer_owner->commands);if(error)goto cleanup;
 phase="HUD options/reset/return owners";error=ssx3_test_fe_hud_options(state,&process->renderer_owner->commands,process->process_context->startup->renderer_process);if(error)goto cleanup;
 phase="Sound options/sliders/audio/reset/return owners";error=ssx3_test_fe_sound_options(state,&process->renderer_owner->commands,process->process_context->startup->renderer_process);if(error)goto cleanup;
 }
 phase="actual input focus query";
 struct ssx3_native_gpu_window_state display={0};
 ssx3_native_graphics_outcome query=ssx3_startup_native_graphics_producer_display_state(producer,&display);
 if(query.code){error=query.native_error?query.native_error:EIO;goto cleanup;}
 uint32_t flags=display.window.frame.observed_window_flags;
 uint32_t focused=!!(flags&SDL_WINDOW_INPUT_FOCUS)&&!!(flags&SDL_WINDOW_SHOWN)&&!(flags&(SDL_WINDOW_HIDDEN|SDL_WINDOW_MINIMIZED));
 phase="Credits Audio purchase Controller/real Source MAIN input session";
 error=ssx3_test_fe_controller_options_session(state,&process->renderer_owner->commands,process->process_context->startup->renderer_process,data,f->core,timers,focused,check_character_with_input,f,f->process_services,f->player_score_scope==2?2:0,f->xbe,f->xbe_bytes);if(error)goto cleanup;
 if(f->player_score_scope==2&&(getenv("SSX3_NATIVE_TEST_HUD47")||getenv("SSX3_NATIVE_TEST_HUD47_GO")||getenv("SSX3_NATIVE_TEST_HUD47_MISSION")||getenv("SSX3_NATIVE_TEST_HUD47_EFFECT_OBSERVE")||getenv("SSX3_NATIVE_TEST_HUD47_SCORE_OBSERVE")||getenv("SSX3_NATIVE_TEST_HUD47_TRICK_OBSERVE"))){
  phase="HUD47 actual settings producer before frontend owner retirement";
  if(getenv("SSX3_NATIVE_TEST_HUD47_GO")){
   const char *input=getenv("SSX3_NATIVE_TEST_HUD47_INPUT"),*hud=getenv("SSX3_NATIVE_TEST_STATE3_HUD_FRAME");
   const char *startup=getenv("SSX3_NATIVE_TEST_STATE3_SOUND_STARTUP");
   if(!input||strcmp(input,"1")||!hud||strcmp(hud,"1")||!startup||strcmp(startup,"1")||
      getenv("SSX3_NATIVE_TEST_HUD47_MULTI")||getenv("SSX3_NATIVE_TEST_HUD47_RIVAL")||
      getenv("SSX3_NATIVE_TEST_STATE3_TO4")||getenv("SSX3_NATIVE_TEST_SCRIPT_SOUND_FRAME")){error=EINVAL;goto cleanup;}
  }
  if(getenv("SSX3_NATIVE_TEST_HUD47_MISSION")&&
     (!getenv("SSX3_NATIVE_TEST_MANAGER28")||!getenv("SSX3_NATIVE_TEST_CHALLENGE28")||
      getenv("SSX3_NATIVE_TEST_CHALLENGE28_ROUTE12")||getenv("SSX3_NATIVE_TEST_HUD47_GO"))){error=EINVAL;goto cleanup;}
  error=ssx3_test_hud47_options_producer(state);if(error)goto cleanup;
 }

cleanup:
 if(error)fprintf(stderr,"character UI phase=%s error=%d engine=%d\n",phase,error,engine.native_error);
 /* Match1A78A0: assets before context destruction, then definitions. */
 if(ui_attempted&&!ssx3_native_first_state_ui_release_lui(state)){fprintf(stderr,"character fixture retained UI input\n");_Exit(1);}
 if(state->ui_sound){int native=0;
  if(!ssx3_native_first_state_sound_close(&engine,&state->ui_sound,&native)){fprintf(stderr,"character fixture retained sound owner\n");_Exit(1);}
  if(!error)error=native;
 }
 if(ui_attempted&&!ssx3_native_first_state_ui_release_textures(state)){fprintf(stderr,"character fixture retained UI textures\n");_Exit(1);}
 if(state->character_select&&!ssx3_native_first_state_destroy_context(state,ssx3_fe_character_select_context(state->character_select))){fprintf(stderr,"character fixture retained context\n");_Exit(1);}
 if(!ssx3_ui_engine_close_animations(&engine)){fprintf(stderr,"character fixture retained animations\n");_Exit(1);}
 if(actors&&!ssx3_menu_actor_pair_destroy_fields(state->actors,process->renderer)){fprintf(stderr,"character fixture retained actors\n");_Exit(1);}
 if(preferences_open&&!ssx3_native_first_state_preferences_close(state)){fprintf(stderr,"character fixture retained preferences\n");_Exit(1);}
 if(locale_attempted){int native=0;
  if(!ssx3_native_process_locale_close(process,&native)){fprintf(stderr,"character fixture retained locale: %d\n",native);_Exit(1);}
  engine.locale=NULL;
 }
 process->selected_cursor=previous_cursor;process->ui_object_initial=previous_initial;process->text_globals=previous_text;process->services=previous_services;
 free(state);return error;
}
struct ui_audio_scope {
 struct ssx3_native_execution_manager *execution;
 struct ssx3_game_services_owner *services;
 struct ssx3_native_first_state_process *frontend;
 struct ssx3_renderer_process *renderer;
 struct ssx3_native_game_scheduler *scheduler;
 struct fixture *fixture;
 struct ssx3_game_services_data *data;
 struct ssx3_native_timer_service *timers;
 ssx3_startup_native_graphics_producer *producer;
};
static int file_job_join(struct ssx3_native_file_channel *,struct ssx3_native_file_request *,int *);
/* The character component has actually retired its FE actors, animation,
 * scene and FX owner before this distinct gameplay lifetime begins. Remount
 * the real title archives and palette as parents of that lifetime. This does
 * not claim the intervening D7D40 or Source worker dispatch. */
static int check_gameplay_after_frontend(struct ui_audio_scope *scope,struct ssx3_native_sound_context *sound)
{
 struct ssx3_native_first_state_process *p=scope->frontend;
 static const char *const paths[]={"data/char/mdlxbx.big","data/char/mobytxx.big","data/char/kaoritxx.big",
  "data/char/allegtxx.big","data/char/mactxx.big","data/char/zoetxx.big","data/char/grifftxx.big",
  "data/char/elisetxx.big","data/char/natetxx.big","data/char/psymotxx.big","data/char/viggotxx.big",
  "data/char/othertxx.big","data/char/rwrdxbx.big"};
 struct ssx3_native_file_provider *providers[sizeof paths/sizeof paths[0]]={0};
 struct ssx3_scene_light_palette_file palette={0};struct ssx3_scene_light_palette_file *old=p->light_palette;
 struct ssx3_map_texture_catalog map_catalog;
 unsigned map_parent_owned=0;
 int error=0,native=0,palette_open=0,locale_open=0;const char *phase="process locale";
 struct ssx3_native_execution_manager *borrowed_execution=NULL,*previous_execution=NULL;
 struct ssx3_game_services_owner *old_services=p->services;
 struct ssx3_ui_text_globals *old_text=p->text_globals;
 if(p->locale)return EBUSY;
 p->text_globals=&ssx3_native_process_ui_text;p->services=scope->services;
 if(!ssx3_native_process_locale_settings(p,&native)){error=native?native:EIO;goto done;}locale_open=1;
 for(unsigned i=0;i<sizeof paths/sizeof paths[0];i++){
  phase=paths[i];
  struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
   .input.mount={paths[i],paths[i]}};
  int joined=file_job_join(p->files,&q,&native);providers[i]=q.result.provider;
  if(!joined||q.result.status!=SSX3_NATIVE_FILE_OK||!providers[i]){error=native?native:q.result.native_error?q.result.native_error:EIO;goto done;}
 }
 phase="gameplay palette";
 if(!old)p->light_palette=&palette;
 if(!p->light_palette->asset.opened){palette_open=1;
  if(!ssx3_scene_light_palette_file_open(p->light_palette,p->files,*p->file_priority)){error=EIO;goto done;}}
 phase="gameplay MapTextures parent";
 if(!p->process_context->map_textures){
  if(p->process_context->constructing_map_textures){error=EBUSY;goto done;}
  error=ssx3_map_texture_catalog_decode(&map_catalog,scope->fixture->xbe,scope->fixture->xbe_bytes);
  if(error)goto done;
  /* This component has not run complete process startup. Construct the real
   * 71310/71370 file/renderer parent and bind its genuine native identity;
   * do not set startup.complete or bypass CC650's actual 71410 operation.
   * The decoded catalog and this scope outlive every module and its loans. */
  map_parent_owned=1;
  error=ssx3_map_textures_open(&p->process_context->constructing_map_textures,
    p->files,p->renderer,&map_catalog,p->file_priority);
  if(error)goto done;
  p->process_context->map_textures=p->process_context->constructing_map_textures;
  p->process_context->constructing_map_textures=NULL;
 }
 phase="gameplay World and roster";
 /* The retained production input session owns the execution worker. Renderer
  * and service rendezvous borrow the same slot; never send its task's calls
  * to the older idle fixture manager. */
 struct ssx3_native_game_process_input *engine=p->process_context->engine;
 struct ssx3_native_execution_manager *active=engine&&engine->input?
  ssx3_native_process_input_execution(engine->input):NULL;
 if(!active||engine->loop.execution!=active||!scope->fixture->execution_slot||
    !*scope->fixture->execution_slot||ssx3_native_execution_manager_pending(active)||
    ssx3_native_execution_manager_pending(*scope->fixture->execution_slot)){error=EBUSY;goto done;}
 previous_execution=*scope->fixture->execution_slot;
 *scope->fixture->execution_slot=active;borrowed_execution=active;
 fixture_phase("dynamic_Player_callbacks");
 error=ssx3_test_player_speech_loan(sound,&p->renderer_owner->commands,
  &p->process_context->game_mode.selection,p->file_priority,scope->data,p->actions,2);
 fixture_phase("dynamic_Player_callbacks_done");
 done:
 {
  int retired=0,cleanup=retire_lifecycle_states(scope->fixture,p,1,&retired);
  if(!retired){fprintf(stderr,"gameplay retained native state: error=%d first=%d\n",cleanup,scope->fixture->state_retirement_error);_Exit(1);}
  if(!error)error=cleanup;
 }
 if(error)fprintf(stderr,"gameplay parent fixture phase=%s error=%d\n",phase,error);
 if(map_parent_owned){
  int close=ssx3_native_game_process_close_map_textures(p->process_context);
  if(p->process_context->map_textures||p->process_context->constructing_map_textures){
   fprintf(stderr,"gameplay retained MapTextures parent: %d module=%d gameplay=%d\n",
    close,p->process_context->module_owner!=NULL,p->process_context->gameplay!=NULL);_Exit(1);
  }
  if(close&&!error)error=close;
 }
 if(locale_open&&!ssx3_native_process_locale_close(p,&native)){fprintf(stderr,"gameplay retained locale: %d\n",native);_Exit(1);}
 p->text_globals=old_text;
 if(palette_open&&!ssx3_scene_light_palette_file_close(p->light_palette,p->files)){fprintf(stderr,"gameplay retained palette parent\n");_Exit(1);}
 p->light_palette=old;
 for(unsigned i=sizeof paths/sizeof paths[0];i-->0;)if(providers[i]){
  struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={providers[i]}};
  int e=0;if(!file_job_join(p->files,&q,&e)||q.input.unmount.provider){fprintf(stderr,"gameplay retained character archive: %d\n",e);_Exit(1);}
  if(!error)error=e;
 }
 if(borrowed_execution){
  if(ssx3_native_execution_manager_pending(borrowed_execution)){
   fprintf(stderr,"gameplay retained execution task during parent release\n");_Exit(1);
  }
  *scope->fixture->execution_slot=previous_execution;
 }
 p->services=old_services;return error;
}
int ssx3_test_loader30_backend_verified(void);
static int retire_gameplay_input(struct fixture *f,struct ssx3_native_first_state_process *p)
{
 struct ssx3_native_game_process_input *engine=p->process_context->engine;
 if(!engine||!engine->input||(p->actions&&p->actions!=&engine->actions))return EINVAL;
 struct ssx3_native_game_process_input_result result={0};
 if(!ssx3_native_game_process_actions_close(engine,&result))return result.native_error?result.native_error:EIO;
 p->actions=NULL;
 if(!ssx3_native_game_process_input_release(engine,&result))return result.native_error?result.native_error:
  result.input.native_error?result.input.native_error:result.lifecycle.native_error?result.lifecycle.native_error:EIO;
 int first=0,expected_fatal=0,expected_cancel=0;
 unsigned had_manager=ssx3_native_process_input_execution(engine->input)!=NULL;
 if(!ssx3_native_game_process_engine_close(engine,&result)){
  first=result.native_error?result.native_error:result.input.native_error?result.input.native_error:
   result.lifecycle.native_error?result.lifecycle.native_error:EIO;
  if(engine->input&&(ssx3_native_process_input_execution(engine->input)||engine->loop.execution))return first;
  expected_cancel=had_manager&&result.native_error==ECANCELED&&(engine->loop.host_cancelled||f->input_worker_cancelled);
  expected_fatal=had_manager&&result.native_error==ERANGE&&getenv("SSX3_NATIVE_TEST_LOADER30_FATAL")&&ssx3_test_loader30_fatal_verified();
  if(engine->input&&!ssx3_native_game_process_engine_close(engine,&result)){
   int next=result.native_error?result.native_error:result.input.native_error?result.input.native_error:
    result.lifecycle.native_error?result.lifecycle.native_error:EIO;
   if(!engine->input)f->input_worker_cancelled=0;
   return expected_cancel||expected_fatal?next:first;
  }
 }
 if(engine->input||engine->loop.input||engine->loop.execution)return first?first:EBUSY;
 f->input_worker_cancelled=0;
 if(expected_cancel)return 0;
 if(expected_fatal){
  fprintf(stderr,"LOADER30_FATAL_INPUT_PASS expected_ERANGE_manager_consumed actual_input_owner_closed\n");
  return 0;
 }
 return first;
}
int ssx3_test_audio46_first_state_stop(struct ssx3_native_sound_context *);
static int check_ui_with_sound(struct ssx3_native_sound_context *sound,void *context)
{
 struct ui_audio_scope *scope=context;struct ssx3_native_first_state_process *p=scope->frontend;
 struct ssx3_native_game_audio *previous_audio=p->audio;
 struct ssx3_renderer_owner *previous_renderer=p->renderer_owner;
 struct ssx3_renderer_process *previous_process=p->process_context->startup->renderer_process;
 struct ssx3_native_game_scheduler *previous_scheduler=scope->renderer->world->scheduler;
 p->audio=&sound->game_audio;p->renderer_owner=scope->renderer->renderer;
 p->process_context->startup->renderer_process=scope->renderer;
 /* This component scope borrows the real process timer owner, just as the
  * title's render world does. Do not infer an elapsed clock from an empty slot. */
 scope->renderer->world->scheduler=scope->scheduler;
 sound->process->scheduler=scope->scheduler;sound->process->world=scope->renderer->world;
 sound->game_audio.source_renderer=p->renderer;
 /* Production startup owns this real archive before the frontend sound load. */
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
  .input.mount={.path="data/audio/music2.big",.prefix="data/audio/music2.big"}};
 struct ssx3_native_file_provider *music=NULL;int error=0,loaded=0;
 if(!file_job_join(p->files,&q,&error)||q.result.status!=SSX3_NATIVE_FILE_OK||!q.result.provider){if(!error)error=q.result.native_error?q.result.native_error:EIO;}
 else {music=q.result.provider;error=ssx3_native_sound_context_first_state_load(sound);loaded=!error;}
 if(!error)error=check_character_ui(scope->execution,scope->services,p,scope->renderer->world,scope->fixture,scope->data,scope->timers,scope->producer);
 if(loaded){int stop;
  if(!error&&getenv("SSX3_NATIVE_TEST_AUDIO46_LIFETIME")&&scope->fixture->player_score_scope==0)stop=ssx3_test_audio46_first_state_stop(sound);
  else stop=ssx3_native_sound_context_first_state_stop(sound);
  if(!error)error=stop;}
 if(!error&&scope->fixture->player_score_scope==2)error=check_gameplay_after_frontend(scope,sound);
 if(scope->fixture->player_score_scope==2||scope->fixture->state_retirement.engine||
    p->process_context->engine->loop.current||p->process_context->engine->loop.next||
    p->published_frontend||p->published_next_frontend||p->constructing_frontend||p->process_context->module_owner){
  int retired=0,cleanup=retire_lifecycle_states(scope->fixture,p,scope->fixture->player_score_scope==2,&retired);
  if(!retired){fprintf(stderr,"frontend retained native state: error=%d first=%d\n",cleanup,scope->fixture->state_retirement_error);_Exit(1);}
  if(!error)error=cleanup;
 }
 if(scope->fixture->player_score_scope==2&&p->process_context->engine->input){
  int retired=retire_gameplay_input(scope->fixture,p);
  if(p->process_context->engine->input){fprintf(stderr,"frontend retained native input: %d\n",retired);_Exit(1);}
  if(!error)error=retired;
 }
 /* The outer process stops the actual music owner before the sound context. */
 if(sound->music.current_sequence){int stop=0,stopped=0;
  for(unsigned i=0;i<5000;i++){
   stopped=ssx3_native_game_audio_stop_music(&sound->game_audio,&stop);if(stopped)break;
   if(stop!=EAGAIN&&stop!=EBUSY)break;
   int native=0;if(!ssx3_native_file_pump_actor(p->files,&native)){stop=native?native:EIO;break;}
   struct timespec delay={0,1000000};if(nanosleep(&delay,NULL)){stop=errno;break;}
  }
  if(!stopped){fprintf(stderr,"frontend fixture retained music sequence: %d\n",stop);_Exit(1);}
  if(!error)error=stop;
 }
 if(music){q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={music}};
  int native=0;int joined=file_job_join(p->files,&q,&native);
  if(!joined||q.input.unmount.provider){fprintf(stderr,"frontend fixture retained music archive: %d\n",native);_Exit(1);}
  if(!error)error=native;
 }
 p->audio=previous_audio;p->renderer_owner=previous_renderer;
 scope->renderer->world->scheduler=previous_scheduler;
 p->process_context->startup->renderer_process=previous_process;return error;
}
static int file_job_join(struct ssx3_native_file_channel *files,
 struct ssx3_native_file_request *q,int *error)
{
 if(!ssx3_native_file_submit(files,q))return 0;
 if(!ssx3_native_file_wait(files,q,error)||!ssx3_native_file_retire(files,q))_Exit(1);
 return 1;
}
/* Exercise the real archive provider and the lifetime of an open member. */
static int check_mapgfx_provider(struct ssx3_native_file_channel *files)
{
 struct ssx3_native_file_provider *provider=NULL;
 struct ssx3_native_file *file=NULL;
 struct ssx3_native_file_request q={0};
 unsigned char signature[4];int error=0,failed=0;
#define FILE_JOB() file_job_join(files,&q,&error)
 q.job=SSX3_NATIVE_FILE_MOUNT_BIGF;q.priority=100;
 q.input.mount.path="data\\ui\\mapgfx.big";q.input.mount.prefix="";
 if(!FILE_JOB())return error?error:EIO;
 if(q.result.status!=SSX3_NATIVE_FILE_OK||!q.result.provider)return EIO;
 provider=q.result.provider;
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_OPEN,.priority=100,
  .input.open={"|map_mtn.xsh"}};
 if(!FILE_JOB()){failed=1;goto cleanup;}
 if(q.result.status!=SSX3_NATIVE_FILE_OK||!q.result.file){failed=1;goto cleanup;}
 file=q.result.file;
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_READ,.priority=100,
  .input.read={file,0,signature,sizeof signature}};
 if(!FILE_JOB()||q.result.status!=SSX3_NATIVE_FILE_OK||
    q.result.transferred!=sizeof signature||memcmp(signature,"SHPX",4))failed=1;
 if(!failed){
  q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,
   .input.unmount={provider}};
  if(!FILE_JOB()||q.result.status!=SSX3_NATIVE_FILE_UNSUPPORTED)failed=1;
 }
cleanup:
 if(file){
  q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_CLOSE,.priority=100,
   .input.close={file}};
  if(!FILE_JOB()||q.result.status!=SSX3_NATIVE_FILE_OK)_Exit(1);
 }
 if(provider){
  q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,
   .input.unmount={provider}};
  if(!FILE_JOB()||q.result.status!=SSX3_NATIVE_FILE_OK)_Exit(1);
 }
#undef FILE_JOB
 return failed?(error?error:EIO):0;
}
/* Check actual pathname capture, allocation/read/close and cancellation
 * ownership with the existing real channel; no injected completion results. */
static int check_async_files(struct ssx3_native_file_channel *files)
{
 struct ssx3_native_async_file_load *load=NULL;
 struct ssx3_native_file_result result={0};unsigned char *bytes=NULL;
 size_t count=0,taken=0;int error=0;int32_t stopped=0;uint32_t info_size=0;
 if(!ssx3_native_file_path_info(files,NULL,"data\\config\\music.inf",&info_size,&result)||!info_size)return EIO;
 char path[]="data\\config\\music.inf";
 if(!ssx3_native_async_file_start_allocated(&load,files,path,&result))goto failed;
 memset(path,'x',sizeof path-1); /* The queued OPEN must own its original name. */
 if(!ssx3_native_async_file_join(load,&count,&result)||!count||
    !ssx3_native_async_file_can_publish(load)||
    !ssx3_native_async_file_take_buffer(load,&bytes,&taken)||taken!=count)goto failed;
 free(bytes);bytes=NULL;
 if(!ssx3_native_async_file_close(&load,&result))goto failed;
 /* Mode-zero sound loading performs a real zero-byte READ and CLOSE. */
 if(!ssx3_native_async_file_start(&load,files,"data/config/music.inf",NULL,0,&result)||
    !ssx3_native_async_file_join(load,&count,&result)||count||
    !ssx3_native_async_file_close(&load,&result))goto failed;
 /* An ordinary absent-file result retires its child without readable data. */
 if(!ssx3_native_async_file_start_allocated(&load,files,"data/config/native-fixture-absent.inf",&result)||
    !ssx3_native_async_file_join_attempt(load,&count,&result)||
    result.status!=SSX3_NATIVE_FILE_NOT_FOUND||result.native_error||
    ssx3_native_async_file_can_publish(load))goto failed;
 (void)ssx3_native_async_file_close(&load,&result);
 if(load)goto failed;
 if(!ssx3_native_async_file_start_allocated(&load,files,"data/config/music.inf",&result)||
    !ssx3_native_async_file_stop_attempt(load,&stopped,&error)||stopped!=1||
    !ssx3_native_async_file_retire_attempt(load,&count,&result)||result.native_error||
    ssx3_native_async_file_can_publish(load))goto failed;
 (void)ssx3_native_async_file_close(&load,&result);
 if(load)goto failed;
 return 0;
failed:
 error=error?error:result.native_error?result.native_error:EIO;
 free(bytes);
 if(load){int stop_error=0;
  (void)ssx3_native_async_file_stop(load,&stop_error);
  if(!ssx3_native_async_file_retire_attempt(load,&count,&result))_Exit(1);
  (void)ssx3_native_async_file_close(&load,&result);if(load)_Exit(1);
 }
 return error;
}
int ssx3_test_local_storage(const char *);
int ssx3_test_save_device(struct ssx3_native_file_channel *);
int ssx3_test_replay_storage(const char *);
int ssx3_test_movie_audio(struct ssx3_native_file_channel *);
int ssx3_test_audio_ownership(void);
#include "runtime/audio/output_settings.h"
int ssx3_test_sequence_audio(struct ssx3_native_file_channel *,struct ssx3_native_game_scheduler *,const ssx3_native_output_settings *);
int ssx3_test_dynamic_audio_begin(struct ssx3_native_file_channel *,struct ssx3_native_game_scheduler *,struct ssx3_game_services_owner *,struct ssx3_game_random *,const int *,const ssx3_native_output_settings *,int (*)(struct ssx3_native_sound_context *,void *),void *);
int ssx3_test_dynamic_audio_retire_script(void);
int ssx3_test_dynamic_audio_retire_data(void);
int ssx3_test_dynamic_audio_finish(void);
int ssx3_test_group_audio(struct ssx3_native_file_channel *,struct ssx3_native_game_scheduler *,
 struct ssx3_game_services_owner *,struct ssx3_game_random *,const int *,const ssx3_native_output_settings *,
 int (*)(struct ssx3_native_sound_context *,void *),void *);
int ssx3_test_save_context(struct ssx3_native_file_channel *,struct ssx3_game_services_owner *);
/* Exercise real source-owned record producers/consumers. The serialized
 * pointer cell never replaces any existing native equipment allocation. */
static int check_save_records(struct ssx3_game_services_owner *services,
 struct ssx3_game_services_data *data,struct ssx3_game_configuration *configuration)
{
 struct ssx3_character_process *characters=NULL;const void *wire=NULL;
 size_t bytes=0;int error=0,accepted=0;
 if(!ssx3_game_services_characters(services,&characters,&error))return error?error:EIO;
 struct ssx3_game_configuration_values saved=configuration->current;
 if(!ssx3_game_services_encode_settings(services,&wire,&bytes,&error))return error?error:EIO;
 if(bytes!=SSX3_GAME_SAVE_SETTINGS_BYTES)return EINVAL;
 configuration->current.flags^=UINT32_C(0x00300000);configuration->current.values^=UINT32_C(0x12345678);
 uint32_t viewport=configuration->current.flags&UINT32_C(0x00300000);
 if(!ssx3_game_services_restore_settings(services,wire,bytes,&accepted,&error))return error?error:EIO;
 if(!accepted||configuration->current.flags!=((saved.flags&~UINT32_C(0x00300000))|viewport)||
    configuration->current.values!=saved.values)return EINVAL;
 configuration->current=saved;ssx3_game_configuration_store(configuration);
 struct ssx3_character_selection before[6];memcpy(before,characters->selections,sizeof before);
 int16_t *reverse[10];for(unsigned i=0;i<10;i++)reverse[i]=characters->profiles[0][i].equipment.reverse;
 if(!ssx3_game_services_encode_profile(services,0,&wire,&bytes,&error))return error?error:EIO;
 if(bytes!=SSX3_GAME_SAVE_PROFILE_BYTES||memcmp(before,characters->selections,sizeof before)||
    memcmp(data->current_selections,characters->selections,sizeof before))return EINVAL;
 const unsigned char *p=wire;
 if(p[12+0x288]||p[12+0x289]||p[12+0x28a]||p[12+0x28b])return EINVAL;
 if(!ssx3_game_services_restore_profile(services,0,wire,bytes,&accepted,&error))return error?error:EIO;
 if(!accepted)return EINVAL;
 for(unsigned i=0;i<10;i++)if(reverse[i]!=characters->profiles[0][i].equipment.reverse)return EINVAL;
 /* Original CRC comparison includes the entire serialized DWORD. */
 ((unsigned char *)wire)[bytes-1]^=0x80;
 if(!ssx3_game_services_restore_profile(services,0,wire,bytes,&accepted,&error))return error?error:EIO;
 if(accepted)return EINVAL;
 /* Cross the actual service -> mode -> character snapshot join. The menu
  * must publish the session it just selected, rather than a stale copy. */
 if(!ssx3_game_services_mode_session(services,2,&error)||
    !ssx3_game_services_restore_active_selection_snapshot(services,&error))return error?error:EIO;
 if(characters->active_selections[12]!=2||characters->active_selections[13]!=2||
    characters->active_selections[15]!=0||((characters->active_selections[18]>>8)&255u)!=2)return EINVAL;
 for(unsigned i=0;i<6;i++)if(characters->active_selections[i]!=i||characters->active_selections[6+i]!=i)return EINVAL;
 /* Real keyboard text crosses the Source service boundary into all ten
  * existing profile owners. BRONCO hashes to the authenticated unlock13 case. */
 const uint32_t unlock=UINT32_C(1)<<27;
 for(unsigned i=0;i<10;i++)characters->profiles[0][i].detail[9]&=~unlock;
 int recognized=0;
 if(!ssx3_game_services_apply_cheat(services,NULL,"BRONCO",&recognized,&error))return error?error:EIO;
 if(!recognized)return EINVAL;
 for(unsigned i=0;i<10;i++)if(!(characters->profiles[0][i].detail[9]&unlock))return EINVAL;
 if(!ssx3_game_services_apply_cheat(services,NULL,"native-fixture-unknown",&recognized,&error))return error?error:EIO;
 if(recognized)return EINVAL;
 return 0;
}
/* Real base constructors/predicates/destructors, not stand-in callbacks for
 * a concrete gameplay effect. This qualifies the native container boundary. */
static int check_effect_buckets(struct ssx3_native_game_process_context *process)
{
 struct ssx3_game_effect_buckets *owner=&process->effect_buckets;
 struct ssx3_game_effect_node *a=NULL,*b=NULL,*c=NULL;
 int error=ssx3_game_effect_buckets_open(owner,9);if(error)return error;
 error=ssx3_game_effect_bucket_enable_ordering(owner,1);if(error)goto done;
 if((error=ssx3_game_effect_node_create(owner,1,&a))||
    (error=ssx3_game_effect_node_create(owner,1,&b))||
    (error=ssx3_game_effect_node_create(owner,1,&c)))goto done;
 /* Pending objects remain actual owners until the original merge. */
 error=ssx3_game_effect_buckets_close(owner);
 if(error!=EBUSY||!owner->opened){error=EIO;goto done;}
 error=ssx3_game_effect_bucket_merge(owner,1);if(error)goto done;
 if(ssx3_game_effect_bucket_first(owner,1)!=c||ssx3_game_effect_bucket_last(owner,1)!=a||
    ssx3_game_effect_bucket_next(owner,1,c)!=b||ssx3_game_effect_bucket_next(owner,1,b)!=a||
    ssx3_game_effect_bucket_previous(owner,1,a)!=b){error=EIO;goto done;}
 ssx3_game_effect_node_remove(b);
 {struct ssx3_game_effect_result r=b->ops->destroy(b);
  if(!r.consumed){fprintf(stderr,"effect fixture retained removed base owner\n");_Exit(1);}
  b=NULL;if(r.native_error){error=r.native_error;goto done;}}
 error=ssx3_game_effect_buckets_close(owner);if(error||owner->opened){if(!error)error=EBUSY;goto done;}
 /* Reuse and fatal partial-load unwind consume actual pending allocations. */
 a=c=NULL;error=ssx3_game_effect_buckets_open(owner,9);if(error)goto done;
 error=ssx3_game_effect_bucket_enable_ordering(owner,1);if(error)goto done;
 error=ssx3_game_effect_node_create(owner,1,&a);if(error)goto done;
 error=ssx3_game_effect_buckets_abort(owner);if(!error&&owner->opened)error=EBUSY;
done:
 if(owner->opened){int cleanup=ssx3_game_effect_buckets_abort(owner);
  if(owner->opened){fprintf(stderr,"effect fixture retained bucket backing: %d\n",cleanup);_Exit(1);}
  if(!error)error=cleanup;}
 return error;
}
static void *source(void *argument)
{
 fixture_phase("source_setup");
 struct fixture *f=argument; struct ssx3_native_process_services *process_services=NULL;
 struct ssx3_process_callbacks *callbacks=NULL; struct ssx3_native_timer_service *timers=NULL;
 struct ssx3_native_file_channel *files=NULL;
 struct ssx3_native_game_scheduler *scheduler=NULL;
 struct ssx3_native_movie *movie=NULL;
 struct ssx3_native_execution_manager *execution=NULL;
 struct ssx3_native_input_engine input_engine;
 struct ssx3_native_replay_input *replay=NULL;pthread_mutex_t replay_lock;
 int replay_lock_live=0;
 struct ssx3_native_first_state_process frontend={0};
 struct ssx3_native_save_signing_key signing={0};
 struct ssx3_native_game_process_context game_process={0};
 struct ssx3_native_game_process_input game_engine={0};
 struct ssx3_native_process_startup startup={0};
 struct ssx3_native_system_preferences_owner preferences={0};
 struct resource_task resource={.task={.run=load_resources}};
 struct ssx3_native_file_result file_result={0}; struct ssx3_game_services_owner *services=NULL;
 struct ssx3_game_configuration configuration={0},*first=NULL,*second=NULL;
 struct ssx3_game_services_data *data=NULL; struct ssx3_render_world world={0};
 struct ssx3_game_score_defaults score_defaults;
 struct ssx3_map_texture_catalog service_map_catalog;
 struct ssx3_renderer_process process={0}; struct ssx3_graphics graphics={0};
 atomic_uint prior_notifications;atomic_init(&prior_notifications,0);
 ssx3_startup_native_graphics_producer *producer=NULL; ssx3_native_graphics_receipt receipt={0};
 /* Original mutable geometry capacity 30A6B8 begins at1500. */
 float view[4][16]={0}; uint8_t gamma[256]; int error=0,priority=1,device_attempted=0;
 for(unsigned i=0;i<256;i++)gamma[i]=(uint8_t)i;
 if(!ssx3_native_numeric_thread_init()){fail(f,"numeric policy",0);goto out;}
 error=ssx3_native_title_executable_authenticate(f->xbe,f->xbe_bytes);if(error){fail(f,"save executable input",error);goto out;}
 error=ssx3_native_save_signing_key_initialize(&signing,f->xbe,f->xbe_bytes,f->save_key,f->save_key_bytes,f->save_platform_key,f->save_platform_key_bytes);
 if(error){fail(f,"save signing capability",error);goto out;}
 frontend.save_dir_fd=f->save_fd;frontend.save_signature_key=signing.present?signing.bytes:NULL;
 frontend.save_signature_key_bytes=signing.present?sizeof signing.bytes:0;
 if(!ssx3_native_process_services_actor_open(&process_services,&error)){fail(f,"process services actor open",error);goto out;}
 f->process_services=process_services;callbacks=ssx3_native_process_services_callbacks(process_services);
 if(!ssx3_native_process_services_clock_open(process_services,&error)){fail(f,"process services clock open",error);goto out;}
 timers=ssx3_native_process_services_timers(process_services);
 scheduler=ssx3_native_process_services_scheduler(process_services);
 if(!ssx3_native_process_services_files_open(process_services,f->fs,&file_result)){
  fail(f,"process services files open",file_result.native_error);goto out;
 }
 files=ssx3_native_process_services_files(process_services);
 error=check_async_files(files);if(error){fail(f,"async file ownership",error);goto out;}
 error=check_mapgfx_provider(files);if(error){fail(f,"mapgfx provider ownership",error);goto out;}
 error=ssx3_test_save_device(files);if(error){fail(f,"native save I/O ownership",error);goto out;}
 data=calloc(1,sizeof *data); if(!data){fail(f,"service data allocation",0);goto out;}
 if(!ssx3_game_score_defaults_decode_executable(&score_defaults,f->xbe,f->xbe_bytes)){
  fail(f,"score defaults asset decode",0);goto out;
 }
 /* This fixture composes real process, settings and service owners; it does
  * not enter the game loop or claim a complete outer process startup. The
  * callback owner is borrowed for the lifetime of these component owners. */
 game_engine.loop.callbacks=callbacks;
 ssx3_native_process_startup_construct(&startup);
 error=ssx3_native_game_process_context_bind(&game_process,&frontend,&game_engine,&startup,callbacks);
 if(error){fail(f,"process owner bind",error);goto out;}
 error=ssx3_native_game_process_context_publish(&game_process);
 if(error){fail(f,"process owner publish",error);goto out;}
 void *settings=NULL;size_t settings_bytes=0;
 error=ssx3_test_input_file(f->settings_path,256,256,&settings,&settings_bytes);
 const struct ssx3_native_original_preferences_override policy={0,0,1};
 if(!error)error=ssx3_native_system_preferences_decode(&preferences,settings,settings_bytes,1,NULL,&policy);
 free(settings);
 if(error){fail(f,"system preferences load",error);goto out;}
 error=ssx3_native_game_process_open_system_preferences(&game_process,&preferences);
 if(error){fail(f,"system manager open",error);goto out;}
 error=ssx3_player_computer_tuning_decode(&game_process.player,f->xbe,f->xbe_bytes);
 if(error){fail(f,"computer rider title tuning",error);goto out;}
 error=ssx3_game_mode_prepare(&game_process.game_mode,f->xbe,f->xbe_bytes);
 if(error){fail(f,"game mode title tables",error);goto out;}
 error=check_effect_buckets(&game_process);
 if(error){fail(f,"native effect bucket owner",error);goto out;}
 error=ssx3_map_texture_catalog_decode(&service_map_catalog,f->xbe,f->xbe_bytes);
 if(error){fail(f,"course catalog decode",error);goto out;}
 if(!ssx3_game_services_create(&services,files,&priority,&game_process,&configuration,data,&score_defaults,&service_map_catalog,&error)){
  fail(f,"game services create",error);goto out;
 }
 error=pthread_mutex_init(&replay_lock,NULL);
 if(error){fail(f,"replay mutex",error);goto out;}replay_lock_live=1;
 ssx3_native_input_engine_init(&input_engine,&replay,&replay_lock);
 if(!ssx3_native_execution_manager_open(&execution,timers,&input_engine.engine,60,&error)){
  fail(f,"execution manager open",error);goto out;
 }
 f->execution_slot=&execution;
 /* The fixture's process loop borrows this same real execution owner while
  * component workers run; it remains alive through all task retirement. */
 game_engine.loop.execution=execution;
 error=ssx3_game_services_bind_execution(services,&execution);
 if(error){fail(f,"services execution binding",error);goto out;}
 /* No task or Source request has been submitted. This wake must come from
  * the real native input timer's authenticated engine-event tail. */
 if(!ssx3_native_execution_manager_wait(execution,&error)){
  fail(f,"idle Source timer wake",error);goto out;
 }
 resource.services=services;resource.course_catalog=&service_map_catalog;
 if(!join_resources(execution,&resource,&error)){
  fail(f,"worker lazy services",error);goto out;
 }
 first=resource.first;
 if(first!=resource.second){fail(f,"worker service identity",0);goto out;}
 if(!ssx3_game_services_configuration(services,&second,&error) || first!=second || first!=&configuration){
  fail(f,"game services getter identity",error);goto out;
 }
 for(unsigned i=0;i<22;i++){
  unsigned first_row=0;while(service_map_catalog.maps[first_row].key!=service_map_catalog.maps[i].key)++first_row;
  struct ssx3_course_descriptor descriptor;int32_t count=0;uint32_t bits;
  error=ssx3_game_services_course_count(services,service_map_catalog.maps[i].key,&count);
  if(!error)error=ssx3_game_services_course_descriptor(services,service_map_catalog.maps[i].key,&descriptor);
  memcpy(&bits,&count,4);
  if(error||bits!=service_map_catalog.maps[first_row].tail[0]||memcmp(&descriptor,&service_map_catalog.maps[first_row],sizeof descriptor)){
   fail(f,"course descriptor lookup",error);goto out;
  }
 }
 int32_t missing=INT32_MIN;for(unsigned i=0;i<22;i++)if(service_map_catalog.maps[i].key==missing){missing++;i=(unsigned)-1;}
 struct ssx3_course_descriptor missing_row;int32_t missing_count;
 error=ssx3_game_services_course_count(services,missing,&missing_count);
 if(!error)error=ssx3_game_services_course_descriptor(services,missing,&missing_row);
 if(error||missing_count||memcmp(&missing_row,&service_map_catalog.maps[0],sizeof missing_row)){
  fail(f,"course descriptor miss",error);goto out;
 }
 printf("GAME_SERVICES_COURSE_DESCRIPTOR_PASS authored_keys_miss_count0_firstrow_fallback_worker_actor\n");

 if(!game_process.system_manager||game_process.system_manager_borrowers!=1||
    game_process.game_mode.service_borrowers!=1){
  fail(f,"live service owner borrows",0);goto out;
 }
 ssx3_native_graphics_outcome o=ssx3_startup_native_graphics_producer_open(f->core,&producer);
 if(o.code){fail(f,"producer open",o.code);goto out;}
 const struct ssx3_host_graphics_configuration config={640,480,VK_FORMAT_R8G8B8A8_UNORM,
  VK_FORMAT_D32_SFLOAT_S8_UINT,VK_SAMPLE_COUNT_1_BIT};
 device_attempted=1;
 o=settle(producer,ssx3_startup_native_graphics_device_create(producer,&config,&receipt),&receipt);
 if(o.code || !receipt.complete){fail(f,"device create",o.code);goto out;}
 graphics.producer=producer; ssx3_render_world_initialize(&world); world.files=files;
 ssx3_native_file_failure_notification old_hook=NULL;void *old_context=NULL;
 unsigned old_retries=0;int hook_installed=0;
 error=ssx3_native_file_set_failure_notification(files,prior_file_failure,&prior_notifications,3,
  &old_hook,&old_context,&old_retries,&hook_installed);
 if(error||!hook_installed||old_hook){fail(f,"prior file hook admission",error);goto out;}

 error=ssx3_renderer_process_open(&process,&world,&graphics,producer,callbacks,files,services,
  f->xbe,f->xbe_bytes,view,4,gamma,1500);
 if(error){fprintf(stderr,"renderer failure graphics=%u code=%u native=%d cleanup=%d queue=%u result=%u window=%u image=%u operation=%s detail=%s\n",graphics.failed,graphics.first_failure.code,graphics.first_failure.native_error,graphics.first_failure.cleanup_error,graphics.first_failure.queue.code,graphics.first_failure.native_result.code,graphics.first_failure.window.code,graphics.first_image_failure.status,graphics.first_image_failure.operation,graphics.first_image_failure.detail);fprintf(stderr,"window cause code=%u session=%u events=%u inner=%u stage=%u source=%u sdk=%s native_op=%s native_detail=%s\n",graphics.first_failure.window_cause.code,graphics.first_failure.window_cause.session,graphics.first_failure.window_cause.events,graphics.first_failure.window_cause.inner.code,graphics.first_failure.window_cause.inner.stage,graphics.first_failure.window_cause.inner.source,graphics.first_failure.window_cause.inner.sdk_error,graphics.first_failure.window_cause.inner.native_error.operation,graphics.first_failure.window_cause.inner.native_error.detail);fail(f,"renderer process open",error);goto out;}
 if(!process.initialized || !process.renderer || world.renderer!=&process.renderer->renderer ||
    !process.console.scheduler_installed || !process.console.hook_installed){
  fail(f,"renderer publication",0);goto out;
 }
 if(!world.light_provider||ssx3_renderer_process_lights_backing(&process.lights)){
  fail(f,"genuine empty startup light owner",0);goto out;
 }
 struct ssx3_abort_console duplicate={0};
 error=ssx3_abort_console_open(&duplicate,&process.renderer->renderer,producer,callbacks,files,services,
  f->xbe,f->xbe_bytes);
 if(error!=EBUSY||duplicate.callbacks||duplicate.scheduler_installed||duplicate.hook_installed){
  fail(f,"duplicate console registration ownership",error);goto out;
 }
 if(!ssx3_renderer_bind_source_execution(&process.renderer->renderer,&execution)){
  fail(f,"renderer execution binding",0);goto out;
 }
 frontend.renderer=&process.renderer->renderer;frontend.files=files;frontend.file_priority=&priority;
 resource=(struct resource_task){.task={.run=load_resources},.services=services,
  .frontend=&frontend,.fonts=1};
 if(!join_resources(execution,&resource,&error)){
  fail(f,"worker real font resources",error);goto out;
 }
 if(resource.first!=first||resource.second!=first||!frontend.fonts||
    frontend.fonts->count!=2||frontend.fonts->load_cursor!=2){
  fail(f,"worker resource publication",0);goto out;
 }
 for(unsigned i=0;i<frontend.fonts->count;i++){
  const struct ssx3_native_font_resource *font=frontend.fonts->entries[i].font;
  if(!font||font->texture_id<0||!font->data.atlas_size||!font->data.lookup.count||
     !ssx3_renderer_texture_selector_present(frontend.renderer,font->texture_id)){
   fail(f,"worker font atlas publication",(int)i);goto out;
  }
 }
 /* Exercise the actual camera snapshot and shader-constant owner in one
  * frame bank. Far-plane changes must not reuse the previous snapshot. */
 {
  struct ssx3_renderer *r=frontend.renderer;
  struct ssx3_camera_state *camera=r->camera;
  if(!camera||camera<r->owner->cameras||camera>=r->owner->cameras+3){fail(f,"camera fixture scope",0);goto out;}
  memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
  if(!ssx3_renderer_view_stack_push(r,&process.view)){ssx3_renderer_pop_camera(r);fail(f,"camera view push",0);goto out;}
  ssx3_renderer_view_stack_identity(r,&process.view);
  ssx3_renderer_set_orthographic(r,0,0,640,480,0,1,0,0);
  unsigned a=ssx3_renderer_select_state_snapshot(r);
  if(ssx3_renderer_has_error(r)||a>=32){ssx3_renderer_pop_camera(r);ssx3_renderer_view_stack_pop(r,&process.view);fail(f,"orthographic snapshot",0);goto out;}
  struct ssx3_matrix_key *first_key=&r->matrix_banks[(unsigned)r->frame_number%2][a].key;
  if(ssx3_renderer_has_error(r)||first_key->projection!=0||first_key->near_depth!=0||first_key->far_depth!=1||
     !ssx3_renderer_select_matrix(r,a)||r->uploaded_viewport_scale[2]!=16777215.0f||r->uploaded_viewport_bias[2]!=0){
   ssx3_renderer_pop_camera(r);ssx3_renderer_view_stack_pop(r,&process.view);fail(f,"orthographic projection constants",0);goto out;
  }
  /* The actual draw command restores the standard base after applying its
   * selected camera when the preceding transform was alternate. */
  if(r->alternate_transform_active){
   ssx3_renderer_restore_standard_transform(r);r->alternate_transform_active=0;
   if(!ssx3_renderer_reset_derived_state(r)){
    ssx3_renderer_pop_camera(r);ssx3_renderer_view_stack_pop(r,&process.view);fail(f,"camera standard transform",0);goto out;
   }
  }
  /* The shared glyph/mesh shaders map the uploaded projected coordinate
   * through this viewport. Test both vertical corners, not just depth. */
  float top_w=r->special_final_rows[3][3];
  float bottom_w=480.0f*r->special_final_rows[3][1]+r->special_final_rows[3][3];
  if(top_w==0||bottom_w==0){
   ssx3_renderer_pop_camera(r);ssx3_renderer_view_stack_pop(r,&process.view);fail(f,"orthographic clip W",0);goto out;
  }
  float top_y=(r->special_final_rows[1][3]/top_w)*r->uploaded_viewport_scale[1]+r->uploaded_viewport_bias[1];
  float bottom_y=((480.0f*r->special_final_rows[1][1]+r->special_final_rows[1][3])/bottom_w)*r->uploaded_viewport_scale[1]+r->uploaded_viewport_bias[1];
  float right_w=640.0f*r->special_final_rows[3][0]+r->special_final_rows[3][3];
  if(right_w==0){ssx3_renderer_pop_camera(r);ssx3_renderer_view_stack_pop(r,&process.view);fail(f,"orthographic right clip W",0);goto out;}
  float left_x=(r->special_final_rows[0][3]/top_w)*r->uploaded_viewport_scale[0]+r->uploaded_viewport_bias[0];
  float right_x=((640.0f*r->special_final_rows[0][0]+r->special_final_rows[0][3])/right_w)*r->uploaded_viewport_scale[0]+r->uploaded_viewport_bias[0];
  if(!(top_y>-1.0f&&top_y<1.0f&&bottom_y>479.0f&&bottom_y<481.0f&&left_x>-1.0f&&left_x<1.0f&&right_x>639.0f&&right_x<641.0f)){
   ssx3_renderer_pop_camera(r);ssx3_renderer_view_stack_pop(r,&process.view);fail(f,"orthographic vertical orientation",0);goto out;
  }
  ssx3_renderer_set_orthographic(r,0,0,640,480,0,1,0,0);
  if(ssx3_renderer_select_state_snapshot(r)!=a){
   ssx3_renderer_pop_camera(r);ssx3_renderer_view_stack_pop(r,&process.view);fail(f,"camera snapshot reuse",0);goto out;
  }
  ssx3_renderer_set_orthographic(r,0,0,640,480,0,2,0,0);
  unsigned b=ssx3_renderer_select_state_snapshot(r);
  if(ssx3_renderer_has_error(r)||b>=32||a==b||r->matrix_banks[(unsigned)r->frame_number%2][b].key.far_depth!=2){
   ssx3_renderer_pop_camera(r);ssx3_renderer_view_stack_pop(r,&process.view);fail(f,"camera far-plane cache identity",0);goto out;
  }
  if(!ssx3_renderer_set_perspective(r,0.75f,5,1000)){
   ssx3_renderer_pop_camera(r);ssx3_renderer_view_stack_pop(r,&process.view);fail(f,"perspective setup",0);goto out;
  }
  unsigned c=ssx3_renderer_select_state_snapshot(r);
  if(ssx3_renderer_has_error(r)||c>=32){ssx3_renderer_pop_camera(r);ssx3_renderer_view_stack_pop(r,&process.view);fail(f,"perspective snapshot",0);goto out;}
  struct ssx3_matrix_key *perspective=&r->matrix_banks[(unsigned)r->frame_number%2][c].key;
  if(ssx3_renderer_has_error(r)||perspective->projection!=r->camera->projection||
     perspective->near_depth!=r->camera->near_depth||perspective->far_depth!=1000||
     r->camera->raw_field_of_view!=(r->owner->projection_mode==2?1.125f:0.75f)||!ssx3_renderer_select_matrix(r,c)||
     !(r->uploaded_viewport_scale[2]>0)||!(r->uploaded_viewport_bias[2]>0)){
   ssx3_renderer_pop_camera(r);ssx3_renderer_view_stack_pop(r,&process.view);fail(f,"perspective projection constants",0);goto out;
  }
  ssx3_renderer_pop_camera(r);
  if(!ssx3_renderer_view_stack_pop(r,&process.view)){fail(f,"camera view pop",0);goto out;}
 }
 /* Real MAD decode, modern RGBA conversion/upload/draw/presentation and
  * retirement. No sound device exists, so this uses the real no-audio branch. */
 error=ssx3_native_movie_create(&movie,scheduler,NULL,files,frontend.renderer,
  "data/movies/eabig.mad",NULL,0,32);
 if(error){fail(f,"real movie create",error);goto out;}
 if(!movie||!movie->decoder.ready||!movie->frame_pending||!movie->decoder.width||
    !movie->decoder.height||!movie->image.opened||movie->image.selector<0||
    !ssx3_renderer_texture_selector_present(frontend.renderer,movie->image.selector)){
  fail(f,"movie real first frame and GPU backing",0);goto out;
 }
 /* Exercise the separate real initialization API after the movie borrowed
  * the renderer. This is component input, not an invented title initializer. */
 if(ssx3_renderer_process_lights_initialize(&process.lights,7)!=SSX3_PROCESS_LIGHTS_OK){
  fail(f,"real light backing allocation",0);goto out;
 }
 struct ssx3_dynamic_lights *lights=ssx3_renderer_process_lights_backing(&process.lights);
 int32_t light_index=-1;unsigned char ready=0;
 if(!lights||!ssx3_dynamic_lights_allocate(lights,&light_index)||light_index!=7||
    !ssx3_renderer_frame_ready(process.renderer,&ready)||lights->cursor!=7){
  fail(f,"live light backing reset admission",light_index);goto out;
 }
 /* Consume real frames on the real clock until decoded image data contains
  * visible luma. The EA opening can legitimately begin with black frames. */
 unsigned decoded=0,clock_waits=0;int visible=0;
 while(decoded<300&&!visible){
  struct ssx3_native_movie_input input;
  error=ssx3_native_movie_decoder_frame(&movie->decoder,&input);
  if(error){fail(f,"movie decoded image",error);goto out;}
  size_t lit=0,luma=(size_t)input.width*input.height;
  for(size_t i=0;i<luma;i++)if(input.plane[0][i]>64)++lit;
  if(lit>luma/100){visible=1;break;}
  error=ssx3_native_movie_draw(movie,&process.renderer->commands,&process.view,0);
  if(error){fail(f,"movie preceding frame",error);goto out;}
  ssx3_native_renderer_frame(frontend.renderer,&process.renderer->commands);
  if(ssx3_renderer_has_error(frontend.renderer)){fail(f,"movie preceding render",frontend.renderer->native_error);goto out;}
  ++decoded;
  while(!movie->frame_pending){
   int complete=0;error=ssx3_native_movie_update(movie,&complete);
   if(error||complete){fail(f,"movie next real frame",error?error:ENODATA);goto out;}
   if(++clock_waits>20000){fail(f,"movie clock did not advance",ETIMEDOUT);goto out;}
   if(!movie->frame_pending&&!ssx3_native_file_pump_actor(files,&error)){fail(f,"movie clock wait",error);goto out;}
  }
 }
 if(!visible){fail(f,"movie contains no visible decoded frame",0);goto out;}
 /* MAIN acknowledges this request only after finishing its current
  * presentation and inspection. Source must not count a previous ticket
  * whose present completion already woke it. */
 atomic_store(&f->capture_arm,1);
 for(unsigned i=0;i<1000&&!atomic_load(&f->capture_armed);i++)
  if(!ssx3_native_file_pump_actor(files,&error)){fail(f,"movie readback arm wait",error);goto out;}
 if(!atomic_load(&f->capture_armed)){fail(f,"movie readback arm",ETIMEDOUT);goto out;}
 atomic_store(&f->capture_movie,1);
 uint32_t decoded_counter=movie->decoder.frame_counter;
 error=ssx3_native_movie_draw(movie,&process.renderer->commands,&process.view,0);
 if(error){fail(f,"movie RGBA draw admission",error);goto out;}
 if(movie->frame_pending||movie->decoder.ready||!movie->image.published){
  fail(f,"movie actual decoded-frame consumption",0);goto out;
 }
 /* Sort 32 remains queued after the first frame's early threshold 8. The
  * second frame executes it in prior-tail threshold 33 before presenting.
  * Neither call decodes or advances the movie clock. */
 for(unsigned i=0;i<2;i++){
  ssx3_native_renderer_frame(frontend.renderer,&process.renderer->commands);
  if(ssx3_renderer_has_error(frontend.renderer)){
   fail(f,"movie native frame execution",frontend.renderer->native_error);goto out;
  }
 }
 for(unsigned i=0;i<1000&&atomic_load(&f->capture_seen)<2;i++)
  if(!ssx3_native_file_pump_actor(files,&error)){fail(f,"movie readback wait",error);goto out;}
 atomic_store(&f->capture_movie,0);
 if(atomic_load(&f->capture_seen)<2||!atomic_load(&f->capture_nonblack)){
  fail(f,"movie presented readback is black",atomic_load(&f->capture_seen));goto out;
 }
 if(movie->image.dirty||movie->image.consumer_error||movie->decoder.frame_counter!=decoded_counter){
  fail(f,"movie RGBA upload/decoder ownership",0);goto out;
 }
 if(!ssx3_dynamic_lights_allocate(lights,&light_index)||lights->cursor!=8){
  fail(f,"light backing reuse",0);goto out;
 }
 /* One actual eight-draw batch owns geometry/uniforms after stack reuse;
  * explicit captures also check pre-LUT GPU repaint and restoration. */
 {
  struct ssx3_graphics *g=frontend.renderer->graphics;struct ssx3_native_raster saved=g->raster;
  g->raster.alpha_test=0;g->raster.blend_enabled=0;g->raster.depth_mode=0;g->raster.stencil_requested=0;g->raster.cull=SSX3_CULL_NONE;g->raster.color_write=15;
  atomic_store(&f->capture_seen,0);atomic_store(&f->capture_movie,2);
  struct ssx3_native_surface *release_loan=NULL;
  int ok=ssx3_texture_level_surface(g,frontend.renderer->owner->default_back_image,0,&release_loan);
  if(ok)ok=queue_owned_quads(frontend.renderer);
  /* This ordinary release crosses the producer flush boundary while eight
   * real draws are queued. The later captured pixels prove they executed. */
  if(ok)ok=ssx3_surface_release(g,&release_loan)&&!release_loan&&!g->packet_count;
  if(ok)ok=ssx3_renderer_frame_present(frontend.renderer);
  if(release_loan&&!ssx3_surface_release(g,&release_loan))_Exit(1);
  g->raster=saved;
  if(!ok){fail(f,"owned eight-draw batch",0);goto out;}
  for(unsigned i=0;i<1000&&atomic_load(&f->capture_seen)<1;i++){if(!ssx3_native_file_pump_actor(files,&error)){fail(f,"packet capture wait",error);goto out;}struct timespec pause={0,1000000};nanosleep(&pause,NULL);}
  if(atomic_load(&f->capture_seen)<1){fail(f,"packet capture timeout",0);goto out;}
  for(unsigned pass=0;pass<2;pass++){
   unsigned char table[768];for(unsigned i=0;i<768;i++)table[i]=(unsigned char)(pass?(i&255u):255u-(i&255u));
   unsigned match=0;ssx3_native_graphics_outcome gamma=ssx3_startup_native_graphics_gamma_runtime(g->producer,table,1,&match);
   if(gamma.code||!match){fail(f,"GPU retained-frame gamma repaint",gamma.code);goto out;}
   atomic_store(&f->capture_movie,3+(int)pass);
   for(unsigned i=0;i<1000&&atomic_load(&f->capture_seen)<2+(int)pass;i++){if(!ssx3_native_file_pump_actor(files,&error)){fail(f,"gamma capture wait",error);goto out;}struct timespec pause={0,1000000};nanosleep(&pause,NULL);}
   if(atomic_load(&f->capture_seen)<2+(int)pass){fail(f,"gamma capture timeout",(int)pass);goto out;}
  }
  atomic_store(&f->capture_movie,0);
 }
 if(!ssx3_native_movie_close(&movie,&error)||error){fail(f,"movie ordered close",error);goto out;}
 /* A missing archive-qualified member fails a genuine OPEN without invoking
  * the separate direct-file terminal notification. */
 error=ssx3_native_movie_create(&movie,scheduler,NULL,files,frontend.renderer,
  "|native-fixture-absent.mad",NULL,0,0);
 if(error!=EIO||!movie){fail(f,"movie failed-open admission",error);goto out;}
 {
  uint32_t requests=1;struct ssx3_native_first_state_process owner={.movie_requests=&requests};
  struct ssx3_native_first_state *state=calloc(1,sizeof *state);
  if(!state){fail(f,"state retirement allocation",ENOMEM);goto out;}
  state->process=&owner;state->movie=movie;movie=NULL;
  state->fade.phase=1.0f;state->movie_pending=1;state->movie_update_suppressed=1;
  if(!ssx3_native_first_state_preferences_open(state,&error)){
   movie=state->movie;free(state);fail(f,"state preferences admission",error);goto out;
  }
  struct ssx3_native_game_state_result retired=ssx3_native_first_state_ready(&state->state);
  if(state->movie||retired.native_error!=EIO||!retired.value||requests||state->movie_pending||
     state->movie_update_suppressed||owner.menu_preferences.values){
   movie=state->movie;ssx3_native_first_state_preferences_close(state);free(state);
   fail(f,"state consumed movie retirement",retired.native_error);goto out;
  }
  free(state);
 }
 fixture_phase("save_and_media");
 error=check_save_records(services,data,&configuration);if(error){fail(f,"native save record owners",error);goto out;}
 error=ssx3_test_save_context(files,services);if(error){fail(f,"native save context owners",error);goto out;}
 error=ssx3_test_movie_audio(files);if(error){fail(f,"actual movie GSTR audio decode",error);goto out;}
 /* Explicit native stereo fixture policy. The decision under test is the
  * original unsynchronized sequence's real callback/prebuffer release. */
 const ssx3_native_output_settings sequence_output={.mix={.mode=NATIVE_AUDIO_STEREO}};
 error=ssx3_test_sequence_audio(files,scheduler,&sequence_output);
 if(error){fail(f,"actual sequence prebuffer and host-ring PCM",error);goto out;}
  f->service_data=data;
  struct ui_audio_scope ui_scope={execution,services,&frontend,&process,scheduler,f,data,timers,producer};
 fixture_phase("baseline_Player_Sound_UI");
 error=ssx3_test_group_audio(files,scheduler,services,&world.random,&priority,&sequence_output,check_ui_with_sound,&ui_scope);
 if(error){fail(f,"actual group/MIDI ownership and PCM",error);goto out;}
 const char *score_route=ssx3_test_path("SSX3_NATIVE_TEST_BAM40_DIR");
 if(score_route&&*score_route){
  /* First complete and retire the baseline Sound/GameModule/World/Player
   * lifetime, then construct a distinct scoring lifetime and event queue. */
  f->player_score_scope=1;
  fixture_phase("scoring_Player_Sound_UI");
  error=ssx3_test_group_audio(files,scheduler,services,&world.random,&priority,&sequence_output,check_ui_with_sound,&ui_scope);
  f->player_score_scope=0;
  if(error){fail(f,"actual scoring owner lifetime",error);goto out;}
 }

 const char *dynamic_route=ssx3_test_path("SSX3_NATIVE_TEST_BAM8_DIR");
 if(dynamic_route&&*dynamic_route){
  f->player_score_scope=2;
  fixture_phase("dynamic_Player_Sound_UI");
  error=ssx3_test_dynamic_audio_begin(files,scheduler,services,&world.random,&priority,&sequence_output,check_ui_with_sound,&ui_scope);
  f->player_score_scope=0;
  if(error){fail(f,"dynamic owner lifetime",error);_Exit(1);}
 }
 if(getenv("SSX3_NATIVE_TEST_LOADER30_BACKEND_ERROR")&&!ssx3_test_loader30_backend_verified()){fail(f,"backend production coverage missing",ENODATA);goto out;}
 fixture_phase("retirement_and_grid");
 if(!ssx3_test_loader30_backend_verified()&&lights->cursor!=7){fail(f,"movie drains live light provider",lights->cursor);goto out;}

 struct ssx3_native_execution_manager *quiesced_owner=execution;
 if(!check_execution_quiesce(execution,files,&error)){
  fail(f,"execution manager quiesce",error);goto out;
 }
 if(!execution||execution!=quiesced_owner){fail(f,"quiesce retains manager owner",0);goto out;}
 int execution_closed=ssx3_native_execution_manager_close(&execution,&error);
 if(!execution)game_engine.loop.execution=NULL;
 if(!execution_closed){fail(f,"execution manager close",error);goto out;}
 if(!ssx3_native_process_fonts_close(&frontend,&error)){
  fail(f,"Source font cleanup",error);goto out;
 }
 if(dynamic_route&&*dynamic_route){error=ssx3_test_dynamic_audio_retire_script();if(error){fail(f,"dynamic Script retirement",error);_Exit(1);}}
 /* Verify repeated lifecycle uses fresh genuine owners and real teardown. */
 if(!ssx3_test_loader30_backend_verified()&&!leave_draw_for_retirement(&process.renderer->renderer)){
  fail(f,"renderer retirement live draw admission",0);goto out;
 }
 error=ssx3_native_outer_renderer_close(&frontend,&process);
 if(error){fail(f,"renderer process close",error);goto out;}
 if(dynamic_route&&*dynamic_route){
  error=ssx3_test_dynamic_audio_retire_data();if(!error)error=ssx3_test_dynamic_audio_finish();
  if(error){fail(f,"dynamic Sound/data retirement",error);_Exit(1);}
  if(getenv("SSX3_NATIVE_TEST_AUDIO46_PENDING_ABORT")){
   error=ssx3_test_group_audio(files,scheduler,services,&world.random,&priority,&sequence_output,NULL,NULL);
   if(error){fail(f,"replacement Sound real audio and retirement",error);_Exit(1);}
   puts("AUDIO46_PENDING_REPLACEMENT_PASS real_fresh_Sound_audio_and_parent_retirement");
  }
 }
 if(world.renderer || world.light_provider || process.console.scheduler_installed || process.console.hook_installed){
  fail(f,"renderer unpublication",0);goto out;
 }
 for(unsigned i=0;i<16;i++)if(callbacks->slots[i].callback&&callbacks->slots[i].context==&process.console){
  fail(f,"renderer callback context retirement",(int)i);goto out;
 }
 hook_installed=0;old_hook=NULL;old_context=NULL;old_retries=0;
 error=ssx3_native_file_set_failure_notification(files,NULL,NULL,0,
  &old_hook,&old_context,&old_retries,&hook_installed);
 if(error||!hook_installed||old_hook!=prior_file_failure||old_context!=&prior_notifications||old_retries!=3){
  fail(f,"real prior file hook restoration",error);goto out;
 }
 if(ssx3_test_loader30_backend_verified())goto out;
 error=ssx3_renderer_process_open(&process,&world,&graphics,producer,callbacks,files,services,
  f->xbe,f->xbe_bytes,view,4,gamma,1500);
 if(error){fail(f,"renderer process reopen",error);goto out;}
 if(f->grid[0].bytes){
  error=ssx3_test_grid_setting(&process,
   f->grid[0].bytes,f->grid[0].size,f->grid[1].bytes,f->grid[1].size,
   f->grid[2].bytes,f->grid[2].size,f->grid[3].bytes,f->grid[3].size,
   f->grid[4].bytes,f->grid[4].size,f->grid[5].bytes,f->grid[5].size,
   f->grid[6].bytes,f->grid[6].size,f->grid[7].bytes,f->grid[7].size,
   f->grid[8].bytes,f->grid[8].size,f->grid[9].bytes,f->grid[9].size,
   f->grid[10].bytes,f->grid[10].size,f->grid[11].bytes,f->grid[11].size,
   f->grid[12].bytes,f->grid[12].size,
   f->grid[13].bytes,f->grid[13].size,f->grid[14].bytes,f->grid[14].size,
   f->grid[15].bytes,f->grid[15].size,f->grid[16].bytes,f->grid[16].size);
  if(error){fail(f,"actual BAM grid reader/setting ownership",error);goto out;}
  puts("GRID_OWNERS_PASS real_BAM_patch_normals_textures setting_channel11 empty_layer draw_copy bank_discard normal_backing_retained tile_registry_retire_reload real_patch_model_chain_append_discard material_model_publication_slot_reuse pose_hierarchy world_texture9_10_queue_retirement kind3_model_dependency_spatial_draw");
  error=ssx3_test_grid_metadata(&process,f->grid[0].bytes,f->grid[0].size,
   f->grid[15].bytes,f->grid[15].size,f->grid[13].bytes,f->grid[13].size,
   f->grid[14].bytes,f->grid[14].size,f->grid[17].bytes,f->grid[17].size,
   f->grid[18].bytes,f->grid[18].size,f->grid[19].bytes,f->grid[19].size,
   f->grid[22].bytes,f->grid[22].size);
  if(error){fail(f,"actual BAM paths/metadata ownership",error);goto out;}
  puts("GRID_METADATA_PASS real_record12_3_keyed_cache_sphere_box_plane_pair_triangle_queries_reuse real_path_record12_1 metadata_first_binding_missing_next_object retained_scene_query_over512 cleanup");
  error=ssx3_test_grid_metadata_complete(&process,f->grid[0].bytes,f->grid[0].size,
   f->grid[15].bytes,f->grid[15].size,f->grid[13].bytes,f->grid[13].size,
   f->grid[14].bytes,f->grid[14].size,f->grid[17].bytes,f->grid[17].size,
   f->grid[18].bytes,f->grid[18].size,f->grid[19].bytes,f->grid[19].size);
  if(error){fail(f,"complete native metadata transfer/map ownership",error);goto out;}
  puts("GRID_METADATA_COMPLETE_PASS unmodified_BAM_metadata_566_object_217_material_29_path_transfers native_six_lane_selection actual_map_replacement_shared_nested_values_retired fixture_template_instances_not_full_world");
  error=ssx3_test_grid_light(&process,f->grid[0].bytes,f->grid[0].size,
   f->grid[20].bytes,f->grid[20].size,f->grid[21].bytes,f->grid[21].size);
  if(error){fail(f,"actual BAM light/query ownership",error);goto out;}
  puts("GRID_LIGHT_PASS real_excluded_and_point_lights duplicate_use cached_query_coefficients_retained removal_rebuild_radius_clamp_reload");
  error=ssx3_test_grid_property(&process,f->grid[0].bytes,f->grid[0].size,
   f->grid[23].bytes,f->grid[23].size,
   f->grid[24].bytes,f->grid[24].size,
   f->grid[25].bytes,f->grid[25].size,
   f->grid[26].bytes,f->grid[26].size,
   f->grid[27].bytes,f->grid[27].size,
   f->grid[28].bytes,f->grid[28].size,
   f->grid[29].bytes,f->grid[29].size,
   f->grid[30].bytes,f->grid[30].size,
   f->grid[31].bytes,f->grid[31].size);
  if(error){fail(f,"actual property/object/query ownership",error);goto out;}
  error=ssx3_test_grid_stream(&process,files,scheduler,f->grid[2].bytes,f->grid[2].size,f->grid[32].bytes,f->grid[32].size,&game_process.course_progress,f->grid[33].bytes,f->grid[33].size,services,&process.renderer->commands,&game_process.game_mode.selection);
  if(error){fail(f,"actual BAM archive/STRM ownership",error);goto out;}
  puts("GRID_STREAM_PASS actual_BIGF_XDB_CBXS_CEND partial_record_pool_cancel embedded_stream_reuse shared_group3_all34_native_textures retired_provider");
 }
 /* A real backend refusal must retire queued CPU loans without rendering a
  * recovery frame. Do not manufacture a failed flag or GPU completion. */
 frontend.renderer=&process.renderer->renderer;
 error=ssx3_native_movie_create(&movie,scheduler,NULL,files,frontend.renderer,
  "data/movies/eabig.mad",NULL,0,0);
 if(error){fail(f,"fatal movie owner create",error);goto out;}
 error=ssx3_native_movie_draw(movie,&process.renderer->commands,&process.view,0);
 if(error){fail(f,"fatal movie command admission",error);goto out;}
 if(!process.renderer->commands.bank[0].used&&!process.renderer->commands.bank[1].used){
  fail(f,"fatal cleanup actual queued command",0);goto out;
 }
 uint32_t failed_frame=frontend.renderer->frame_number;
 const struct ssx3_vk_runtime_draw_request unsupported={.vertex_layout=(enum ssx3_vk_vertex_layout)~0u};
 const struct ssx3_graphics_material_inputs no_textures={0};
 if(ssx3_graphics_draw_begin_material(&graphics,&unsupported,&no_textures)||!graphics.failed){
  fail(f,"actual native backend refusal",0);goto out;
 }
 do {error=ssx3_renderer_process_quiesce_failure(&process);}while(error==EAGAIN);
 if(error||!process.renderer->fatal_quiesced||!graphics.failed||
    frontend.renderer->frame_number!=failed_frame||
    process.renderer->commands.bank[0].used||process.renderer->commands.bank[1].used||
    process.renderer->commands.bank[0].root||process.renderer->commands.bank[1].root){
  fail(f,"fatal quiescence without recovery frame",error);goto out;
 }
 if(!ssx3_native_movie_close(&movie,&error)){
  fail(f,"fatal movie real owner retirement",error);goto out;
 }
 if(frontend.renderer->frame_number!=failed_frame||!graphics.failed){
  fail(f,"fatal close preserves failure and frame count",0);goto out;
 }
 out:
 {
  int retired=0,cleanup=retire_lifecycle_states(f,&frontend,game_engine.graphics!=NULL,&retired);
  if(!retired){fail(f,"native state cleanup retained",f->state_retirement_error?f->state_retirement_error:cleanup);_Exit(1);}
  if(cleanup)fail(f,"native state consumed cleanup",cleanup);
 }
 if(game_engine.input&&game_engine.graphics){
  int cleanup=retire_gameplay_input(f,&frontend);
  if(cleanup)fail(f,"native input cleanup",cleanup);
  if(game_engine.input)_Exit(1);
 }
 if(frontend.save_context||(frontend.save_manager&&frontend.save_manager->context)){fail(f,"save context cleanup retained",EBUSY);_Exit(1);}
 if(frontend.save_device&&ssx3_native_save_device_busy(frontend.save_device)){
  int accepted=0;error=ssx3_native_save_device_cancel(frontend.save_device,&accepted);
  if(error){fail(f,"save I/O cleanup retained",error);_Exit(1);}
 }
 if(!ssx3_autoload_process_close(&frontend,&error)){fail(f,"save process cleanup retained",error?error:EBUSY);_Exit(1);}
 if(frontend.save_close_error)fail(f,"save process consumed cleanup",frontend.save_close_error);
 /* Keep the task stack, renderer, services and file channel alive until the
  * actual worker and outstanding Source loans have stopped. */
 if(execution){
  int closed=ssx3_native_execution_manager_close(&execution,&error);
  if(!execution)game_engine.loop.execution=NULL;
  if(!closed){fail(f,"execution cleanup",error);if(execution)_Exit(1);}
 }
 if(frontend.fonts&&!ssx3_native_process_fonts_close(&frontend,&error)){
  fail(f,"font cleanup",error);_Exit(1);
 }
 if(replay_lock_live){error=pthread_mutex_destroy(&replay_lock);
  if(error){fail(f,"replay mutex cleanup",error);_Exit(1);}}
 if(movie&&!ssx3_native_movie_close(&movie,&error)){
  fail(f,"movie cleanup",error);_Exit(1);
 }
 if(process.world || process.renderer || process.console_started){
  error=ssx3_renderer_process_close(&process); if(error){fail(f,"renderer cleanup",error);_Exit(1);}
 }
 if(producer && !ssx3_graphics_retry_cleanup(&graphics)){fail(f,"graphics cleanup",0);_Exit(1);}
 if(producer&&device_attempted&&!atomic_load(&f->failed)&&!ssx3_test_loader30_backend_verified()){
  ssx3_native_graphics_outcome earlier=graphics.first_failure;
  struct ssx3_vk_error earlier_image=graphics.first_image_failure;
  /* MAIN stops its real display work first, then closes this actual present
   * ticket while Source waits on the corresponding operation. */
  atomic_store(&f->close_probe,1);
  while(atomic_load(&f->close_probe)==1){if(!ssx3_native_file_pump_actor(files,&error)){fail(f,"close probe actor pump",error);_Exit(1);}}
  receipt=(ssx3_native_graphics_receipt){0};
  ssx3_native_graphics_outcome close=settle(producer,ssx3_startup_native_graphics_present(producer,0,&receipt),&receipt);
  if(close.code!=SSX3_NATIVE_GRAPHICS_HOST_CLOSED||close.native_error!=ECANCELED||ssx3_startup_native_graphics_operation_pending(producer)){
   fail(f,"actual close-cancelled present",close.code);_Exit(1);
  }
  if(!graphics.failed||memcmp(&earlier,&graphics.first_failure,sizeof earlier)||
     memcmp(&earlier_image,&graphics.first_image_failure,sizeof earlier_image)){
   fail(f,"independent graphics failure was lost",0);_Exit(1);
  }
 }
 if(producer && device_attempted){
  receipt=(ssx3_native_graphics_receipt){0};
  ssx3_native_graphics_outcome o=settle(producer,ssx3_startup_native_graphics_device_destroy(producer,&receipt),&receipt);
  if(o.code){fail(f,"device destroy",o.code);_Exit(1);}
 }
 if(producer){ssx3_native_graphics_outcome o=ssx3_startup_native_graphics_producer_close(&producer);
  if(o.code){fail(f,"producer close",o.code);_Exit(1);}}
 if(services && !ssx3_game_services_close(&services,&error)){fail(f,"services close",error);_Exit(1);}
 /*The connected Player result fixture may have opened the actual mode
  *manager. Retire it after its service borrower, before process unpublish. */
 if(game_process.game_mode.manager||game_process.game_mode.partial){
  error=ssx3_native_game_process_close_game_modes(&game_process);
  if(error){fail(f,"GameMode close after service retirement",error);_Exit(1);}
 }
 if(game_process.system_manager_borrowers||game_process.game_mode.service_borrowers){
  fail(f,"service owner borrow cleanup",0);_Exit(1);
 }
 if(game_process.published){
  error=ssx3_native_game_process_close_system(&game_process);
  if(error){fail(f,"system manager close",error);_Exit(1);}
  error=ssx3_native_game_process_context_unpublish(&game_process);
  if(error){fail(f,"process owner unpublish",error);_Exit(1);}
 }
 if(startup.constructed){
  error=ssx3_native_process_startup_close(&startup);
  if(error){fail(f,"process startup storage close",error);_Exit(1);}
 }
 if(game_process.bound){
  error=ssx3_native_game_process_context_release(&game_process);
  if(error){fail(f,"process owner release",error);_Exit(1);}
 }
 if(process_services){
  int clock_retired=0;
  if(ssx3_native_process_services_files(process_services)&&
     !ssx3_native_process_services_files_close(process_services,&file_result)){
   fail(f,"process services file close",file_result.native_error);_Exit(1);
  }
  if(!atomic_load(&f->failed)){
   if(!ssx3_process_callbacks_register(callbacks,retained_callback,NULL,UINT32_MAX,0)){
    fail(f,"retained callback registration",0);_Exit(1);
   }
   if(ssx3_native_process_services_clock_close(process_services,&error,&clock_retired)||error!=EBUSY||clock_retired){
    fail(f,"callback retains real process clock owner",error);_Exit(1);
   }
   ssx3_process_callbacks_remove(callbacks,retained_callback,NULL);
  }
  if(!ssx3_native_process_services_clock_close(process_services,&error,&clock_retired)||!clock_retired){
   fail(f,"process services clock close",error);_Exit(1);
  }
  if(!ssx3_native_process_services_actor_close(&process_services,&error)){
   fail(f,"process services actor close",error);_Exit(1);
  }
 }

 /* Never free the data or XISO backing while a real owner still borrows it. */
 if(!services)free(data);
 frontend.save_dir_fd=SSX3_HOST_CLOSED;frontend.save_signature_key=NULL;frontend.save_signature_key_bytes=0;
 ssx3_native_save_signing_key_close(&signing);
 atomic_store_explicit(&f->done,1,memory_order_release);return NULL;
}
static void *read_file(const char *path,size_t *bytes)
{
 void *data=NULL;int e=ssx3_test_input_file(path,1,SIZE_MAX,&data,bytes);
 if(e)errno=e;
 return data;
}
static int read_save_key(const char *path,unsigned char **out,size_t *bytes)
{
 void *data=NULL;int e=ssx3_test_input_file(path,16,16,&data,bytes);
 if(!e)*out=data;
 return e;
}
struct close_ack_fixture {
 ssx3_startup_native_graphics *core;
 atomic_int done;
 ssx3_native_graphics_receipt receipt;
 int error;
};
static void *close_ack_source(void *arg)
{
 struct close_ack_fixture *f=arg;ssx3_startup_native_graphics_producer *p=NULL;
 ssx3_native_graphics_receipt receipt={0};ssx3_native_graphics_outcome o;
 if(!ssx3_native_numeric_thread_init()){f->error=EIO;goto done;}
 o=ssx3_startup_native_graphics_producer_open(f->core,&p);if(o.code){f->error=o.code;goto done;}
 const struct ssx3_host_graphics_configuration config={640,480,VK_FORMAT_R8G8B8A8_UNORM,
  VK_FORMAT_D32_SFLOAT_S8_UINT,VK_SAMPLE_COUNT_1_BIT};
 o=settle(p,ssx3_startup_native_graphics_device_create(p,&config,&receipt),&receipt);
 if(o.code||!receipt.complete){f->error=o.code?o.code:EIO;fprintf(stderr,"close ACK fixture failure at line %d: code=%d native=%d\n",__LINE__,(int)o.code,o.native_error);_Exit(1);}
 ssx3_native_graphics_clear clear={.aspects=SSX3_CLEAR_COLOR|SSX3_CLEAR_DEPTH|SSX3_CLEAR_STENCIL,.rgba={40,80,120,255},.depth=1};receipt=(ssx3_native_graphics_receipt){0};
 o=settle(p,ssx3_startup_native_graphics_clear(p,&clear,&receipt),&receipt);
 if(o.code||!receipt.complete){f->error=o.code?o.code:EIO;fprintf(stderr,"close ACK fixture failure at line %d: code=%d native=%d\n",__LINE__,(int)o.code,o.native_error);_Exit(1);}
 receipt=(ssx3_native_graphics_receipt){0};
 o=settle(p,ssx3_startup_native_graphics_present(p,0,&receipt),&receipt);
 if(o.code||!receipt.complete||!receipt.present_acknowledged){f->error=o.code?o.code:EIO;fprintf(stderr,"close ACK fixture failure at line %d: code=%d native=%d\n",__LINE__,(int)o.code,o.native_error);_Exit(1);}
 f->receipt=receipt;receipt=(ssx3_native_graphics_receipt){0};
 o=settle(p,ssx3_startup_native_graphics_device_destroy(p,&receipt),&receipt);
 if(o.code){f->error=o.code;fprintf(stderr,"close ACK fixture failure at line %d: code=%d native=%d\n",__LINE__,(int)o.code,o.native_error);_Exit(1);}
 o=ssx3_startup_native_graphics_producer_close(&p);if(o.code){f->error=o.code;fprintf(stderr,"close ACK fixture failure at line %d: code=%d native=%d\n",__LINE__,(int)o.code,o.native_error);_Exit(1);}
done:
 atomic_store_explicit(&f->done,1,memory_order_release);return NULL;
}
static int check_close_after_present(const ssx3_native_graphics_options *options)
{
 struct close_ack_fixture f={0};ssx3_native_graphics_outcome o=ssx3_startup_native_graphics_create_runtime(&f.core,options);
 if(o.code)return o.code;o=ssx3_startup_native_graphics_cooperative_close(f.core);if(o.code)return o.code;
 pthread_t thread;int error=pthread_create(&thread,NULL,close_ack_source,&f);if(error)return error;
 ssx3_native_window_receipt expected={0};unsigned presented=0,closed=0,acked=0;
 while(!atomic_load_explicit(&f.done,memory_order_acquire)){
  ssx3_native_graphics_progress progress={0};o=ssx3_startup_native_graphics_pump(f.core,&progress);
  if(o.code&&o.code!=SSX3_NATIVE_GRAPHICS_BUSY){fprintf(stderr,"close ACK fixture failure at line %d: code=%d native=%d\n",__LINE__,(int)o.code,o.native_error);_Exit(1);}
  if(progress.present_ready&&!presented){
   o=ssx3_startup_native_graphics_present_before_ack(f.core,&progress.present_ticket);
   if(o.code==SSX3_NATIVE_GRAPHICS_BUSY||o.code==SSX3_NATIVE_GRAPHICS_TIMEOUT)continue;if(o.code){fprintf(stderr,"close ACK fixture failure at line %d: code=%d native=%d\n",__LINE__,(int)o.code,o.native_error);_Exit(1);}
   ssx3_native_window_view view={0};
   do{o=ssx3_startup_native_graphics_present_retain(f.core,&progress.present_ticket,&view);}
   while(o.code==SSX3_NATIVE_GRAPHICS_BUSY||o.code==SSX3_NATIVE_GRAPHICS_TIMEOUT);
   if(o.code||!view.receipt){fprintf(stderr,"close ACK fixture failure at line %d: code=%d native=%d\n",__LINE__,(int)o.code,o.native_error);_Exit(1);}expected=*view.receipt;
   o=ssx3_startup_native_graphics_present_release(f.core,&view);if(o.code){fprintf(stderr,"close ACK fixture failure at line %d: code=%d native=%d\n",__LINE__,(int)o.code,o.native_error);_Exit(1);}
   ssx3_native_graphics_state state={0};o=ssx3_startup_native_graphics_get_state(f.core,&state);if(o.code||!state.native.window.frame.pending_ack){fprintf(stderr,"close ACK fixture failure at line %d: code=%d native=%d\n",__LINE__,(int)o.code,o.native_error);_Exit(1);}
   SDL_Event event={0};event.type=SDL_WINDOWEVENT;event.window.type=SDL_WINDOWEVENT;
   event.window.windowID=state.native.window.frame.window_id;event.window.event=SDL_WINDOWEVENT_CLOSE;
   if(SDL_PushEvent(&event)!=1){fprintf(stderr,"close ACK fixture failure at line %d: code=%d native=%d\n",__LINE__,(int)o.code,o.native_error);_Exit(1);}presented=1;
  }else if(progress.present_ready&&presented&&!acked&&progress.native.close_observed){
   closed=1;o=ssx3_startup_native_graphics_cancel_present_on_close(f.core,&progress.present_ticket);
   if(!o.code)acked=1;else if(o.code!=SSX3_NATIVE_GRAPHICS_BUSY){fprintf(stderr,"close ACK fixture failure at line %d: code=%d native=%d\n",__LINE__,(int)o.code,o.native_error);_Exit(1);}
  }
  struct timespec pause={0,1000000};nanosleep(&pause,NULL);
 }
 pthread_join(thread,NULL);
 if(f.error||!closed||!acked||memcmp(&expected,&f.receipt.present,sizeof expected)){fprintf(stderr,"close ACK fixture failure at line %d: code=%d native=%d\n",__LINE__,(int)o.code,o.native_error);_Exit(1);}
 o=ssx3_startup_native_graphics_stop(f.core,SSX3_GRAPHICS_STOP_DRAIN);if(o.code){fprintf(stderr,"close ACK fixture failure at line %d: code=%d native=%d\n",__LINE__,(int)o.code,o.native_error);_Exit(1);}
 for(;;){o=ssx3_startup_native_graphics_destroy(&f.core);if(!o.code)break;if(o.code!=SSX3_NATIVE_GRAPHICS_BUSY){fprintf(stderr,"close ACK fixture failure at line %d: code=%d native=%d\n",__LINE__,(int)o.code,o.native_error);_Exit(1);}
  ssx3_native_graphics_progress progress={0};o=ssx3_startup_native_graphics_pump(f.core,&progress);if(o.code&&o.code!=SSX3_NATIVE_GRAPHICS_BUSY){fprintf(stderr,"close ACK fixture failure at line %d: code=%d native=%d\n",__LINE__,(int)o.code,o.native_error);_Exit(1);}}
 return 0;
}
#include "../fixtures/renderer-version-fixture.inc"
#include "../fixtures/fixed-clock-fixture.inc"
#include "../fixtures/input-timeline-fixture.inc"
#include "../fixtures/decoded-input-fixture.inc"
int ssx3_test_player_input_codec(void);
int ssx3_test_pose_snapshot(void);
int ssx3_test_morph_snapshot(void);
int ssx3_test_contact_order(void);
int ssx3_test_fresh_query(void);
int ssx3_test_player_step_time(void);
int ssx3_test_player_board_time(void);
int ssx3_test_player_animation_timing(void);
int ssx3_test_player_boost_time(void);
int ssx3_test_player_wall_time(void);
int ssx3_test_player_decay_time(void);
int ssx3_test_control_snapshot(void);
int ssx3_test_snapshot_input_packets(void);
int ssx3_test_input_delivery(void);
int ssx3_test_replay_input_origin(void);
int ssx3_test_world_step_time(void);
int ssx3_test_computer_intent(void);
int ssx3_test_causal_baseline(void);
int ssx3_test_causal_owner_retirement(void);
int ssx3_test_basic_motion_receipt(void);
int ssx3_test_menu_physics_pose(void);
int ssx3_test_input_notifications(void);
int ssx3_test_air_controls(const char *,unsigned);
int ssx3_test_physics_epoch(void);
int ssx3_test_video_preferences(void);
int ssx3_test_player_pose_rejoin(void);
static void check_player_step_cancellation(void)
{
 struct ssx3_native_gameplay_state game={0};struct ssx3_player_manager manager={0};
 assert(ssx3_native_gameplay_owner_construct(&game)==0);
 assert(ssx3_player_manager_construct(&manager,&game)==0);
 for(unsigned i=0;i<2;i++){
  struct ssx3_sound_cancel_outcome out={0};
  assert(ssx3_player_manager_state3_through_pose_abort_continue(&manager,&out)==0);
  assert(out.completed&&!out.operation_error&&!out.cleanup_error);
  assert(!ssx3_player_manager_cancellation_busy(&manager));
 }
 assert(ssx3_player_manager_close(&manager)==0);
 assert(ssx3_native_gameplay_owner_close(&game)==0);
 fprintf(stderr,"NATIVE_PLAYER_STEP_PASS no_step_cancel_repeat_retirement\n");
}
static int storage_device(const char *path)
{
 struct ssx3_installation media={0};
 struct ssx3_native_process_services *process=NULL;
 struct ssx3_native_file_result result={0};
 struct timespec before,after;
 int error=ssx3_test_cpu_time(&before),e=0,retired=0;
 if(error)return error;
 error=ssx3_installation_open(&media,path,1);if(error)return error;
 if(!ssx3_native_process_services_actor_open(&process,&e)||
    !ssx3_native_process_services_clock_open(process,&e))error=e?e:EIO;
 if(!error&&!ssx3_native_process_services_files_open(process,media.fs,&result))
  error=result.native_error?result.native_error:EIO;
 if(!error)error=ssx3_test_save_device(ssx3_native_process_services_files(process));
 if(process){
  if(ssx3_native_process_services_files(process)&&!ssx3_native_process_services_files_close(process,&result)){
   if(!error)error=result.native_error?result.native_error:EIO;
   if(ssx3_native_process_services_files(process))return error;
  }
  if(!ssx3_native_process_services_clock_close(process,&e,&retired)&&!error)error=e?e:EIO;
  if(!retired)return error?error:EBUSY;
  if(!ssx3_native_process_services_actor_close(&process,&e)&&!error)error=e?e:EIO;
 }
 e=ssx3_installation_close(&media);if(error||e)return error?error:e;
 e=ssx3_test_cpu_time(&after);if(e)return e;
 double elapsed=(after.tv_sec-before.tv_sec)*1000.0+(after.tv_nsec-before.tv_nsec)/1000000.0;
 if(elapsed<0)return ERANGE;
 fprintf(stderr,"NATIVE_STORAGE_DEVICE_PASS thread_cpu_ms=%.3f\n",elapsed);
 return 0;
}
#ifdef _WIN32
static int lifecycle_main(int,char **);
int ssx3_host_main(int argc,char **argv)
{
 int error=ssx3_test_paths_open();if(error)return 1;
 int result=lifecycle_main(argc,argv);
 ssx3_test_paths_close();return result;
}
static int lifecycle_main(int argc,char **argv)
#else
int main(int argc,char **argv)
#endif
{
 if(!ssx3_host_register_main_thread())return 1;
 if(argc==3&&!strcmp(argv[1],"--storage-device-only")){
  if(!ssx3_native_numeric_thread_init())return 1;
  int e=storage_device(argv[2]);if(e)fprintf(stderr,"NATIVE_STORAGE_DEVICE_FAILURE error=%d\n",e);
  return e?1:0;
 }
 if(argc==3&&!strcmp(argv[1],"--local-storage-only")){
  int e=ssx3_test_local_storage(argv[2]);if(e){fprintf(stderr,"NATIVE_LOCAL_STORAGE_FAILURE line=%d\n",e);return 1;}
  fprintf(stderr,"NATIVE_LOCAL_STORAGE_PASS integrity overwrite backup cancellation recovery replay\n");return 0;
 }
#ifdef _WIN32
 if(argc==3&&!strcmp(argv[1],"--video-preferences-only")){
  struct ssx3_host_install host={0};
  int e=ssx3_test_portable(&host,argv[2]);
  if(!e){e=ssx3_test_video_preferences();int c=ssx3_host_install_close(&host);if(!e)e=c;}
#else
 if(argc==2&&!strcmp(argv[1],"--video-preferences-only")){
  int e=ssx3_test_video_preferences();
#endif
  if(e){fprintf(stderr,"NATIVE_VIDEO_PREFERENCES_FAILURE line=%d\n",e);return 1;}
  fprintf(stderr,"NATIVE_VIDEO_PREFERENCES_PASS migration_roundtrip_rates_layout_and_pointer_mapping\n");return 0;
 }
 if(argc==3&&!strcmp(argv[1],"--replay-storage-only")){
  int e=ssx3_test_replay_storage(argv[2]);if(e){fprintf(stderr,"NATIVE_REPLAY_STORAGE_FAILURE line=%d\n",e);return 1;}
  fprintf(stderr,"NATIVE_REPLAY_STORAGE_PASS tiers_header_checksum_signed_device_ranges_and_retirement\n");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--pause-input-only")){
  if(!ssx3_native_numeric_thread_init())return 1;
  check_pause_boundaries();check_decoded_seed();check_paused_input_seed();
  if(!ssx3_test_causal_owner_retirement()){fprintf(stderr,"NATIVE_CAUSAL_OWNER_RETIREMENT_FAILURE\n");return 1;}
  fprintf(stderr,"NATIVE_PAUSE_INPUT_PASS declared_boundaries_debt_seed_edges_and_empty_owner_retirement\n");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--scheduler-input-only")){
  if(!ssx3_native_numeric_thread_init())return 1;
  check_replay_row_identity();check_decoded_seed();
  if(!ssx3_test_causal_owner_retirement()){fprintf(stderr,"NATIVE_CAUSAL_OWNER_RETIREMENT_FAILURE\n");return 1;}
  fprintf(stderr,"NATIVE_SCHEDULER_INPUT_PASS declared_row_seed_history_and_empty_owner_retirement\n");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--world-deadline-only")){
  if(!ssx3_native_numeric_thread_init())return 1;
  if(!ssx3_test_basic_motion_receipt()){fprintf(stderr,"NATIVE_BASIC_MOTION_RECEIPT_FAILURE\n");return 1;}
  check_execution_wait_until();
  fprintf(stderr,"NATIVE_WORLD_DEADLINE_PASS declared_motion_ranges_and_real_cpu_wait_owners\n");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--ai-world-causal-only")){
  if(!ssx3_native_numeric_thread_init())return 1;
  if(!ssx3_test_computer_intent()){fprintf(stderr,"NATIVE_COMPUTER_INTENT_FAILURE\n");return 1;}
  if(!ssx3_test_causal_baseline()){fprintf(stderr,"NATIVE_CAUSAL_BASELINE_FAILURE\n");return 1;}
  if(!ssx3_test_basic_motion_receipt()){fprintf(stderr,"NATIVE_BASIC_MOTION_RECEIPT_FAILURE\n");return 1;}
  if(!ssx3_test_causal_owner_retirement()){fprintf(stderr,"NATIVE_CAUSAL_OWNER_RETIREMENT_FAILURE\n");return 1;}
  fprintf(stderr,"NATIVE_AI_WORLD_CAUSAL_PASS declared_intent_schemas_baseline_deadlines_motion_ranges_and_empty_retirement\n");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--world-step-time-only")){
  if(!ssx3_native_numeric_thread_init())return 1;
  if(!ssx3_test_world_step_time()){fprintf(stderr,"NATIVE_WORLD_STEP_TIME_FAILURE\n");return 1;}
  fprintf(stderr,"NATIVE_WORLD_STEP_TIME_PASS declared_force_impulse_and_native_clamp_units\n");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--input-delivery-only")){
  if(!ssx3_native_numeric_thread_init())return 1;
  if(!ssx3_test_input_delivery()){fprintf(stderr,"NATIVE_INPUT_DELIVERY_FAILURE\n");return 1;}
  if(!ssx3_test_replay_input_origin()){fprintf(stderr,"NATIVE_REPLAY_INPUT_ORIGIN_FAILURE\n");return 1;}
  fprintf(stderr,"NATIVE_INPUT_DELIVERY_PASS declared_source_edges_held_ports_replay_and_retirement\n");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--input-queue-only")){
  if(!ssx3_test_input_notifications()){fprintf(stderr,"NATIVE_INPUT_QUEUE_FAILURE\n");return 1;}
  fprintf(stderr,"NATIVE_INPUT_QUEUE_PASS sustained_device_reports_full_queue_retry_and_preserved_events\n");return 0;
 }
 if(argc==4&&!strcmp(argv[1],"--air-controls-only")){
  if(!ssx3_native_numeric_thread_init())return 1;
  for(unsigned pro=0;pro<2;pro++)if(!ssx3_test_air_controls(argv[2+pro],pro)){
   fprintf(stderr,"NATIVE_AIR_CONTROLS_FAILURE pro=%u\n",pro);return 1;
  }
  fprintf(stderr,"NATIVE_AIR_CONTROLS_PASS ground_boost_attack_takeoff_15_grabs_tweak_both_presets\n");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--physics-pose-only")){
  if(!ssx3_native_numeric_thread_init())return 1;
  if(!ssx3_test_physics_epoch()){fprintf(stderr,"NATIVE_PHYSICS_EPOCH_FAILURE\n");return 1;}
  if(!ssx3_test_menu_physics_pose()){fprintf(stderr,"NATIVE_PHYSICS_POSE_FAILURE\n");return 1;}
  if(!ssx3_test_player_pose_rejoin()){fprintf(stderr,"NATIVE_PLAYER_POSE_REJOIN_FAILURE\n");return 1;}
  check_player_step_cancellation();
  fprintf(stderr,"NATIVE_PHYSICS_POSE_PASS declared_completed_history_sampling_and_empty_owner_retirement\n");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--control-snapshot-only")){
  if(!ssx3_native_numeric_thread_init())return 1;
  if(!ssx3_test_control_snapshot()){fprintf(stderr,"NATIVE_CONTROL_SNAPSHOT_FAILURE\n");return 1;}
  if(!ssx3_test_snapshot_input_packets()){fprintf(stderr,"NATIVE_SNAPSHOT_INPUT_PACKET_FAILURE\n");return 1;}
  int e=ssx3_test_player_input_codec();if(e){fprintf(stderr,"NATIVE_INPUT_CODEC_FAILURE error=%d\n",e);return 1;}
  check_player_step_cancellation();
  fprintf(stderr,"NATIVE_CONTROL_SNAPSHOT_PASS declared_controls_lifetime_consumer_partial_and_packet_reference\n");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--player-control-time-only")){
  if(!ssx3_native_numeric_thread_init())return 1;
  if(!ssx3_test_player_boost_time()){fprintf(stderr,"NATIVE_PLAYER_BOOST_TIME_FAILURE\n");return 1;}
  if(!ssx3_test_player_wall_time()){fprintf(stderr,"NATIVE_PLAYER_WALL_TIME_FAILURE\n");return 1;}
  if(!ssx3_test_player_decay_time()){fprintf(stderr,"NATIVE_PLAYER_DECAY_TIME_FAILURE\n");return 1;}
  fprintf(stderr,"NATIVE_PLAYER_CONTROL_TIME_PASS numeric_60_90_boost_wall_and_decay_units\n");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--player-step-time-only")){
  if(!ssx3_native_numeric_thread_init())return 1;
  if(!ssx3_test_player_step_time()){fprintf(stderr,"NATIVE_PLAYER_STEP_TIME_FAILURE\n");return 1;}
  if(!ssx3_test_player_board_time()){fprintf(stderr,"NATIVE_PLAYER_BOARD_TIME_FAILURE\n");return 1;}
  if(!ssx3_test_player_animation_timing()){fprintf(stderr,"NATIVE_PLAYER_ANIMATION_TIME_FAILURE\n");return 1;}
  fprintf(stderr,"NATIVE_PLAYER_STEP_TIME_PASS numeric_60_90_board_animation_and_time_owner_retirement\n");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--step-order-morph-only")){
  if(!ssx3_native_numeric_thread_init())return 1;
  if(!ssx3_test_contact_order()){fprintf(stderr,"NATIVE_CONTACT_ORDER_FAILURE\n");return 1;}
  if(!ssx3_test_fresh_query()){fprintf(stderr,"NATIVE_FRESH_QUERY_FAILURE\n");return 1;}
  if(!ssx3_test_morph_snapshot()){fprintf(stderr,"NATIVE_MORPH_SNAPSHOT_FAILURE\n");return 1;}
  fprintf(stderr,"NATIVE_STEP_ORDER_MORPH_PASS declared_order_receipts_empty_query_and_numeric_morph_lifetime\n");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--decoded-input-pose-only")){
  if(!ssx3_native_numeric_thread_init())return 1;
  check_decoded_input();
  int e=ssx3_test_player_input_codec();if(e){fprintf(stderr,"NATIVE_INPUT_CODEC_FAILURE error=%d\n",e);return 1;}
  if(!ssx3_test_pose_snapshot()){fprintf(stderr,"NATIVE_POSE_SNAPSHOT_FAILURE\n");return 1;}
  fprintf(stderr,"NATIVE_DECODED_INPUT_POSE_PASS original_packet_reference_and_numeric_pose_lifetime\n");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--input-timeline-only")){
  check_input_timeline();return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--fixed-clock-only")){
  check_fixed_clock();return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--audio-ownership-only")){
  if(!ssx3_native_numeric_thread_init())return 1;
  int line=ssx3_test_audio_ownership();if(line){fprintf(stderr,"NATIVE_AUDIO_OWNERSHIP_FAILURE line=%d\n",line);return 1;}
  fprintf(stderr,"NATIVE_AUDIO_OWNERSHIP_PASS world_buffer_failure_reuse_and_speech_mapping\n");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--player-step-ownership-only")){
  check_player_step_cancellation();return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--render-versions-only")){
  check_render_versions();fprintf(stderr,"NATIVE_RENDER_VERSIONS_PASS offscreen_queries_prefix_replay_retirement\n");return 0;
 }
 const char *bam_path=NULL,*save_path=NULL,*platform_path=NULL,*signature_path=NULL;int invalid=argc<4;
 for(int i=4;i<argc&&!invalid;i++){
  const char **option=NULL;
  if(!strcmp(argv[i],"--save-dir"))option=&save_path;
  else if(!strcmp(argv[i],"--save-platform-key"))option=&platform_path;
  else if(!strcmp(argv[i],"--save-signature-key"))option=&signature_path;
  else if(argv[i][0]=='-'||bam_path){invalid=1;break;}
  else {bam_path=argv[i];continue;}
  if(*option||i+1>=argc||!*argv[i+1]||!strncmp(argv[i+1],"--",2)){invalid=1;break;}
  *option=argv[++i];
 }
 if((platform_path||signature_path)&&!save_path)invalid=1;
 if(invalid){fprintf(stderr,"usage: %s game.xiso default.xbe settings.bin [BAM_record_directory] [--save-dir DIR] [--save-platform-key FILE] [--save-signature-key FILE]\n",argv[0]);return 2;}
 fixture_phase("start");
 check_render_versions();
 struct fixture f={.settings_path=argv[3],.save_fd=SSX3_HOST_CLOSED}; ssx3_startup_file *volume=NULL; ssx3_image_fs *fs=NULL;
  /*BAM fixtures are read-only inputs, never an implicit image-output path. */
  f.model_capture_folder=ssx3_test_path("SSX3_NATIVE_TEST_CAPTURE_DIR");
 atomic_init(&f.model_capture_request,0);atomic_init(&f.model_capture_seen,0);
 ssx3_media_handle image=SSX3_MEDIA_INVALID;struct ssx3_media_identity identity;
 int input_error=ssx3_media_open(argv[1],&image);
 if(!input_error)input_error=ssx3_media_identity(image,&identity);
 if(input_error||!identity.bytes){
  if(image!=SSX3_MEDIA_INVALID)ssx3_media_close(image);
  fprintf(stderr,"XISO input error=%d\n",input_error?input_error:EINVAL);return 2;
 }
 ssx3_startup_file_prepared prep={.version=SSX3_STARTUP_FILE_XP18_V1,
  .readonly_image_fd=image,.image_bytes=identity.bytes};
 ssx3_startup_file_outcome fo=ssx3_startup_file_init_runtime(&volume,&prep);
 input_error=ssx3_media_close(image);
 if(fo.code||input_error){
  if(volume)ssx3_startup_file_destroy(&volume);
  fprintf(stderr,"volume init: %d/%d\n",fo.code,fo.native_error?fo.native_error:input_error);return 2;
 }
 ssx3_image_fs_outcome io=ssx3_image_fs_init_runtime(&fs,volume);
 if(io.code){fprintf(stderr,"XISO filesystem: %d/%d\n",io.code,io.native_error);goto cleanup;}
 f.fs=fs;f.xbe=read_file(argv[2],&f.xbe_bytes);
 if(!f.xbe){perror("XBE");goto cleanup;}
 if(bam_path){
  static const char *names[]={"bam.xdb","bam-group2-record1204-kind15.bin",
   "bam-group2-record802-kind1.bin","bam-group2-record2-kind26.bin",
   "bam-group0-record13-kind9.bin","bam-group3-record13-kind9.bin",
   "bam-group2-record3-kind23.bin","bam-group2-record0-kind24.bin",
   "bam-group2-record70-kind2.bin","bam-group2-record49-kind0.bin",
   "bam-group2-record4-kind23.bin","bam-group3-record20-kind9.bin",
   "bam-group1-record62-kind10.bin","bam-group2-record214-kind2.bin",
   "bam-group2-record236-kind3.bin","bam-group2-record53-kind0.bin",
   "bam-group1-record38-kind9.bin","bam-group2-record1093-kind8.bin",
   "bam-group2-record1122-kind12.bin","bam-group2-record1211-kind16.bin",
   "bam-group2-record62-kind6.bin","bam-group2-record64-kind6.bin",
   "bam-group2-record1128-kind12.bin",
   "bam-group2-record1203-kind13.bin",
   "bam-group2-record767-kind3.bin",
   "bam-group2-record195-kind2.bin",
   "bam-group2-record36-kind0.bin",
   "bam-group2-record37-kind0.bin",
   "bam-group2-record730-kind3.bin",
   "bam-group2-record73-kind2.bin",
   "bam-group2-record51-kind0.bin",
   "bam-group2-record52-kind0.bin","bam-group2-record1125-kind12.bin",
   "bam-group22-record6017-kind21.bin"};
  for(unsigned i=0;i<34;i++){
   char path[4096];int n=snprintf(path,sizeof path,"%s/%s",bam_path,names[i]);
   if(n<0||(size_t)n>=sizeof path){fail(&f,"BAM fixture path",ENAMETOOLONG);goto cleanup;}
   f.grid[i].bytes=read_file(path,&f.grid[i].size);
   if(!f.grid[i].bytes){fail(&f,"BAM fixture input",(int)i);goto cleanup;}
  }
 }

 if(save_path){int e=ssx3_test_open_root(save_path,&f.save_fd);
  if(e){fail(&f,"save directory input",e);goto cleanup;}
 }
 if(platform_path){int key_error=read_save_key(platform_path,&f.save_platform_key,&f.save_platform_key_bytes);if(key_error){fail(&f,"save platform input",key_error);goto cleanup;}}
 if(signature_path){int key_error=read_save_key(signature_path,&f.save_key,&f.save_key_bytes);if(key_error){fail(&f,"save signature input",key_error);goto cleanup;}}
 ssx3_native_graphics_options options={0};options.version=1;options.wait_ms=50;
 options.native.version=1;options.native.close_mode=SSX3_GRAPHICS_STOP_DRAIN;
 options.native.service.version=1;
 options.native.service.queue=(ssx3_graphics_jobs_limits){1,8,2,4,1228800,9830400};
 options.native.service.factory=(struct ssx3_host_graphics_options){1,SSX3_GPU_GL_AMD,1,1,3686400,4915200};
 ssx3_frame_clock_prepared pace={1,SSX3_FRAME_CLOCK_MONOTONIC_ABSOLUTE_V1,SSX3_FRAME_CLOCK_RATE,60,1};
 options.native.window=(struct ssx3_native_window_options){.version=1,
  .flags=SSX3_NATIVE_WINDOW_FIT_NEAREST_OPAQUE,.event_capacity=16,
  .width=640,.height=480,.maximum_readback_bytes=16u*1024u*1024u,.pacing=pace,
  .source_width=640,.source_height=480,.maximum_source_bytes=1228800,
  .maximum_staging_bytes=16u*1024u*1024u};
 ssx3_native_graphics_outcome o=ssx3_startup_native_graphics_create_runtime(&f.core,&options);
 if(o.code){fprintf(stderr,"graphics create: %d/%d\n",o.code,o.native_error);atomic_store(&f.failed,1);if(f.core)goto core_cleanup;goto cleanup;}
 o=ssx3_startup_native_graphics_cooperative_close(f.core);
 if(o.code){fail(&f,"cooperative close admission",o.code);goto core_cleanup;}
 o=ssx3_startup_native_graphics_display_enable(f.core);
 if(o.code){fail(&f,"MAIN display cadence admission",o.code);goto core_cleanup;}
 unsigned display_failed=0;
 ssx3_graphics_job_ticket capture_ticket={0};
 pthread_t thread; int e=pthread_create(&thread,NULL,source,&f);
 if(e){fprintf(stderr,"source thread: %d\n",e);atomic_store(&f.failed,1);goto core_cleanup;}
 while(!atomic_load_explicit(&f.done,memory_order_acquire)){
  uint64_t work_sequence=UINT64_MAX;
  o=ssx3_startup_native_graphics_work_sequence(f.core,&work_sequence);
  if(o.code)fail(&f,"MAIN work sequence",o.code);
  if(atomic_load(&f.close_probe)==1){
   o=ssx3_startup_native_graphics_display_stop(f.core);
   if(!o.code)atomic_store(&f.close_probe,2);
   else if(o.code!=SSX3_NATIVE_GRAPHICS_BUSY)fail(&f,"close probe display retirement",o.code);
  }
  if(display_failed)o=ssx3_startup_native_graphics_display_stop(f.core);
  else {unsigned owned=0;o=ssx3_startup_native_graphics_display_command_owned(f.core,&owned);
   if(!o.code&&owned)o=ssx3_startup_native_graphics_display_pump(f.core);}
  if(o.code&&o.code!=SSX3_NATIVE_GRAPHICS_BUSY){display_failed=1;fail(&f,"MAIN display cadence",o.code);}
  ssx3_native_graphics_progress progress={0};o=ssx3_startup_native_graphics_pump(f.core,&progress);
  hud47_physical_snapshot(f.core);
  hud47_fixture_port_snapshot(f.core);
  cue104_input_snapshot(f.core);
  if(o.code && o.code!=SSX3_NATIVE_GRAPHICS_BUSY){
   fprintf(stderr,"MAIN cause window=%u service=%u collect=%u step=%u event=%u size=%d,%d native=%d op=%s detail=%s\n",
    o.window.code,o.window.service.code,progress.native.collect,progress.native.step,
    progress.native.event.fact.kind,progress.native.event.fact.data1,progress.native.event.fact.data2,
    o.native_error,o.window_cause.inner.native_error.operation,o.window_cause.inner.native_error.detail);
   if(o.window.code==SSX3_NATIVE_GPU_WINDOW_INPUT)fprintf(stderr,"MAIN input cause host=%u map=%u rumble=%u absent=%u native=%d count=%u\n",
    (unsigned)o.window.input.host,(unsigned)o.window.input.map,(unsigned)o.window.input.rumble,
    (unsigned)o.window.input.absent_reason,o.window.input.native_error,o.window.input.sample_count);
   fail(&f,"MAIN pump",o.code);
  }
  if(progress.present_ready&&atomic_load(&f.close_probe)==2){
   ssx3_native_graphics_state state={0};o=ssx3_startup_native_graphics_get_state(f.core,&state);
   if(o.code)fail(&f,"close probe window owner",o.code);
   else {SDL_Event event={0};event.type=SDL_WINDOWEVENT;event.window.type=SDL_WINDOWEVENT;
    event.window.windowID=state.native.window.frame.window_id;event.window.event=SDL_WINDOWEVENT_CLOSE;
    if(SDL_PushEvent(&event)!=1)fail(&f,"close probe event",0);else atomic_store(&f.close_probe,3);}
  }else if(progress.present_ready&&atomic_load(&f.close_probe)==3){
   if(progress.native.close_observed){o=ssx3_startup_native_graphics_cancel_present_on_close(f.core,&progress.present_ticket);
    if(!o.code)atomic_store(&f.close_probe,4);else if(o.code!=SSX3_NATIVE_GRAPHICS_BUSY)fail(&f,"close probe ticket retirement",o.code);}
  }else if(progress.present_ready){o=ssx3_startup_native_graphics_present_completed_readback(f.core,&progress.present_ticket);
   if(o.code && o.code!=SSX3_NATIVE_GRAPHICS_BUSY)fail(&f,"MAIN present",o.code);
   if(!o.code)capture_ticket=progress.present_ticket;
   if(!o.code&&atomic_load(&f.capture_movie)){
    ssx3_native_window_view view={0};
    o=ssx3_startup_native_graphics_present_retain(f.core,&progress.present_ticket,&view);
    if(o.code)fail(&f,"MAIN movie readback retain",o.code);
    else {
     if(!view.receipt||view.receipt->source.kind!=SSX3_FRAME_PRESENT_JOB_IMAGE||
        view.receipt->pixel_oracle_checked)fail(&f,"MAIN normal frame did not use GPU image path",0);
     if(!view.pixel_defined||!view.rgba||view.bytes<4)fail(&f,"MAIN movie readback pixels",0);
     /* The first presentation precedes this bank's sort-32 draw. The second
      * is the one containing the selected decoded frame. */
     else if(atomic_load(&f.capture_movie)==2)check_packet_pixels(&f,&view,0);
     else if(atomic_load(&f.capture_movie)==1&&atomic_load(&f.capture_seen)==1)
      for(size_t i=0;i+3<view.bytes;i+=4)if(view.rgba[i]>32||view.rgba[i+1]>32||view.rgba[i+2]>32){atomic_store(&f.capture_nonblack,1);break;}
     o=ssx3_startup_native_graphics_present_release(f.core,&view);
     if(o.code)fail(&f,"MAIN movie readback release",o.code);
    }
    atomic_fetch_add(&f.capture_seen,1);
   }
   if(!o.code){int mode=atomic_exchange(&f.model_capture_request,0);
    if(mode){ssx3_native_window_view view={0};
     o=ssx3_startup_native_graphics_present_retain(f.core,&progress.present_ticket,&view);
     if(o.code)fail(&f,"MAIN model readback retain",o.code);
     else {check_model_pixels(&f,&view,mode);
      o=ssx3_startup_native_graphics_present_release(f.core,&view);
      if(o.code)fail(&f,"MAIN model readback release",o.code);
     }
     if(!o.code&&!atomic_load(&f.failed))atomic_store(&f.model_capture_seen,mode);
    }
   }
  }
  int capture_mode=atomic_load(&f.capture_movie);
  if((capture_mode==3&&atomic_load(&f.capture_seen)==1)||(capture_mode==4&&atomic_load(&f.capture_seen)==2)){
   ssx3_native_window_view view={0};o=ssx3_startup_native_graphics_present_retain(f.core,&capture_ticket,&view);
   if(o.code)fail(&f,"MAIN GPU gamma capture",o.code);
   else {check_packet_pixels(&f,&view,capture_mode==3);o=ssx3_startup_native_graphics_present_release(f.core,&view);if(o.code)fail(&f,"MAIN GPU gamma release",o.code);}
   atomic_fetch_add(&f.capture_seen,1);
  }
  o=(display_failed||atomic_load(&f.close_probe))?ssx3_startup_native_graphics_display_stop(f.core):ssx3_startup_native_graphics_display_pump(f.core);
  if(o.code&&o.code!=SSX3_NATIVE_GRAPHICS_BUSY){display_failed=1;fail(&f,"MAIN display cadence",o.code);}
  if(atomic_exchange(&f.capture_arm,0))atomic_store(&f.capture_armed,1);
  o=ssx3_startup_native_graphics_idle_wait(f.core,work_sequence);
  if(o.code&&o.code!=SSX3_NATIVE_GRAPHICS_TIMEOUT)fail(&f,"MAIN idle wait",o.code);
 }
 e=pthread_join(thread,NULL);if(e){fail(&f,"Source thread join retained",e);_Exit(1);}
 if(!atomic_load(&f.failed)&&!atomic_load(&f.close_probe)){
  ssx3_native_graphics_state state={0};o=ssx3_startup_native_graphics_get_state(f.core,&state);
  if(o.code)fail(&f,"close event window owner",o.code);
  else {
   SDL_Event event={0};event.type=SDL_WINDOWEVENT;event.window.type=SDL_WINDOWEVENT;
   event.window.windowID=state.native.window.frame.window_id;event.window.event=SDL_WINDOWEVENT_CLOSE;
   if(SDL_PushEvent(&event)!=1)fail(&f,"close event delivery",0);
   unsigned observed=0;
   for(unsigned i=0;i<64&&!observed&&!atomic_load(&f.failed);i++){
    ssx3_native_graphics_progress progress={0};o=ssx3_startup_native_graphics_pump(f.core,&progress);
    if(o.code&&o.code!=SSX3_NATIVE_GRAPHICS_BUSY)fail(&f,"close event pump",o.code);
    observed=progress.native.close_observed;
   }
   if(!observed)fail(&f,"close event not observed",0);
   for(unsigned i=0;i<3&&observed&&!atomic_load(&f.failed);i++){
    ssx3_native_graphics_progress progress={0};o=ssx3_startup_native_graphics_pump(f.core,&progress);
    if(o.code||!progress.native.close_observed)fail(&f,"close event retirement pump",o.code);
   }
  }
 }
 core_cleanup:
 do{o=ssx3_startup_native_graphics_display_stop(f.core);}while(o.code==SSX3_NATIVE_GRAPHICS_BUSY);
 if(o.code)fail(&f,"MAIN display cadence retirement",o.code);
 o=ssx3_startup_native_graphics_stop(f.core,SSX3_GRAPHICS_STOP_DRAIN);
 if(o.code)fail(&f,"graphics stop",o.code);
 for(;;){
  o=ssx3_startup_native_graphics_destroy(&f.core);
  if(!o.code)break;
  if(o.code!=SSX3_NATIVE_GRAPHICS_BUSY){fail(&f,"graphics destroy",o.code);_Exit(1);}
  ssx3_native_graphics_state state={0};
  ssx3_native_graphics_outcome query=ssx3_startup_native_graphics_get_state(f.core,&state);
  if(query.code){fail(&f,"graphics retained state",query.code);_Exit(1);}
  const ssx3_graphics_jobs_state *queue=&state.native.service.queue;
  if(!queue->queued&&!queue->claimed&&!queue->done&&!queue->acked&&!queue->retiring&&
     !state.native.window.events.pending){
   fprintf(stderr,"graphics retained producers=%u views=%u waiters=%u owner=%u resource_holds=%u readback_holds=%u frame_views=%u candidate=%u ack=%u alarms=%u gamma=%u\n",
    queue->active_producers,queue->active_views,queue->waiters,queue->owner_active,
    state.native.service.resource_holds,state.native.service.readback_holds,
    state.native.window.frame.active_views,state.native.window.frame.candidate,
    state.native.window.frame.pending_ack,state.native.window.frame.active_alarms,
    state.native.window.frame.active_gamma);
   fail(&f,"graphics live owner without retirement work",o.code);_Exit(1);
  }
  /* Producer ACK enqueues real MAIN RETIRE. Drain that actual work after
   * Source joins, without manufacturing a GPU finish or a presentation. */
  ssx3_native_graphics_progress progress={0};
  o=ssx3_startup_native_graphics_pump(f.core,&progress);
  if(o.code&&o.code!=SSX3_NATIVE_GRAPHICS_BUSY){fail(&f,"graphics retirement pump",o.code);_Exit(1);}
  if(!progress.native.gpu.worked&&!progress.native.event_applied){
   struct timespec pause={0,1000000};nanosleep(&pause,NULL);
  }
 }
 if(!atomic_load(&f.failed)){int close_error=check_close_after_present(&options);if(close_error)fail(&f,"accepted close acknowledgement",close_error);}
 cleanup:
 if(ssx3_host_directory_valid(f.save_fd)){int e=ssx3_host_close_handle(f.save_fd);if(e)fail(&f,"save directory close",e);f.save_fd=SSX3_HOST_CLOSED;}
 if(f.save_key){OPENSSL_cleanse(f.save_key,f.save_key_bytes);free(f.save_key);f.save_key=NULL;}
 if(f.save_platform_key){OPENSSL_cleanse(f.save_platform_key,f.save_platform_key_bytes);free(f.save_platform_key);f.save_platform_key=NULL;}
 free(f.model_baseline);
 for(unsigned i=0;i<34;i++)free(f.grid[i].bytes);
 free((void *)f.xbe);
 if(fs){io=ssx3_image_fs_destroy(&fs);if(io.code)fail(&f,"filesystem destroy",io.code);}
 if(volume){fo=ssx3_startup_file_destroy(&volume);if(fo.code)fail(&f,"volume destroy",fo.code);}
 fixture_phase("finished");
 int failed=atomic_load(&f.failed)||io.code||!f.xbe;
 if(!failed&&ssx3_test_loader30_backend_verified())puts("RENDERER_PROCESS_TERMINAL_PASS production_module_backend_error actual_Source_parents_graphics_and_file_owners_retired no_recovery_present no_second_renderer_lifetime_claim");
 else if(!failed)puts("RENDERER_PROCESS_PASS movie=real_MAD_RGBA_draw_upload_present_no_audio_ordered_close async_files=owned_path_allocated_zero_missing_cancel lazy_services=real_files getter_identity=preserved worker_fonts=real_files_and_Vulkan idle_timer_wake=real construction_and_reuse=2 callback_cleanup=joined_and_prior_file_hook_restored duplicate_console=refused light_backing=late_initialization_visible_to_movie_and_frame process_services=real_owner_and_callback_retention save_IO=real_admitted_reads_HMAC_snapshot_cancel_reuse save_records=typed_owners_and_CRC_decline save_context=actual_partial_error_and_reuse character_UI=actual_assets_and_typed_model_request character_model=real_Zoe_animation_pose_primary_secondary_GPU_retired root_ownership=stale_discard_preserves_new_root_and_borrowed_close_refuses native_skinning=exact_weights_257_palette_32_matrix_wrap movie_audio=actual_two_GSTR_packets_decoded_no_host_audio charsel_audio=real_PT6_mode0_member_prebuffer_voice_PCM_retirement fatal_cleanup=real_backend_refusal_without_recovery_frame Vulkan_resources=retired");
 return failed?1:0;
}
