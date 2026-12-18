if(WIN32)
  set(SSX3_UCRT64_ROOT "$ENV{SSX3_UCRT64_ROOT}" CACHE PATH "Pinned Windows x64 dependencies")
  foreach(_input include/SDL2/SDL.h include/png.h include/zlib.h lib/libSDL2.dll.a
                 lib/libpng16.a lib/libz.a bin/SDL2.dll)
    if(NOT EXISTS "${SSX3_UCRT64_ROOT}/${_input}")
      message(FATAL_ERROR "Missing Windows startup dependency ${_input} in SSX3_UCRT64_ROOT")
    endif()
  endforeach()
  set(_startup_libraries "${SSX3_UCRT64_ROOT}/lib/libSDL2.dll.a"
    "${SSX3_UCRT64_ROOT}/lib/libpng16.a" "${SSX3_UCRT64_ROOT}/lib/libz.a" shell32 ole32 uuid)
  set(_startup_directory windows/directory.c)
  set(_save_storage windows/save_storage.c)
  set(_startup_entry "${SSX3_PLATFORM_DIR}/windows/main.c")
  configure_file("${SSX3_UCRT64_ROOT}/bin/SDL2.dll" SDL2.dll COPYONLY)
  install(FILES "${SSX3_UCRT64_ROOT}/bin/SDL2.dll" DESTINATION "${CMAKE_INSTALL_BINDIR}")
else()
  find_package(PNG REQUIRED)
  pkg_check_modules(SSX3_NATIVE_SDL REQUIRED IMPORTED_TARGET sdl2)
  set(_startup_libraries PNG::PNG PkgConfig::SSX3_NATIVE_SDL)
  set(_startup_directory linux/directory.c)
  set(_save_storage linux/save_storage.c)
endif()

add_library(ssx3_native_output_settings STATIC
  "${SSX3_RUNTIME_DIR}/audio/output_settings.c")
target_link_libraries(ssx3_native_output_settings PUBLIC ssx3_native_numeric)

add_library(ssx3_native_startup STATIC ${SSX3_NATIVE_MEDIA_SOURCES}
  "${SSX3_PLATFORM_DIR}/${_startup_directory}"
  "${SSX3_PLATFORM_DIR}/common/install.c"
  "${SSX3_PLATFORM_DIR}/common/art.c"
  "${SSX3_PLATFORM_DIR}/common/video_preferences.c"
  "${SSX3_NATIVE_GAME_DIR}/services/startup/startup.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process/system_timezone.c"
  "${SSX3_NATIVE_GAME_DIR}/services/errors/abort_font.c"
  "${SSX3_NATIVE_GAME_DIR}/services/startup/font_load.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game/game_score_defaults.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game/frontend_map_catalog.c"
  "${SSX3_NATIVE_GAME_DIR}/services/modes/game_mode_title.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game/map_texture_catalog.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process/process_services.c"
  "${SSX3_NATIVE_GAME_DIR}/services/io/file_channel.c"
  "${SSX3_NATIVE_GAME_DIR}/services/io/async_file_load.c"
  "${SSX3_NATIVE_GAME_DIR}/services/saves/save_creation.c"
  "${SSX3_NATIVE_GAME_DIR}/services/saves/save_device.c"
  "${SSX3_NATIVE_GAME_DIR}/services/saves/save_container.c"
  "${SSX3_NATIVE_GAME_DIR}/services/saves/save_publication.c"
  "${SSX3_PLATFORM_DIR}/${_save_storage}"
  "${SSX3_NATIVE_GAME_DIR}/services/io/scene_sync_io.c"
  "${SSX3_NATIVE_GAME_DIR}/services/io/scene_backing.c"
  "${SSX3_NATIVE_GAME_DIR}/services/io/strm_io.c"
  "${SSX3_NATIVE_GAME_DIR}/services/io/strm_owner.c")
target_link_libraries(ssx3_native_startup PUBLIC ssx3_native_host ssx3_native_output_settings
  ${_import_libraries} ${_startup_libraries})
if(WIN32)
  target_include_directories(ssx3_native_startup SYSTEM PUBLIC "${SSX3_UCRT64_ROOT}/include/SDL2"
    "${SSX3_UCRT64_ROOT}/include" "${OPENSSL_INCLUDE_DIR}")
endif()

add_executable(ssx3_check "${SSX3_NATIVE_GAME_DIR}/services/startup/check.c" ${_startup_entry})
target_link_libraries(ssx3_check PRIVATE ssx3_native_startup)
install(TARGETS ssx3_check RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
if(BUILD_TESTING)
  foreach(_service files storage)
    add_executable(ssx3_native_${_service}_test EXCLUDE_FROM_ALL
      "${CMAKE_CURRENT_LIST_DIR}/../tests/native/platform/test_${_service}.c" ${_startup_entry})
    target_link_libraries(ssx3_native_${_service}_test PRIVATE ssx3_native_startup)
    if(WIN32)
      target_link_options(ssx3_native_${_service}_test PRIVATE -municode -static)
    endif()
  endforeach()
endif()
if(WIN32)
  target_link_options(ssx3_check PRIVATE -municode -static)
endif()
