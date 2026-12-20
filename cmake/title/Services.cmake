set(abort
  "${SSX3_NATIVE_GAME_DIR}/services/errors/diagnostics.c"
  "${SSX3_NATIVE_GAME_DIR}/services/errors/abort_console.c"
  "${SSX3_NATIVE_GAME_DIR}/services/errors/abort_text.c"
  "${SSX3_NATIVE_GAME_DIR}/services/errors/abort_texture.c"
)

set(autoload
  "${SSX3_NATIVE_GAME_DIR}/services/saves/autoload_context.c"
  "${SSX3_NATIVE_GAME_DIR}/services/saves/autoload_popup.c"
  "${SSX3_NATIVE_GAME_DIR}/services/saves/autoload_restore.c"
  "${SSX3_NATIVE_GAME_DIR}/services/saves/autoload_state_stream.c"
)

set(game_services
  "${SSX3_NATIVE_GAME_DIR}/services/game/game_action_owner.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game/game_camera.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game/game_configuration.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process/game_loop.c"
  "${SSX3_NATIVE_GAME_DIR}/services/modes/game_mode.c"
  "${SSX3_NATIVE_GAME_DIR}/services/modes/mode_result_records.c"
  "${SSX3_NATIVE_GAME_DIR}/services/modes/mode_result_service.c"
  "${SSX3_NATIVE_GAME_DIR}/services/modes/mode_rank_award.c"
  "${SSX3_NATIVE_GAME_DIR}/services/modes/mode_trophy.c"
  "${SSX3_NATIVE_GAME_DIR}/services/modes/mode_notice.c"
  "${SSX3_NATIVE_GAME_DIR}/services/modes/mode_rival_notice.c"
  "${SSX3_NATIVE_GAME_DIR}/services/modes/mode_pending_notice.c"
  "${SSX3_NATIVE_GAME_DIR}/services/modes/mode_progress_notice.c"
  "${SSX3_NATIVE_GAME_DIR}/services/modes/game_mode_selection.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game/game_music.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process/game_process_context.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process/game_process_input.c"
  "${SSX3_NATIVE_GAME_DIR}/services/numeric/game_random.c"
  "${SSX3_NATIVE_GAME_DIR}/services/modes/game_result.c"
  "${SSX3_NATIVE_GAME_DIR}/services/saves/game_save_encode.c"
  "${SSX3_NATIVE_GAME_DIR}/services/saves/game_save_restore.c"
)

set(game_start
  "${SSX3_NATIVE_GAME_DIR}/services/game/game_services.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game/profile.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game/replay.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game/game_services_data.c"
  "${SSX3_NATIVE_GAME_DIR}/services/game/game_start_services.c"
  "${SSX3_NATIVE_GAME_DIR}/services/modes/game_state_fade.c"
  "${SSX3_NATIVE_GAME_DIR}/services/modes/game_state_fade_draw.c"
  "${SSX3_NATIVE_GAME_DIR}/services/modes/game_transition.c"
)

set(process_archive
  "${SSX3_NATIVE_GAME_DIR}/services/process/outer_process.c"
  "${SSX3_NATIVE_GAME_DIR}/services/io/owned_archive.c"
)

set(process
  "${SSX3_NATIVE_GAME_DIR}/services/process/process_arguments.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process/process_exit_callbacks.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process/process_state_retirement.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process/process_startup.c"
  "${SSX3_NATIVE_GAME_DIR}/services/process/process_ui.c"
)

set(saves
  "${SSX3_NATIVE_GAME_DIR}/services/saves/autosave.c"
  "${SSX3_NATIVE_GAME_DIR}/services/saves/save_manager.c"
  "${SSX3_NATIVE_GAME_DIR}/services/saves/save_settings_context.c"
)

set(startup
  "${SSX3_NATIVE_GAME_DIR}/services/startup/startup_archives.c"
  "${SSX3_NATIVE_GAME_DIR}/services/startup/startup_images.c"
  "${SSX3_NATIVE_GAME_DIR}/services/startup/startup_screen.c"
  "${SSX3_NATIVE_GAME_DIR}/services/startup/startup_script_index.c"
  "${SSX3_NATIVE_GAME_DIR}/services/startup/startup_states.c"
)

set(system_manager
  "${SSX3_NATIVE_GAME_DIR}/services/process/system_manager.c"
)

set(title_entry
  "${SSX3_NATIVE_GAME_DIR}/services/startup/title_entry.c"
)
