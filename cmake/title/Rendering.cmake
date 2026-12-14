set(display_settings
  "${SSX3_NATIVE_GAME_DIR}/rendering/terrain_lod.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/fe_video_settings.c"
)

set(blit
  "${SSX3_NATIVE_GAME_DIR}/rendering/blit_producer.c"
)

set(buffers_and_camera
  "${SSX3_NATIVE_GAME_DIR}/rendering/buffer_group_storage.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/buffer_groups.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/camera.c"
)

set(draw_commands
  "${SSX3_NATIVE_GAME_DIR}/rendering/clear_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/command_banks.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/command_order.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/commands.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/deferred_owner.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/draw_builders.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/dynamic_lights.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/effect_assets.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/effect_assets_load.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/effect_geometry.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/environment.c"
)

set(fonts_and_frame
  "${SSX3_NATIVE_GAME_DIR}/rendering/fog.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/font_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/font_measure.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/font_resource.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/frame_scene.c"
)

set(fullscreen_blit
  "${SSX3_NATIVE_GAME_DIR}/rendering/fullscreen_blit.c"
)

set(graphics
  "${SSX3_NATIVE_GAME_DIR}/rendering/gamma.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/geometry_chain_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/glyph_owner.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/glyph_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/graphics_display.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/graphics_owner.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/graphics_wait.c"
)

set(scene_effects
  "${SSX3_NATIVE_GAME_DIR}/rendering/game_effect_buckets.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/game_effect_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/gameplay_actor_registry.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/gameplay_effect_groups.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/grid_effect_groups.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/grid_crowd3d.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/grid_crowd2d.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/crowd2d_animation.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/grid_effect_script.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/particle_emitter_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/wscript_actor_parameters.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/gameplay_scene_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/gameplay_transition_views.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/gameplay_lens_collect.c"
)

set(primitives
  "${SSX3_NATIVE_GAME_DIR}/rendering/immediate_quads.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/indexed_grid_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/indexed_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/line_producer.c"
)

set(map_and_matrix
  "${SSX3_NATIVE_GAME_DIR}/rendering/map_textures.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/matrix.c"
)

set(occlusion
  "${SSX3_NATIVE_GAME_DIR}/rendering/occlusion.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/occlusion_producer.c"
)

set(primitive_draw
  "${SSX3_NATIVE_GAME_DIR}/rendering/point_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/primitive_decode.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/primitive_draw.c"
)

set(renderer
  "${SSX3_NATIVE_GAME_DIR}/rendering/quad_batch_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/render_flash.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/render_state.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_device_services.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_drain.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_frame.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_frame_effects.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_grid_cache.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_grid_scene.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_initial_camera.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_initial_pools.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_initial_raster.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_initial_rotation.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_initial_wrappers.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_initialize.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_matrix.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_owner.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_process.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_process_cleanup.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_process_lights.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_resources.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_settings.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_source.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_targets.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/renderer_antialias.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/rotated_quad.c"
)

set(sphere
  "${SSX3_NATIVE_GAME_DIR}/rendering/sphere.c"
)

set(vertex_streams
  "${SSX3_NATIVE_GAME_DIR}/rendering/stream.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/strip_producer.c"
)

set(textures
  "${SSX3_NATIVE_GAME_DIR}/rendering/texture_collection.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/texture_decode.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/texture_registry.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/texture_table.c"
  "${SSX3_NATIVE_GAME_DIR}/rendering/texture_update.c"
)
