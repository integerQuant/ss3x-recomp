add_library(ssx3_native_display OBJECT
  "${SSX3_NATIVE_GAME_DIR}/native_display_config.c"
  "${SSX3_NATIVE_GAME_DIR}/gpu_gl_surface.c"
  "${SSX3_NATIVE_GAME_DIR}/gpu_texture.c"
  "${SSX3_NATIVE_GAME_DIR}/gpu_texture_decode.c"
  "${SSX3_NATIVE_GAME_DIR}/host_frame_present.c"
  "${SSX3_NATIVE_GAME_DIR}/host_graphics_factory.c"
  "${SSX3_NATIVE_GAME_DIR}/host_graphics_service.c"
  "${SSX3_NATIVE_GAME_DIR}/host_input.c"
  "${SSX3_NATIVE_GAME_DIR}/host_input_map.c"
  "${SSX3_NATIVE_GAME_DIR}/host_input_sdl.c"
  "${SSX3_NATIVE_GAME_DIR}/host_menu_input.c"
  "${SSX3_NATIVE_GAME_DIR}/host_native_gpu_window.c"
  "${SSX3_NATIVE_GAME_DIR}/host_native_window.c"
  "${SSX3_NATIVE_GAME_DIR}/host_window_events.c"
  "${SSX3_NATIVE_GAME_DIR}/host_video_capabilities.c"
  "${SSX3_NATIVE_GAME_DIR}/host_video_resolve.c"
  "${SSX3_NATIVE_GAME_DIR}/host_video_settings.c"
  "${SSX3_NATIVE_GAME_DIR}/native_controller.c"
  "${SSX3_NATIVE_GAME_DIR}/native_input_owner.c"
  "${SSX3_NATIVE_GAME_DIR}/native_input_sample.c"
  "${SSX3_NATIVE_GAME_DIR}/native_main_input_session.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_images.c"
  "${SSX3_NATIVE_GAME_DIR}/native_replay_input.c"
  "${SSX3_NATIVE_GAME_DIR}/native_input_timeline.c"
  "${SSX3_NATIVE_GAME_DIR}/native_sdl_input_bridge.c"
  "${SSX3_NATIVE_GAME_DIR}/native_control_snapshot.c"
  "${SSX3_NATIVE_GAME_DIR}/native_input_consumer.c"
  "${SSX3_NATIVE_GAME_DIR}/native_input_engine.c"
  "${SSX3_NATIVE_GAME_DIR}/native_process_input.c"
  "${SSX3_NATIVE_GAME_DIR}/native_decoded_input.c"
  "${SSX3_NATIVE_GAME_DIR}/startup_native_graphics.c")
target_include_directories(ssx3_native_display PUBLIC "${SSX3_NATIVE_GAME_DIR}" "${SSX3_RUNTIME_DIR}")
target_link_libraries(ssx3_native_display PUBLIC ssx3_native_startup ssx3_vulkan_backend)

if(SSX3_DISPLAY_ONLY)
  add_library(ssx3_native_entry OBJECT "${SSX3_NATIVE_GAME_DIR}/native_title_main.c")
  target_link_libraries(ssx3_native_entry PRIVATE ssx3_native_display)
endif()

if(BUILD_TESTING)
  add_executable(ssx3_native_display_test EXCLUDE_FROM_ALL
    "${CMAKE_CURRENT_LIST_DIR}/../native/tests/test_display.c" ${_startup_entry})
  target_link_libraries(ssx3_native_display_test PRIVATE ssx3_native_display)
  target_link_options(ssx3_native_display_test PRIVATE -Wl,--gc-sections)
  if(SSX3_DISPLAY_ONLY)
    add_dependencies(ssx3_native_display_test ssx3_native_entry)
  endif()
  if(WIN32)
    target_link_options(ssx3_native_display_test PRIVATE -municode -static)
  endif()
endif()
