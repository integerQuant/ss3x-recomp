#ifndef SSX3_WINDOWS_FRAME_TRACE_H
#define SSX3_WINDOWS_FRAME_TRACE_H
#include <stdio.h>

int ssx3_windows_frame_trace_start(FILE *);
int ssx3_windows_frame_trace_append(const char *,size_t);
int ssx3_windows_frame_trace_stop(void);

#endif
