# Native title execution has no generated guest, Xbox CPU, NV2A emulator or DSP
# interpreter dependency. The original executable is authenticated input at load.
get_filename_component(SSX3_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../src" ABSOLUTE)
set(SSX3_NATIVE_GAME_DIR "${SSX3_SOURCE_DIR}/game")
set(SSX3_PLATFORM_DIR "${SSX3_SOURCE_DIR}/platform")
set(SSX3_RUNTIME_DIR "${SSX3_SOURCE_DIR}/runtime")
set(SSX3_DEPS_PREFIX "/usr" CACHE PATH "Native host dependency prefix")
set(SSX3_MINIAUDIO_DIR "" CACHE PATH "External pinned miniaudio 0.11.26 source")
option(SSX3_DEBUG_PROBE_OPTIMIZE "Optimize native Debug code, retaining symbols and assertions" ON)
option(SSX3_IMPORT_ONLY "Build the standalone native private media importer" OFF)
option(SSX3_HOST_ONLY "Build native CPU and scheduling services without media or devices" OFF)
option(SSX3_STARTUP_ONLY "Build offline installation and file services without game devices" OFF)
option(SSX3_DISPLAY_ONLY "Build SDL input and native Vulkan display services without the title" OFF)
option(SSX3_MOVIE_ONLY "Build the native MAD decoder without output devices" OFF)
set(_standalone "")
foreach(_mode SSX3_HOST_ONLY SSX3_IMPORT_ONLY SSX3_STARTUP_ONLY SSX3_DISPLAY_ONLY SSX3_MOVIE_ONLY)
  if(${_mode})
    if(_standalone)
      message(FATAL_ERROR "Choose one standalone configuration")
    endif()
    set(_standalone "${_mode}")
  endif()
endforeach()
if(NOT SSX3_IMPORT_ONLY)
  include("${CMAKE_CURRENT_LIST_DIR}/NativeHost.cmake")
endif()
if(SSX3_HOST_ONLY)
  return()
endif()
include("${CMAKE_CURRENT_LIST_DIR}/NativeImport.cmake")
if(SSX3_IMPORT_ONLY)
  return()
endif()
include("${CMAKE_CURRENT_LIST_DIR}/NativeStartup.cmake")
if(SSX3_STARTUP_ONLY)
  return()
endif()
if(NOT SSX3_MOVIE_ONLY)
  include("${CMAKE_CURRENT_LIST_DIR}/Vulkan.cmake")
  include("${CMAKE_CURRENT_LIST_DIR}/NativeDisplay.cmake")
endif()
if(SSX3_DISPLAY_ONLY)
  return()
endif()
include("${CMAKE_CURRENT_LIST_DIR}/NativeMovie.cmake")
if(SSX3_MOVIE_ONLY)
  return()
endif()

if(NOT WIN32)
  if(NOT SSX3_MINIAUDIO_DIR)
    message(FATAL_ERROR "Set SSX3_MINIAUDIO_DIR to the pinned external miniaudio source")
  endif()
  set(_native_audio_source "${SSX3_MINIAUDIO_DIR}")
  set(_native_audio_patch "${CMAKE_CURRENT_LIST_DIR}/../patches/miniaudio-native-pulse.patch")
  set(_native_audio_prepare "${CMAKE_CURRENT_LIST_DIR}/../scripts/prepare_native_audio.py")
  set(_native_audio_build "${CMAKE_CURRENT_BINARY_DIR}/dependencies/miniaudio-native")
  execute_process(COMMAND "${Python3_EXECUTABLE}" "${_native_audio_prepare}"
    "${_native_audio_source}" "${_native_audio_build}" "${_native_audio_patch}"
    RESULT_VARIABLE _native_audio_result ERROR_VARIABLE _native_audio_error)
  if(NOT _native_audio_result EQUAL 0)
    message(FATAL_ERROR "Native audio preparation failed: ${_native_audio_error}")
  endif()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${_native_audio_source}/miniaudio.c" "${_native_audio_source}/miniaudio.h"
    "${_native_audio_source}/LICENSE" "${_native_audio_patch}" "${_native_audio_prepare}")
  set(SSX3_MINIAUDIO_DIR "${_native_audio_build}")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/NativeAudioHost.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/NativeTitleSources.cmake")

add_library(ssx3_native_title_options INTERFACE)
target_include_directories(ssx3_native_title_options INTERFACE
  "${SSX3_NATIVE_GAME_DIR}" "${SSX3_SOURCE_DIR}")
target_link_libraries(ssx3_native_title_options INTERFACE
  ssx3_native_movie)

add_library(ssx3_native_game OBJECT ${SSX3_NATIVE_TITLE_SOURCES})
target_link_libraries(ssx3_native_game PRIVATE ssx3_native_title_options)
if(WIN32 AND CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
  target_compile_options(ssx3_native_game PRIVATE -fstack-usage)
endif()

function(ssx3_title_executable target entry)
  add_executable(${target} "${entry}" ${_startup_entry})
  target_link_libraries(${target} PRIVATE ssx3_native_game ssx3_native_display
    ssx3_native_title_options ssx3_vulkan_backend ssx3_native_audio_engine m ${CMAKE_DL_LIBS})
  target_link_options(${target} PRIVATE -Wl,--gc-sections)
  if(WIN32)
    target_link_options(${target} PRIVATE -municode -static -Wl,--stack,8388608)
  endif()
endfunction()
ssx3_title_executable(ssx3_native_title "${SSX3_NATIVE_GAME_DIR}/services/startup/title_main.c")
add_dependencies(ssx3_native_title ssx3_import)
set(SSX3_XISO "" CACHE FILEPATH "USA retail image for private packaging")
set(SSX3_ART_DIR "" CACHE PATH "Directory of replacement startup and font assets")
set(_private "${CMAKE_CURRENT_BINARY_DIR}/private")
if(SSX3_XISO)
  if(CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "Use a host importer for private media when cross compiling")
  endif()
  add_custom_command(OUTPUT "${_private}/data/ssx3.pak"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${_private}/data"
    COMMAND ssx3_import "${SSX3_XISO}" "${_private}/data/ssx3.pak"
    DEPENDS "${SSX3_XISO}" VERBATIM)
  add_custom_target(ssx3_package
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:ssx3_native_title>" "${_private}/"
    DEPENDS ssx3_native_title "${_private}/data/ssx3.pak" VERBATIM)
endif()
if(SSX3_ART_DIR)
  foreach(_art startup/load.png startup/eng0.png startup/fre0.png startup/ger0.png startup/spa0.png
      fonts/fefont.png fonts/hudfont.png fonts/error.png fonts/fefont.ffn fonts/hudfont.ffn fonts/error.ffn)
    if(EXISTS "${SSX3_ART_DIR}/${_art}")
      get_filename_component(_group "${_art}" DIRECTORY)
      install(FILES "${SSX3_ART_DIR}/${_art}" DESTINATION "${CMAKE_INSTALL_BINDIR}/assets/${_group}")
      if(TARGET ssx3_package)
        add_custom_command(TARGET ssx3_package POST_BUILD
          COMMAND "${CMAKE_COMMAND}" -E make_directory "${_private}/assets/${_group}"
          COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${SSX3_ART_DIR}/${_art}" "${_private}/assets/${_art}" VERBATIM)
      endif()
    endif()
  endforeach()
endif()
install(TARGETS ssx3_native_title RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")

if(BUILD_TESTING)
  set(_native_tests "${CMAKE_CURRENT_LIST_DIR}/../tests/native")
  ssx3_title_executable(ssx3_native_audio_test "${_native_tests}/audio/test_audio_device.c")
  set_target_properties(ssx3_native_audio_test PROPERTIES EXCLUDE_FROM_ALL TRUE)
  ssx3_title_executable(ssx3_native_lifecycle_test "${_native_tests}/lifecycle/renderer_process.c")
  target_sources(ssx3_native_lifecycle_test PRIVATE
    "${_native_tests}/lifecycle/lifecycle_host.c"
    "${_native_tests}/lifecycle/test_files.c"
    "${_native_tests}/lifecycle/test_save_records.c"
    "${_native_tests}/lifecycle/test_effect_buckets.c"
    "${_native_tests}/platform/test_video_preferences.c"
    "${_native_tests}/platform/test_save_device.c"

    "${_native_tests}/audio/test_movie_audio.c"
    "${_native_tests}/audio/test_sequence_audio.c"

    "${_native_tests}/grid/test_grid_setting.c"
    "${_native_tests}/grid/test_grid_stream.c"
    "${_native_tests}/gameplay/test_script_scope.c"
    "${_native_tests}/gameplay/test_results_return.c"
    "${_native_tests}/player/test_player_world.c"
    "${_native_tests}/player/test_player_wake.c"

    "${_native_tests}/player/test_pose_snapshot.c"
    "${_native_tests}/player/test_morph_snapshot.c"
    "${_native_tests}/physics/test_contact_order.c"
    "${_native_tests}/player/test_player_step_time.c"
    "${_native_tests}/player/test_player_step_ownership_time.c"
    "${_native_tests}/player/test_player_animation_timing.c"
    "${_native_tests}/player/test_player_boost_time.c"
    "${_native_tests}/player/test_player_control_time.c"
    "${_native_tests}/input/test_control_snapshot.c"
    "${_native_tests}/replay/test_snapshot_input_packets.c"
    "${_native_tests}/input/test_input_delivery.c"
    "${_native_tests}/grid/test_world_step_time.c"
    "${_native_tests}/player/test_computer_intent.c"
    "${_native_tests}/replay/test_causal_baseline.c"
    "${_native_tests}/physics/test_basic_motion_receipt.c"
    "${_native_tests}/frontend/test_menu_physics_pose.c"
    "${_native_tests}/physics/test_physics_epoch.c"

    "${_native_tests}/grid/test_grid_metadata.c"
    "${_native_tests}/grid/test_grid_light.c"
    "${_native_tests}/grid/test_grid_metadata_complete.c"
    "${_native_tests}/grid/test_grid_property.c"

    "${_native_tests}/audio/test_group_audio.c"
    "${_native_tests}/audio/group/sound.c"
    "${_native_tests}/audio/test_bank_loop.c"

    "${_native_tests}/frontend/test_fe_bonus.c"
    "${_native_tests}/frontend/test_fe_profile.c"
    "${_native_tests}/frontend/test_fe_save_load.c"
    "${_native_tests}/frontend/test_fe_lodge.c"

    "${_native_tests}/player/test_character_actor.c"
    "${_native_tests}/player/test_animation_source.c"
    "${_native_tests}/frontend/test_exact_menu_influences.c"

    "${_native_tests}/frontend/test_fe_character_setup.c"
    "${_native_tests}/frontend/test_fe_game_options.c"
    "${_native_tests}/frontend/test_fe_hud_options.c"
    "${_native_tests}/frontend/test_fe_sound_options.c"
    "${_native_tests}/frontend/test_fe_controller_options.c"
    "${_native_tests}/frontend/test_fe_credits.c"
    "${_native_tests}/frontend/test_fe_audio_menus.c"
    "${_native_tests}/frontend/test_fe_rider_bio.c"
    "${_native_tests}/frontend/test_fe_rider_uber.c"
    "${_native_tests}/frontend/test_fe_equipment.c"
    "${_native_tests}/frontend/test_fe_event_select.c"
    "${_native_tests}/frontend/test_fe_bragging.c"
    "${_native_tests}/frontend/test_fe_rewards.c"
    "${_native_tests}/frontend/test_alt_frontend.c"
    "${_native_tests}/frontend/test_loading_frontend.c"
    "${_native_tests}/gameplay/test_derived_particle.c"
  )
  if(WIN32)
    target_compile_options(ssx3_native_lifecycle_test PRIVATE "-fmacro-prefix-map=${CMAKE_SOURCE_DIR}/=")
    target_link_libraries(ssx3_native_lifecycle_test PRIVATE cfgmgr32)
  endif()
  # The reused fixture consumes private original media supplied by the caller.
  # No alternate game startup or game data is installed with this test.
endif()
