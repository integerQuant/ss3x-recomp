#ifndef SSX3_DIAGNOSTICS_H
#define SSX3_DIAGNOSTICS_H
#include "platform/common/directory.h"

void ssx3_diagnostics_open(ssx3_host_directory root);
void ssx3_diagnostics_close(int error);
void ssx3_diagnostic(const char *format,...) __attribute__((format(printf,1,2)));
void ssx3_diagnostic_stack(void);
#endif
