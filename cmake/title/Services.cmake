set(abort
  "${SSX3_NATIVE_GAME_DIR}/services/abort_console.c"
  "${SSX3_NATIVE_GAME_DIR}/services/abort_text.c"
  "${SSX3_NATIVE_GAME_DIR}/services/abort_texture.c"
)

set(autoload
  "${SSX3_NATIVE_GAME_DIR}/services/autoload_context.c"
  "${SSX3_NATIVE_GAME_DIR}/services/autoload_popup.c"
  "${SSX3_NATIVE_GAME_DIR}/services/autoload_restore.c"
  "${SSX3_NATIVE_GAME_DIR}/services/autoload_state_stream.c"
)

set(game_services
  "${SSX3_NATIVE_GAME_DIR}/services/game_action_owner.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game_camera.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game_configuration.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game_loop.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game_mode.c"
  "${SSX3_NATIVE_GAME_DIR}/services/mode_result_records.c"
  "${SSX3_NATIVE_GAME_DIR}/services/mode_result_service.c"
  "${SSX3_NATIVE_GAME_DIR}/services/mode_rank_award.c"
  "${SSX3_NATIVE_GAME_DIR}/services/mode_trophy.c"
  "${SSX3_NATIVE_GAME_DIR}/services/mode_notice.c"
  "${SSX3_NATIVE_GAME_DIR}/services/mode_rival_notice.c"
  "${SSX3_NATIVE_GAME_DIR}/services/mode_pending_notice.c"
  "${SSX3_NATIVE_GAME_DIR}/services/mode_progress_notice.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game_mode_selection.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game_music.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game_process_context.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game_process_input.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game_random.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game_result.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game_save_encode.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game_save_restore.c"
)

set(game_start
  "${SSX3_NATIVE_GAME_DIR}/services/game_services.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game_services_data.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game_start_services.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game_state_fade.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game_state_fade_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game_transition.c"
)

set(process_archive
  "${SSX3_NATIVE_GAME_DIR}/services/outer_process.c"
  "${SSX3_NATIVE_GAME_DIR}/services/owned_archive.c"
)

set(process
  "${SSX3_NATIVE_GAME_DIR}/services/process_arguments.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process_exit_callbacks.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process_state_retirement.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process_startup.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process_ui.c"
)

set(saves
  "${SSX3_NATIVE_GAME_DIR}/services/save_manager.c"
  "${SSX3_NATIVE_GAME_DIR}/services/save_settings_context.c"
)

set(startup
  "${SSX3_NATIVE_GAME_DIR}/services/startup_archives.c"
  "${SSX3_NATIVE_GAME_DIR}/services/startup_images.c"
  "${SSX3_NATIVE_GAME_DIR}/services/startup_screen.c"
  "${SSX3_NATIVE_GAME_DIR}/services/startup_script_index.c"
  "${SSX3_NATIVE_GAME_DIR}/services/startup_states.c"
)

set(system_manager
  "${SSX3_NATIVE_GAME_DIR}/services/system_manager.c"
)

set(title_entry
  "${SSX3_NATIVE_GAME_DIR}/services/title_entry.c"
)
