#include "rendering/startup/graphics_wait.h"
ssx3_native_graphics_outcome ssx3_graphics_join_operation(
 ssx3_startup_native_graphics_producer *producer,ssx3_native_graphics_outcome outcome,
 ssx3_native_graphics_receipt *receipt)
{
 while(!outcome.native_error&&!outcome.cleanup_error&&
   (outcome.code==SSX3_NATIVE_GRAPHICS_TIMEOUT||outcome.code==SSX3_NATIVE_GRAPHICS_BUSY)&&
   ssx3_startup_native_graphics_operation_pending(producer)==1)
  outcome=ssx3_startup_native_graphics_resume(producer,receipt);
 return outcome;
}
