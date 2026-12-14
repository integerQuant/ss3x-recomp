# Native Vulkan build dependencies. Historical source qualification is an explicit audit command.
include_guard(GLOBAL)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(_ssx3_vk_helper "${CMAKE_CURRENT_LIST_DIR}/../scripts/vulkan_shaders.py")
if(WIN32)
 find_program(_ssx3_vk_glslc NAMES glslc REQUIRED NO_CMAKE_FIND_ROOT_PATH)
 find_program(_ssx3_vk_validator NAMES spirv-val REQUIRED NO_CMAKE_FIND_ROOT_PATH)
 set(_ssx3_vk_include "${SSX3_UCRT64_ROOT}/include")
 set(_ssx3_vk_library "${SSX3_UCRT64_ROOT}/lib/libvulkan-1.dll.a")
 if(NOT EXISTS "${_ssx3_vk_include}/vulkan/vulkan.h" OR NOT EXISTS "${_ssx3_vk_library}")
  message(FATAL_ERROR "Missing Windows Vulkan headers or loader import library in SSX3_UCRT64_ROOT")
 endif()
 set(_ssx3_vk_shader_tools --glslc "${_ssx3_vk_glslc}" --spirv-val "${_ssx3_vk_validator}")
else()
 find_package(Threads REQUIRED)
 set(SSX3_VULKAN_HOST_MANIFEST "" CACHE FILEPATH "Optional native Vulkan SDK audit manifest")
 set(SSX3_VULKAN_HOST_MANIFEST_SHA256 "" CACHE STRING "Expected optional Vulkan SDK audit manifest SHA256")
 # The helper requires historical receipts only for explicitly enabled audits.
 get_filename_component(_ssx3_vk_repo "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
 set(SSX3_VULKAN_HOST_DECLARATION "${_ssx3_vk_repo}/.local/context/vulkan-host.json" CACHE FILEPATH "Local native Vulkan SDK declaration")
 execute_process(COMMAND "${Python3_EXECUTABLE}" "${_ssx3_vk_helper}" host
  --host-declaration "${SSX3_VULKAN_HOST_DECLARATION}"
  --host-manifest "${SSX3_VULKAN_HOST_MANIFEST}"
  --host-manifest-sha256 "${SSX3_VULKAN_HOST_MANIFEST_SHA256}"
  RESULT_VARIABLE _ssx3_vk_host_exit OUTPUT_VARIABLE _ssx3_vk_host ERROR_VARIABLE _ssx3_vk_host_error)
 if(NOT _ssx3_vk_host_exit EQUAL 0)
  message(FATAL_ERROR "Vulkan SDK input refused: ${_ssx3_vk_host_error}")
 endif()
 string(JSON _ssx3_vk_include GET "${_ssx3_vk_host}" vulkan_include)
 string(JSON _ssx3_vk_library GET "${_ssx3_vk_host}" vulkan_library)
 string(JSON _ssx3_vk_hardware_icd GET "${_ssx3_vk_host}" hardware_icd)
 string(JSON _ssx3_vk_glslc GET "${_ssx3_vk_host}" glslc)
 string(JSON _ssx3_vk_validator GET "${_ssx3_vk_host}" spirv_val)
 string(JSON _ssx3_vk_development GET "${_ssx3_vk_host}" development_only)
 set(_ssx3_vk_audit_manifest_dependency)
 if(NOT _ssx3_vk_development AND EXISTS "${SSX3_VULKAN_HOST_MANIFEST}")
  set(_ssx3_vk_audit_manifest_dependency "${SSX3_VULKAN_HOST_MANIFEST}")
 endif()
 set(_ssx3_vk_declaration_dependency "${SSX3_VULKAN_HOST_DECLARATION}")
endif()
add_library(ssx3_vulkan_loader UNKNOWN IMPORTED GLOBAL)
set_target_properties(ssx3_vulkan_loader PROPERTIES IMPORTED_LOCATION "${_ssx3_vk_library}"
 INTERFACE_INCLUDE_DIRECTORIES "${_ssx3_vk_include}")
set(SSX3_VULKAN_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/vulkan")
set(_ssx3_vk_shader_root "${CMAKE_CURRENT_LIST_DIR}/../runtime/shaders/vulkan")
set(_ssx3_vk_shader_inputs
 "${_ssx3_vk_shader_root}/msaa_broadcast.frag"
 "${_ssx3_vk_shader_root}/aa_fxaa.frag"
 "${_ssx3_vk_shader_root}/aa_smaa_edge.frag"
 "${_ssx3_vk_shader_root}/aa_smaa_weights.frag"
 "${_ssx3_vk_shader_root}/aa_smaa_blend.frag"
 "${_ssx3_vk_shader_root}/fxaa_reference.glsl"
 "${_ssx3_vk_shader_root}/smaa_reference.glsl"
 "${_ssx3_vk_shader_root}/native_present.vert"
 "${_ssx3_vk_shader_root}/native_present.frag"
 "${_ssx3_vk_shader_root}/authored_draw.vert"
 "${_ssx3_vk_shader_root}/authored_draw.frag"
 "${_ssx3_vk_shader_root}/authored_draw_lod.frag"
 "${_ssx3_vk_shader_root}/loading_ui.vert"
 "${_ssx3_vk_shader_root}/loading_ui.frag"
 "${_ssx3_vk_shader_root}/runtime_color.vert"
 "${_ssx3_vk_shader_root}/runtime_color.frag"
 "${_ssx3_vk_shader_root}/native_glyph.vert"
 "${_ssx3_vk_shader_root}/native_glyph_common.glsl"
 "${_ssx3_vk_shader_root}/native_vertex_numeric.glsl"
 "${_ssx3_vk_shader_root}/native_fog.glsl"
 "${_ssx3_vk_shader_root}/native_fog_fragment.glsl"
 "${_ssx3_vk_shader_root}/native_patch_basic.vert"
 "${_ssx3_vk_shader_root}/native_wrapped_points.vert"
 "${_ssx3_vk_shader_root}/native_animated_points.vert"
 "${_ssx3_vk_shader_root}/native_particle_color_tracks.vert"
 "${_ssx3_vk_shader_root}/native_particle_color_tracks.frag"
 "${_ssx3_vk_shader_root}/native_weather_points.vert"
 "${_ssx3_vk_shader_root}/native_weather_points.frag"
 "${_ssx3_vk_shader_root}/native_particle_tracks.vert"
 "${_ssx3_vk_shader_root}/native_particle_tracks.frag"
 "${_ssx3_vk_shader_root}/native_patch_surface.frag"
 "${_ssx3_vk_shader_root}/native_patch_surface_blend.frag"
 "${_ssx3_vk_shader_root}/native_patch_detail.frag"
 "${_ssx3_vk_shader_root}/native_patch_reflection.frag"
 "${_ssx3_vk_shader_root}/native_patch_detail_blend.frag"
 "${_ssx3_vk_shader_root}/native_patch_reflection_blend.frag"
 "${_ssx3_vk_shader_root}/native_patch_special.frag"
 "${_ssx3_vk_shader_root}/native_mesh_secondary.vert"
 "${_ssx3_vk_shader_root}/native_mesh_secondary.frag"
 "${_ssx3_vk_shader_root}/native_mesh.vert"
 "${_ssx3_vk_shader_root}/native_mesh_basic.frag"
 "${_ssx3_vk_shader_root}/native_mesh_reflected.frag"
 "${_ssx3_vk_shader_root}/native_mesh_material.glsl"
 "${_ssx3_vk_shader_root}/native_occlusion.vert"
 "${_ssx3_vk_shader_root}/native_occlusion.frag"
 "${_ssx3_vk_shader_root}/native_screen_quad.vert"
 "${_ssx3_vk_shader_root}/native_screen_quad.frag"
 "${_ssx3_vk_shader_root}/native_mesh_strip.vert"
 "${_ssx3_vk_shader_root}/native_mesh_strip.frag"
 "${_ssx3_vk_shader_root}/native_indexed_strip.vert"
 "${_ssx3_vk_shader_root}/native_indexed_strip.frag"
 "${_ssx3_vk_shader_root}/native_grid.vert"
 "${_ssx3_vk_shader_root}/native_grid_standard.frag"
 "${_ssx3_vk_shader_root}/native_grid_reflected.frag"
 "${_ssx3_vk_shader_root}/native_grid_projected.frag"
 "${_ssx3_vk_shader_root}/native_sphere_fog.frag"
 "${_ssx3_vk_shader_root}/native_line_fog.vert"
 "${_ssx3_vk_shader_root}/native_line_fog.frag"
 "${_ssx3_vk_shader_root}/native_sphere.vert"
 "${_ssx3_vk_shader_root}/native_blit.vert"
 "${_ssx3_vk_shader_root}/native_blit.frag"
 "${_ssx3_vk_shader_root}/native_alpha_test.glsl"
 "${_ssx3_vk_shader_root}/native_color.frag"
 "${_ssx3_vk_shader_root}/native_textured.frag")
set(_ssx3_vk_shader_byproducts)
foreach(_shader IN LISTS _ssx3_vk_shader_inputs)
 if(_shader MATCHES "[.](vert|frag)$")
  get_filename_component(_name "${_shader}" NAME)
  list(APPEND _ssx3_vk_shader_byproducts "${SSX3_VULKAN_GENERATED_DIR}/${_name}.spv")
 endif()
endforeach()
foreach(_family surface surface_blend detail reflection detail_blend reflection_blend special)
 if(_family STREQUAL "surface" OR _family STREQUAL "surface_blend" OR _family STREQUAL "special")
  set(_last_disabled 1)
 else()
  set(_last_disabled 3)
 endif()
 foreach(_disabled RANGE 1 ${_last_disabled})
  list(APPEND _ssx3_vk_shader_byproducts
   "${SSX3_VULKAN_GENERATED_DIR}/native_patch_${_family}.frag.disabled${_disabled}.spv")
 endforeach()
endforeach()
add_custom_command(OUTPUT "${SSX3_VULKAN_GENERATED_DIR}/gpu_vulkan_shaders.h"
 "${SSX3_VULKAN_GENERATED_DIR}/artifacts.json"
 BYPRODUCTS ${_ssx3_vk_shader_byproducts}
 COMMAND "${Python3_EXECUTABLE}" "${_ssx3_vk_helper}" prepare
  --out "${SSX3_VULKAN_GENERATED_DIR}" ${_ssx3_vk_shader_tools}
  --host-declaration "${SSX3_VULKAN_HOST_DECLARATION}"
  --host-manifest "${SSX3_VULKAN_HOST_MANIFEST}"
  --host-manifest-sha256 "${SSX3_VULKAN_HOST_MANIFEST_SHA256}"
  DEPENDS "${_ssx3_vk_helper}" "${CMAKE_CURRENT_LIST_DIR}/../scripts/runtime_audit.py"
   "${CMAKE_CURRENT_LIST_DIR}/../scripts/vulkan_host.py"
  "${CMAKE_CURRENT_LIST_DIR}/../dependencies.lock.json" ${_ssx3_vk_declaration_dependency} ${_ssx3_vk_audit_manifest_dependency}
  "${_ssx3_vk_glslc}" "${_ssx3_vk_validator}"
  ${_ssx3_vk_shader_inputs}
 COMMENT "Compile, validate and embed authored and loading UI Vulkan SPIR-V modules" VERBATIM)
add_custom_target(ssx3_vulkan_shaders DEPENDS
 "${SSX3_VULKAN_GENERATED_DIR}/gpu_vulkan_shaders.h"
 "${SSX3_VULKAN_GENERATED_DIR}/artifacts.json")
add_library(ssx3_vulkan_backend STATIC
 "${CMAKE_CURRENT_LIST_DIR}/../runtime/gpu_vulkan_core.c"
 "${CMAKE_CURRENT_LIST_DIR}/../runtime/gpu_vulkan_msaa_broadcast.c"
 "${CMAKE_CURRENT_LIST_DIR}/../runtime/gpu_vulkan_antialias.c"
 "${CMAKE_CURRENT_LIST_DIR}/../runtime/gpu_vulkan_images.c"
 "${CMAKE_CURRENT_LIST_DIR}/../runtime/native_renderer_images.c"
 "${CMAKE_CURRENT_LIST_DIR}/../runtime/native_renderer_clear.c"
 "${CMAKE_CURRENT_LIST_DIR}/../runtime/native_frame_packet.c"
 "${CMAKE_CURRENT_LIST_DIR}/../runtime/native_render_image_version.c"
 "${CMAKE_CURRENT_LIST_DIR}/../runtime/native_render_frame_version.c"
 "${CMAKE_CURRENT_LIST_DIR}/../runtime/native_render_frame_replay.c"
 "${CMAKE_CURRENT_LIST_DIR}/../runtime/gpu_vulkan_draw.c"
 "${CMAKE_CURRENT_LIST_DIR}/../runtime/gpu_vulkan_runtime_draw.c"
 "${CMAKE_CURRENT_LIST_DIR}/../runtime/gpu_vulkan_present.c"
 "${CMAKE_CURRENT_LIST_DIR}/../runtime/gpu_vulkan_present_draw.c"
 "${CMAKE_CURRENT_LIST_DIR}/../runtime/gpu_vulkan_loading_ui.c")
add_dependencies(ssx3_vulkan_backend ssx3_vulkan_shaders)
target_compile_features(ssx3_vulkan_backend PUBLIC c_std_11)
target_compile_options(ssx3_vulkan_backend PRIVATE -fno-strict-aliasing -ffp-contract=off)
if(SSX3_DEBUG_PROBE_OPTIMIZE)
 target_compile_options(ssx3_vulkan_backend PRIVATE "$<$<CONFIG:Debug>:-O2>")
endif()
target_include_directories(ssx3_vulkan_backend PUBLIC
 "${CMAKE_CURRENT_LIST_DIR}/../runtime" "${SSX3_VULKAN_GENERATED_DIR}")
if(WIN32)
 target_include_directories(ssx3_vulkan_backend SYSTEM PRIVATE "${SSX3_UCRT64_ROOT}/include/SDL2")
 target_link_libraries(ssx3_vulkan_backend PUBLIC ssx3_vulkan_loader "${SSX3_UCRT64_ROOT}/lib/libSDL2.dll.a"
  PRIVATE ssx3_native_host)
else()
 target_include_directories(ssx3_vulkan_backend SYSTEM PRIVATE
  "${SSX3_DEPS_PREFIX}/include/SDL2" "${SSX3_DEPS_PREFIX}/include/x86_64-linux-gnu"
  "${SSX3_DEPS_PREFIX}/include")
 if(TARGET PkgConfig::SSX3_NATIVE_SDL)
  set(_ssx3_vk_sdl PkgConfig::SSX3_NATIVE_SDL)
 else()
  set(_ssx3_vk_sdl "${SSX3_DEPS_PREFIX}/lib/x86_64-linux-gnu/libSDL2.so")
 endif()
 target_link_libraries(ssx3_vulkan_backend PUBLIC ssx3_vulkan_loader Threads::Threads m
  ${_ssx3_vk_sdl} PRIVATE ssx3_native_host)
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
 ${_ssx3_vk_audit_manifest_dependency} "${CMAKE_CURRENT_LIST_DIR}/../dependencies.lock.json" ${_ssx3_vk_declaration_dependency})
