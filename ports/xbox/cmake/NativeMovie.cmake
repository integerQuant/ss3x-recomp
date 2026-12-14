add_library(ssx3_native_movie STATIC
  "${SSX3_NATIVE_GAME_DIR}/runtime_mad_ffmpeg.c"
  "${SSX3_NATIVE_GAME_DIR}/native_movie_decoder.c"
  "${SSX3_NATIVE_GAME_DIR}/native_movie_frames.c")
target_link_libraries(ssx3_native_movie PUBLIC ssx3_native_startup)
if(WIN32)
  set(SSX3_FFMPEG_ROOT "$ENV{SSX3_FFMPEG_ROOT}" CACHE PATH "Windows FFmpeg MAD build")
  foreach(_input include/libavcodec/avcodec.h include/libavutil/pixfmt.h
                 lib/libavcodec.dll.a lib/libavutil.dll.a bin/avcodec-63.dll bin/avutil-61.dll)
    if(NOT EXISTS "${SSX3_FFMPEG_ROOT}/${_input}")
      message(FATAL_ERROR "Missing Windows movie dependency ${_input} in SSX3_FFMPEG_ROOT")
    endif()
  endforeach()
  target_include_directories(ssx3_native_movie SYSTEM PRIVATE "${SSX3_FFMPEG_ROOT}/include")
  target_link_libraries(ssx3_native_movie PRIVATE
    "${SSX3_FFMPEG_ROOT}/lib/libavcodec.dll.a" "${SSX3_FFMPEG_ROOT}/lib/libavutil.dll.a")
  foreach(_dll avcodec-63.dll avutil-61.dll)
    configure_file("${SSX3_FFMPEG_ROOT}/bin/${_dll}" "${_dll}" COPYONLY)
    if(NOT SSX3_MOVIE_ONLY)
      install(FILES "${SSX3_FFMPEG_ROOT}/bin/${_dll}" DESTINATION "${CMAKE_INSTALL_BINDIR}")
    endif()
  endforeach()
else()
  pkg_check_modules(SSX3_NATIVE_AVCODEC REQUIRED IMPORTED_TARGET libavcodec libavutil)
  target_link_libraries(ssx3_native_movie PRIVATE PkgConfig::SSX3_NATIVE_AVCODEC)
endif()

if(BUILD_TESTING)
  add_executable(ssx3_native_movie_test EXCLUDE_FROM_ALL
    "${CMAKE_CURRENT_LIST_DIR}/../native/tests/test_movie_decode.c" ${_startup_entry})
  target_link_libraries(ssx3_native_movie_test PRIVATE ssx3_native_movie)
  if(WIN32)
    target_link_options(ssx3_native_movie_test PRIVATE -municode -static)
  endif()
endif()
