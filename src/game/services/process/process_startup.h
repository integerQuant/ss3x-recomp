#ifndef SSX3_NATIVE_PROCESS_STARTUP_H
#define SSX3_NATIVE_PROCESS_STARTUP_H

#include "services/process/game_process_input.h"
#include "services/process/process_arguments.h"
#include "rendering/startup/process.h"
#include "services/startup/startup_images.h"
#include "services/startup/startup_screen.h"
struct ssx3_native_game_process_context;

/* Owned by the actual game process. Construct at E0990, then open only at
 * E1C30 after replay publication and renderer/light/geometry construction.
 * This object neither chooses a game state nor enters an execution loop. */
struct ssx3_native_process_startup {
 struct ssx3_native_game_process_context *process_context;
 struct ssx3_native_process_arguments arguments;
 struct ssx3_native_startup_images images;
 struct ssx3_native_startup_screen *screen;
 struct ssx3_native_game_process_input *input;
 struct ssx3_renderer_process *renderer_process;
 struct ssx3_native_game_process_input_result input_result;
 enum ssx3_startup_images_result image_result;
 int native_error;
 unsigned constructed,open_attempted,complete;
};

void ssx3_native_process_startup_construct(struct ssx3_native_process_startup *);
/* E1C30..E1DDA. The source actor owns the process and all publications.
 * argc/argv and executable bytes are borrowed only for this operation.
 * The input and renderer-process owner objects outlive close, including
 * after their contained device/input resources have been retired.
 * The earlier process constructor establishes empty outer state slots;
 * no state or worker may be started until this operation completes.
 * Failure retains real partial owners; it never resumes at another phase. */
int ssx3_native_process_startup_open(struct ssx3_native_process_startup *,
 struct ssx3_native_game_process_input *,struct ssx3_renderer_process *,
 int32_t argc,const char *const *argv,const void *executable,size_t bytes);
/* The renderer has already retired its texture table at the original
 * destruction point. Do not release the five image selectors a second time.
 * All game states/workers and other argument/screen consumers are joined
 * before this final process-owner destruction operation. */
int ssx3_native_process_startup_close(struct ssx3_native_process_startup *);

#endif
