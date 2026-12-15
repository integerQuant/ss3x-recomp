add_library(ssx3_native_host_options INTERFACE)
target_compile_options(ssx3_native_host_options INTERFACE
  -fno-fast-math -frounding-math -ffp-contract=off -fno-strict-aliasing
  -ffunction-sections -fdata-sections -Werror=implicit-function-declaration)
if(SSX3_DEBUG_PROBE_OPTIMIZE)
  target_compile_options(ssx3_native_host_options INTERFACE "$<$<CONFIG:Debug>:-O2>")
endif()
if(WIN32)
  if(NOT MINGW OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64|X86_64)$")
    message(FATAL_ERROR "Windows native host services require an x64 MinGW-w64 toolchain")
  endif()
  target_compile_definitions(ssx3_native_host_options INTERFACE _WIN32_WINNT=0x0A00)
  target_compile_options(ssx3_native_host_options INTERFACE
    -include "${SSX3_PLATFORM_DIR}/windows/errors.h")
  target_link_libraries(ssx3_native_host_options INTERFACE winpthread)
  set(_host_time windows/time.c)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  find_package(Threads REQUIRED)
  target_link_libraries(ssx3_native_host_options INTERFACE Threads::Threads m)
  set(_host_time linux/time.c)
else()
  message(FATAL_ERROR "Native host services require Linux or Windows x64")
endif()

add_library(ssx3_native_numeric STATIC
  "${SSX3_NATIVE_GAME_DIR}/services/numeric/renderer_numeric.c"
  "${SSX3_NATIVE_GAME_DIR}/services/numeric/game_exp.c"
  "${SSX3_NATIVE_GAME_DIR}/services/numeric/sound_effect_transcend.c")
target_include_directories(ssx3_native_numeric PUBLIC "${SSX3_NATIVE_GAME_DIR}" "${SSX3_SOURCE_DIR}")
target_link_libraries(ssx3_native_numeric PUBLIC ssx3_native_host_options)

add_library(ssx3_native_host STATIC
  "${SSX3_PLATFORM_DIR}/common/aligned.c"
  "${SSX3_PLATFORM_DIR}/common/condition.c"
  "${SSX3_PLATFORM_DIR}/common/counter.c"
  "${SSX3_PLATFORM_DIR}/common/frame_clock.c"
  "${SSX3_PLATFORM_DIR}/common/graphics_jobs.c"
  "${SSX3_PLATFORM_DIR}/common/thread.c"
  "${SSX3_PLATFORM_DIR}/${_host_time}"
  "${SSX3_NATIVE_GAME_DIR}/services/process/actor.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process/engine_tick.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process/execution_manager.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process/fixed_clock.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process/game_scheduler.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process/grid_capacity.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process/process_callbacks.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process/timer_service.c")
if(WIN32)
  target_sources(ssx3_native_host PRIVATE "${SSX3_PLATFORM_DIR}/windows/frame_trace.c")
endif()
target_link_libraries(ssx3_native_host PUBLIC ssx3_native_numeric)

if(BUILD_TESTING)
  add_executable(ssx3_native_host_test EXCLUDE_FROM_ALL
    "${CMAKE_CURRENT_LIST_DIR}/../tests/native/platform/test_host.c")
  target_link_libraries(ssx3_native_host_test PRIVATE ssx3_native_host)
  if(WIN32)
    target_link_options(ssx3_native_host_test PRIVATE -static)
  endif()
endif()
