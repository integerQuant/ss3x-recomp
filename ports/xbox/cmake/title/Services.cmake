set(abort
  "${SSX3_NATIVE_GAME_DIR}/native_abort_console.c"
  "${SSX3_NATIVE_GAME_DIR}/native_abort_text.c"
  "${SSX3_NATIVE_GAME_DIR}/native_abort_texture.c"
)

set(autoload
  "${SSX3_NATIVE_GAME_DIR}/native_autoload_context.c"
  "${SSX3_NATIVE_GAME_DIR}/native_autoload_popup.c"
  "${SSX3_NATIVE_GAME_DIR}/native_autoload_restore.c"
  "${SSX3_NATIVE_GAME_DIR}/native_autoload_state_stream.c"
)

set(game_services
  "${SSX3_NATIVE_GAME_DIR}/native_game_action_owner.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_camera.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_configuration.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_loop.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_mode.c"
  "${SSX3_NATIVE_GAME_DIR}/native_mode_result_records.c"
  "${SSX3_NATIVE_GAME_DIR}/native_mode_result_service.c"
  "${SSX3_NATIVE_GAME_DIR}/native_mode_rank_award.c"
  "${SSX3_NATIVE_GAME_DIR}/native_mode_trophy.c"
  "${SSX3_NATIVE_GAME_DIR}/native_mode_notice.c"
  "${SSX3_NATIVE_GAME_DIR}/native_mode_rival_notice.c"
  "${SSX3_NATIVE_GAME_DIR}/native_mode_pending_notice.c"
  "${SSX3_NATIVE_GAME_DIR}/native_mode_progress_notice.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_mode_selection.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_music.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_process_context.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_process_input.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_random.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_result.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_save_encode.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_save_restore.c"
)

set(game_start
  "${SSX3_NATIVE_GAME_DIR}/native_game_services.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_services_data.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_start_services.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_state_fade.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_state_fade_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/native_game_transition.c"
)

set(process_archive
  "${SSX3_NATIVE_GAME_DIR}/native_outer_process.c"
  "${SSX3_NATIVE_GAME_DIR}/native_owned_archive.c"
)

set(process
  "${SSX3_NATIVE_GAME_DIR}/native_process_arguments.c"
  "${SSX3_NATIVE_GAME_DIR}/native_process_exit_callbacks.c"
  "${SSX3_NATIVE_GAME_DIR}/native_process_graphics.c"
  "${SSX3_NATIVE_GAME_DIR}/native_process_state_retirement.c"
  "${SSX3_NATIVE_GAME_DIR}/native_process_startup.c"
  "${SSX3_NATIVE_GAME_DIR}/native_process_ui.c"
)

set(saves
  "${SSX3_NATIVE_GAME_DIR}/native_save_manager.c"
  "${SSX3_NATIVE_GAME_DIR}/native_save_settings_context.c"
)

set(startup
  "${SSX3_NATIVE_GAME_DIR}/native_startup_archives.c"
  "${SSX3_NATIVE_GAME_DIR}/native_startup_images.c"
  "${SSX3_NATIVE_GAME_DIR}/native_startup_screen.c"
  "${SSX3_NATIVE_GAME_DIR}/native_startup_script_index.c"
  "${SSX3_NATIVE_GAME_DIR}/native_startup_states.c"
)

set(system_manager
  "${SSX3_NATIVE_GAME_DIR}/native_system_manager.c"
)

set(title_entry
  "${SSX3_NATIVE_GAME_DIR}/native_title_entry.c"
)

set(device_startup
  "${SSX3_NATIVE_GAME_DIR}/runtime_sdk_device_worker.c"
  "${SSX3_NATIVE_GAME_DIR}/startup_graphics_device_contract.c"
)
