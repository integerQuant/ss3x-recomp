# Native title execution has no generated guest, Xbox CPU, NV2A emulator or DSP
# interpreter dependency. The original executable is authenticated input at load.
get_filename_component(SSX3_RUNTIME_DIR "${CMAKE_CURRENT_LIST_DIR}/../runtime" ABSOLUTE)
get_filename_component(SSX3_NATIVE_GAME_DIR "${CMAKE_CURRENT_LIST_DIR}/../native/game" ABSOLUTE)
set(SSX3_DEPS_PREFIX "/usr" CACHE PATH "Native host dependency prefix")
set(SSX3_MINIAUDIO_DIR "" CACHE PATH "External pinned miniaudio 0.11.26 source")
option(SSX3_DEBUG_PROBE_OPTIMIZE "Optimize native Debug code, retaining symbols and assertions" ON)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_package(Threads REQUIRED)
find_package(PNG REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SSX3_NATIVE_SDL REQUIRED IMPORTED_TARGET sdl2)
pkg_check_modules(SSX3_NATIVE_AVCODEC REQUIRED IMPORTED_TARGET libavcodec libavutil)
pkg_check_modules(SSX3_NATIVE_CRYPTO REQUIRED IMPORTED_TARGET libcrypto)

# Keep dependency sources external and apply the existing real submission hooks
# to a build-local copy. Do not silently substitute the stock Pulse backend.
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
include("${CMAKE_CURRENT_LIST_DIR}/NativeAudioHost.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Vulkan.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/NativeTitleSources.cmake")

add_library(ssx3_native_title_options INTERFACE)
target_compile_options(ssx3_native_title_options INTERFACE
  -frounding-math -ffp-contract=off -fno-fast-math -fno-strict-aliasing
  -ffunction-sections -fdata-sections -Werror=implicit-function-declaration)
if(SSX3_DEBUG_PROBE_OPTIMIZE)
  target_compile_options(ssx3_native_title_options INTERFACE "$<$<CONFIG:Debug>:-O2>")
endif()
target_include_directories(ssx3_native_title_options INTERFACE
  "${SSX3_NATIVE_GAME_DIR}" "${SSX3_RUNTIME_DIR}"
  "${SSX3_RUNTIME_DIR}/audio/native" "${SSX3_MINIAUDIO_DIR}")
target_link_libraries(ssx3_native_title_options INTERFACE
  PNG::PNG Threads::Threads PkgConfig::SSX3_NATIVE_SDL PkgConfig::SSX3_NATIVE_AVCODEC PkgConfig::SSX3_NATIVE_CRYPTO)

add_library(ssx3_native_game OBJECT ${SSX3_NATIVE_TITLE_SOURCES})
target_link_libraries(ssx3_native_game PRIVATE ssx3_native_title_options)
target_compile_definitions(ssx3_native_game PRIVATE
  MA_NO_DECODING MA_NO_ENCODING MA_NO_RESOURCE_MANAGER MA_NO_NODE_GRAPH MA_NO_ENGINE)
add_executable(ssx3_native_title "${SSX3_NATIVE_GAME_DIR}/native_title_main.c")
target_link_libraries(ssx3_native_title PRIVATE ssx3_native_game
  ssx3_native_title_options ssx3_vulkan_backend ssx3_native_audio_engine m ${CMAKE_DL_LIBS})
target_link_options(ssx3_native_title PRIVATE -Wl,--gc-sections)
include(GNUInstallDirs)
add_executable(ssx3_import
  "${SSX3_NATIVE_GAME_DIR}/native_import.c"
  "${SSX3_NATIVE_GAME_DIR}/native_package.c"
  "${SSX3_NATIVE_GAME_DIR}/native_title_data.c"
  "${SSX3_NATIVE_GAME_DIR}/native_save_signing.c"
  "${SSX3_NATIVE_GAME_DIR}/image_fs.c"
  "${SSX3_NATIVE_GAME_DIR}/startup_file.c")
target_compile_options(ssx3_import PRIVATE -Werror=implicit-function-declaration)
target_link_libraries(ssx3_import PRIVATE Threads::Threads PkgConfig::SSX3_NATIVE_CRYPTO)
add_dependencies(ssx3_native_title ssx3_import)
set(SSX3_XISO "" CACHE FILEPATH "USA retail image for private packaging")
set(SSX3_ART_DIR "" CACHE PATH "Directory of replacement startup and font assets")
set(_private "${CMAKE_CURRENT_BINARY_DIR}/private")
if(SSX3_XISO)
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
install(TARGETS ssx3_native_title ssx3_import RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")

if(BUILD_TESTING)
  set(_native_tests "${CMAKE_CURRENT_LIST_DIR}/../native/tests")
  add_executable(ssx3_native_lifecycle_test
    "${_native_tests}/renderer_process.c" "${_native_tests}/test_video_preferences.c" "${_native_tests}/test_save_device.c"
    "${_native_tests}/test_movie_audio.c" "${_native_tests}/test_sequence_audio.c"
    "${_native_tests}/test_grid_setting.c" "${_native_tests}/test_grid_stream.c" "${_native_tests}/test_script_scope.c" "${_native_tests}/test_player_world.c" "${_native_tests}/test_player_wake.c"
    "${_native_tests}/test_pose_snapshot.c" "${_native_tests}/test_morph_snapshot.c" "${_native_tests}/test_contact_order.c"
    "${_native_tests}/test_player_step_time.c" "${_native_tests}/test_player_step_ownership_time.c" "${_native_tests}/test_player_animation_timing.c"
    "${_native_tests}/test_player_boost_time.c" "${_native_tests}/test_player_control_time.c"
    "${_native_tests}/test_control_snapshot.c" "${_native_tests}/test_snapshot_input_packets.c"
    "${_native_tests}/test_input_delivery.c"
    "${_native_tests}/test_world_step_time.c"
    "${_native_tests}/test_computer_intent.c" "${_native_tests}/test_causal_baseline.c" "${_native_tests}/test_basic_motion_receipt.c"
    "${_native_tests}/test_menu_physics_pose.c" "${_native_tests}/test_physics_epoch.c"
    "${_native_tests}/test_grid_metadata.c" "${_native_tests}/test_grid_light.c"
    "${_native_tests}/test_grid_metadata_complete.c"
    "${_native_tests}/test_grid_property.c" "${_native_tests}/test_group_audio.c" "${_native_tests}/test_bank_loop.c" "${_native_tests}/test_fe_bonus.c" "${_native_tests}/test_fe_profile.c" "${_native_tests}/test_fe_save_load.c" "${_native_tests}/test_fe_lodge.c" "${_native_tests}/test_character_actor.c" "${_native_tests}/test_animation_source.c" "${_native_tests}/test_exact_menu_influences.c"
    "${_native_tests}/test_fe_character_setup.c" "${_native_tests}/test_fe_game_options.c" "${_native_tests}/test_fe_hud_options.c" "${_native_tests}/test_fe_sound_options.c" "${_native_tests}/test_fe_controller_options.c" "${_native_tests}/test_fe_credits.c" "${_native_tests}/test_fe_audio_menus.c" "${_native_tests}/test_fe_rider_bio.c" "${_native_tests}/test_fe_rider_uber.c" "${_native_tests}/test_fe_equipment.c" "${_native_tests}/test_fe_event_select.c" "${_native_tests}/test_fe_bragging.c" "${_native_tests}/test_fe_rewards.c" "${_native_tests}/test_alt_frontend.c" "${_native_tests}/test_loading_frontend.c" "${_native_tests}/test_derived_particle.c")
  target_link_libraries(ssx3_native_lifecycle_test PRIVATE ssx3_native_game
    ssx3_native_title_options ssx3_vulkan_backend ssx3_native_audio_engine m ${CMAKE_DL_LIBS})
  target_link_options(ssx3_native_lifecycle_test PRIVATE -Wl,--gc-sections)
  # The reused fixture consumes private original media supplied by the caller.
  # No alternate game startup or game data is installed with this test.
endif()
