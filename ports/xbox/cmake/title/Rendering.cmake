set(display_settings
  "${SSX3_NATIVE_GAME_DIR}/native_terrain_lod.c"
  "${SSX3_NATIVE_GAME_DIR}/native_fe_video_settings.c"
)

set(blit
  "${SSX3_NATIVE_GAME_DIR}/native_blit_producer.c"
)

set(buffers_and_camera
  "${SSX3_NATIVE_GAME_DIR}/native_buffer_group_storage.c"
  "${SSX3_NATIVE_GAME_DIR}/native_buffer_groups.c"
  "${SSX3_NATIVE_GAME_DIR}/native_camera.c"
)

set(draw_commands
  "${SSX3_NATIVE_GAME_DIR}/native_clear_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/native_command_banks.c"
  "${SSX3_NATIVE_GAME_DIR}/native_command_order.c"
  "${SSX3_NATIVE_GAME_DIR}/native_commands.c"
  "${SSX3_NATIVE_GAME_DIR}/native_deferred_owner.c"
  "${SSX3_NATIVE_GAME_DIR}/native_draw_builders.c"
  "${SSX3_NATIVE_GAME_DIR}/native_dynamic_lights.c"
  "${SSX3_NATIVE_GAME_DIR}/native_effect_assets.c"
  "${SSX3_NATIVE_GAME_DIR}/native_effect_assets_load.c"
  "${SSX3_NATIVE_GAME_DIR}/native_effect_geometry.c"
  "${SSX3_NATIVE_GAME_DIR}/native_environment.c"
)

set(fonts_and_frame
  "${SSX3_NATIVE_GAME_DIR}/native_fog.c"
  "${SSX3_NATIVE_GAME_DIR}/native_font_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/native_font_measure.c"
  "${SSX3_NATIVE_GAME_DIR}/native_font_resource.c"
  "${SSX3_NATIVE_GAME_DIR}/native_frame_scene.c"
)

set(fullscreen_blit
  "${SSX3_NATIVE_GAME_DIR}/native_fullscreen_blit.c"
)

set(graphics
  "${SSX3_NATIVE_GAME_DIR}/native_gamma.c"
  "${SSX3_NATIVE_GAME_DIR}/native_geometry_chain_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/native_glyph_owner.c"
  "${SSX3_NATIVE_GAME_DIR}/native_glyph_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/native_graphics_display.c"
  "${SSX3_NATIVE_GAME_DIR}/native_graphics_owner.c"
  "${SSX3_NATIVE_GAME_DIR}/native_graphics_wait.c"
)

set(scene_effects
  "${SSX3_NATIVE_GAME_DIR}/native_game_effect_buckets.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_effect_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/native_gameplay_actor_registry.c"
  "${SSX3_NATIVE_GAME_DIR}/native_gameplay_effect_groups.c"
  "${SSX3_NATIVE_GAME_DIR}/native_grid_effect_groups.c"
  "${SSX3_NATIVE_GAME_DIR}/native_grid_crowd3d.c"
  "${SSX3_NATIVE_GAME_DIR}/native_grid_crowd2d.c"
  "${SSX3_NATIVE_GAME_DIR}/native_crowd2d_animation.c"
  "${SSX3_NATIVE_GAME_DIR}/native_grid_effect_script.c"
  "${SSX3_NATIVE_GAME_DIR}/native_particle_emitter_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/native_wscript_actor_parameters.c"
  "${SSX3_NATIVE_GAME_DIR}/native_gameplay_scene_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/native_gameplay_transition_views.c"
  "${SSX3_NATIVE_GAME_DIR}/native_gameplay_lens_collect.c"
)

set(primitives
  "${SSX3_NATIVE_GAME_DIR}/native_immediate_quads.c"
  "${SSX3_NATIVE_GAME_DIR}/native_indexed_grid_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/native_indexed_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/native_line_producer.c"
)

set(map_and_matrix
  "${SSX3_NATIVE_GAME_DIR}/native_map_textures.c"
  "${SSX3_NATIVE_GAME_DIR}/native_matrix.c"
)

set(occlusion
  "${SSX3_NATIVE_GAME_DIR}/native_occlusion.c"
  "${SSX3_NATIVE_GAME_DIR}/native_occlusion_producer.c"
)

set(primitive_draw
  "${SSX3_NATIVE_GAME_DIR}/native_point_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/native_primitive_decode.c"
  "${SSX3_NATIVE_GAME_DIR}/native_primitive_draw.c"
)

set(renderer
  "${SSX3_NATIVE_GAME_DIR}/native_quad_batch_producer.c"
  "${SSX3_NATIVE_GAME_DIR}/native_quad_shader.c"
  "${SSX3_NATIVE_GAME_DIR}/native_render_flash.c"
  "${SSX3_NATIVE_GAME_DIR}/native_render_state.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_device_services.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_drain.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_frame.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_frame_effects.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_grid_cache.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_grid_scene.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_initial_camera.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_initial_pools.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_initial_raster.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_initial_rotation.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_initial_wrappers.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_initialize.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_matrix.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_owner.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_process.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_process_cleanup.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_process_lights.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_resources.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_settings.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_source.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_targets.c"
  "${SSX3_NATIVE_GAME_DIR}/native_renderer_antialias.c"
  "${SSX3_NATIVE_GAME_DIR}/native_rotated_quad.c"
)

set(sphere
  "${SSX3_NATIVE_GAME_DIR}/native_sphere.c"
)

set(vertex_streams
  "${SSX3_NATIVE_GAME_DIR}/native_stream.c"
  "${SSX3_NATIVE_GAME_DIR}/native_strip_producer.c"
)

set(textures
  "${SSX3_NATIVE_GAME_DIR}/native_texture_collection.c"
  "${SSX3_NATIVE_GAME_DIR}/native_texture_decode.c"
  "${SSX3_NATIVE_GAME_DIR}/native_texture_registry.c"
  "${SSX3_NATIVE_GAME_DIR}/native_texture_table.c"
  "${SSX3_NATIVE_GAME_DIR}/native_texture_update.c"
)
