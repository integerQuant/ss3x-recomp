set(display_settings
  "${SSX3_NATIVE_GAME_DIR}/rendering/scene/terrain_lod.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/display/fe_video_settings.c"
)

set(blit
  "${SSX3_NATIVE_GAME_DIR}/rendering/commands/blit_producer.c"
)

set(buffers_and_camera
  "${SSX3_NATIVE_GAME_DIR}/rendering/buffers/buffer_group_storage.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/buffers/buffer_groups.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/scene/camera.c"
)

set(draw_commands
  "${SSX3_NATIVE_GAME_DIR}/rendering/commands/clear_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/commands/command_banks.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/commands/command_order.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/commands/commands.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/commands/deferred_owner.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/commands/draw_builders.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/scene/dynamic_lights.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/effects/effect_assets.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/effects/effect_assets_load.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/effects/effect_geometry.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/scene/environment.c"
)

set(fonts_and_frame
  "${SSX3_NATIVE_GAME_DIR}/rendering/scene/fog.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/fonts/font_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/fonts/font_measure.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/fonts/font_resource.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/frames/frame_scene.c"
)

set(fullscreen_blit
  "${SSX3_NATIVE_GAME_DIR}/rendering/buffers/fullscreen_blit.c"
)

set(graphics
  "${SSX3_NATIVE_GAME_DIR}/rendering/display/gamma.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/commands/geometry_chain_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/fonts/glyph_owner.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/fonts/glyph_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/display/graphics_display.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/startup/graphics_owner.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/startup/graphics_wait.c"
)

set(scene_effects
  "${SSX3_NATIVE_GAME_DIR}/rendering/effects/game_effect_buckets.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/effects/game_effect_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/frames/gameplay_actor_registry.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/frames/gameplay_effect_groups.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/scene/grid_effect_groups.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/scene/grid_crowd3d.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/scene/grid_crowd2d.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/scene/crowd2d_animation.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/scene/grid_effect_script.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/effects/particle_emitter_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/scene/wscript_actor_parameters.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/frames/gameplay_scene_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/frames/gameplay_transition_views.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/frames/gameplay_lens_collect.c"
)

set(primitives
  "${SSX3_NATIVE_GAME_DIR}/rendering/geometry/immediate_quads.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/commands/indexed_grid_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/commands/indexed_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/commands/line_producer.c"
)

set(map_and_matrix
  "${SSX3_NATIVE_GAME_DIR}/rendering/textures/map_textures.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer/matrix.c"
)

set(occlusion
  "${SSX3_NATIVE_GAME_DIR}/rendering/scene/occlusion.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/scene/occlusion_producer.c"
)

set(primitive_draw
  "${SSX3_NATIVE_GAME_DIR}/rendering/geometry/point_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/geometry/primitive_decode.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/geometry/primitive_draw.c"
)

set(renderer
  "${SSX3_NATIVE_GAME_DIR}/rendering/commands/quad_batch_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/effects/render_flash.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer/render_state.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer/device_services.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/frames/drain.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/frames/frame.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/frames/frame_effects.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer/grid_cache.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer/grid_scene.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/startup/initial_camera.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/startup/initial_pools.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/startup/initial_raster.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/startup/initial_rotation.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/startup/initial_wrappers.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/startup/initialize.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer/matrix_math.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer/owner.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/startup/process.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/startup/process_cleanup.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/startup/process_lights.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer/resources.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/display/settings.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/frames/source.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/buffers/targets.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/display/antialias.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/geometry/rotated_quad.c"
)

set(sphere
  "${SSX3_NATIVE_GAME_DIR}/rendering/geometry/sphere.c"
)

set(vertex_streams
  "${SSX3_NATIVE_GAME_DIR}/rendering/geometry/stream.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/commands/strip_producer.c"
)

set(textures
  "${SSX3_NATIVE_GAME_DIR}/rendering/textures/texture_collection.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/textures/texture_decode.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/textures/texture_registry.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/textures/texture_table.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/textures/texture_update.c"
)
