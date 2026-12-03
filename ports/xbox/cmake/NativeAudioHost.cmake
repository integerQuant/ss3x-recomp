# Portable device I/O; the API voice engine will link this target when its
# complete SDK boundary is connected. This does not select a title backend.
set(SSX3_MINIAUDIO_DIR "" CACHE PATH "External pinned miniaudio 0.11.26 source")
if(SSX3_MINIAUDIO_DIR)
  foreach(_input miniaudio.h miniaudio.c LICENSE)
    if(NOT EXISTS "${SSX3_MINIAUDIO_DIR}/${_input}")
      message(FATAL_ERROR "External miniaudio input missing: ${_input}")
    endif()
  endforeach()
  find_package(Threads REQUIRED)
  add_library(ssx3_native_audio_host STATIC EXCLUDE_FROM_ALL
    "${SSX3_RUNTIME_DIR}/audio/native/native_audio_host_miniaudio.c"
    "${SSX3_MINIAUDIO_DIR}/miniaudio.c")
  target_compile_features(ssx3_native_audio_host PRIVATE c_std_11)
  if(SSX3_DEBUG_PROBE_OPTIMIZE AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(ssx3_native_audio_host PRIVATE "$<$<CONFIG:Debug>:-O2>")
  endif()
  target_compile_definitions(ssx3_native_audio_host PRIVATE
    MA_NO_DECODING MA_NO_ENCODING MA_NO_RESOURCE_MANAGER MA_NO_NODE_GRAPH MA_NO_ENGINE)
  target_include_directories(ssx3_native_audio_host
    PUBLIC "${SSX3_RUNTIME_DIR}/audio/native"
    PRIVATE "${SSX3_MINIAUDIO_DIR}")
  target_link_libraries(ssx3_native_audio_host PUBLIC Threads::Threads ${CMAKE_DL_LIBS})
  if(UNIX)
    target_link_libraries(ssx3_native_audio_host PUBLIC m)
  endif()
endif()

# Shared native numeric algorithms: one thread policy, explicit original
# precision where needed. No represented Xbox FP state or save/restore windows.
add_library(ssx3_native_numeric STATIC EXCLUDE_FROM_ALL
  "${SSX3_RUNTIME_DIR}/native_renderer_numeric.c")
target_compile_features(ssx3_native_numeric PRIVATE c_std_11)
target_include_directories(ssx3_native_numeric PUBLIC "${SSX3_RUNTIME_DIR}")
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(ssx3_native_numeric PRIVATE -frounding-math -ffp-contract=off -fno-fast-math)
  if(SSX3_DEBUG_PROBE_OPTIMIZE)
    target_compile_options(ssx3_native_numeric PRIVATE "$<$<CONFIG:Debug>:-O2>")
  endif()
endif()
if(UNIX)
  target_link_libraries(ssx3_native_numeric PUBLIC m)
endif()

# Pure native voices/mixer/effects. No DSP CPU, register or DMA dependency.
add_library(ssx3_native_audio_core STATIC EXCLUDE_FROM_ALL
  "${SSX3_RUNTIME_DIR}/audio/native/native_audio_mix.c"
  "${SSX3_RUNTIME_DIR}/audio/native/native_audio_source_mix.c"
  "${SSX3_RUNTIME_DIR}/audio/native/native_audio_source_xa.c"
  "${SSX3_RUNTIME_DIR}/audio/native/native_audio_source_resample.c"
  "${SSX3_RUNTIME_DIR}/audio/native/native_audio_effect.c"
  "${SSX3_RUNTIME_DIR}/audio/native/native_sound_effect_convert_internal.c"
  "${SSX3_RUNTIME_DIR}/audio/native/native_sound_effect_transcend.c"
  "${SSX3_RUNTIME_DIR}/audio/native/native_audio_graph.c"
  "${SSX3_RUNTIME_DIR}/audio/native/native_pcm_ring.c"
  "${SSX3_RUNTIME_DIR}/audio/native/native_mono_voice.c"
  "${SSX3_RUNTIME_DIR}/audio/native/native_audio_pitch.c"
  "${SSX3_RUNTIME_DIR}/audio/native/native_audio_attenuation.c"
  "${SSX3_RUNTIME_DIR}/audio/native/native_audio_image.c"
  "${SSX3_RUNTIME_DIR}/audio/native/native_audio_output_settings.c"
  "${SSX3_RUNTIME_DIR}/audio/native/native_mono_linear.c"
  "${SSX3_RUNTIME_DIR}/audio/native/native_audio_voice_filter.c"
  "${SSX3_RUNTIME_DIR}/audio_decode.c")
target_compile_features(ssx3_native_audio_core PRIVATE c_std_11)
target_link_libraries(ssx3_native_audio_core PUBLIC ssx3_native_numeric)
target_include_directories(ssx3_native_audio_core PUBLIC
  "${SSX3_RUNTIME_DIR}/audio/native" PRIVATE "${SSX3_RUNTIME_DIR}")
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(ssx3_native_audio_core PRIVATE -frounding-math -ffp-contract=off)
  if(SSX3_DEBUG_PROBE_OPTIMIZE)
    target_compile_options(ssx3_native_audio_core PRIVATE "$<$<CONFIG:Debug>:-O2>")
  endif()
endif()
if(UNIX)
  target_link_libraries(ssx3_native_audio_core PUBLIC m)
endif()

# Own native voices and real device callback. SDK selection is a separate join.
if(TARGET ssx3_native_audio_host)
  add_library(ssx3_native_audio_engine STATIC EXCLUDE_FROM_ALL
    "${SSX3_RUNTIME_DIR}/audio/native/native_audio_engine.c"
    "${SSX3_RUNTIME_DIR}/audio/native/native_audio_engine_graph.c")
  target_compile_features(ssx3_native_audio_engine PRIVATE c_std_11)
  target_include_directories(ssx3_native_audio_engine
    PUBLIC "${SSX3_RUNTIME_DIR}/audio/native"
    PRIVATE "${SSX3_MINIAUDIO_DIR}")
  target_compile_definitions(ssx3_native_audio_engine PRIVATE
    MA_NO_DECODING MA_NO_ENCODING MA_NO_RESOURCE_MANAGER MA_NO_NODE_GRAPH MA_NO_ENGINE)
  target_link_libraries(ssx3_native_audio_engine
    PUBLIC ssx3_native_audio_core ssx3_native_audio_host)
  if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(ssx3_native_audio_engine PRIVATE -frounding-math -ffp-contract=off)
    if(SSX3_DEBUG_PROBE_OPTIMIZE)
      target_compile_options(ssx3_native_audio_engine PRIVATE "$<$<CONFIG:Debug>:-O2>")
    endif()
  endif()
endif()
