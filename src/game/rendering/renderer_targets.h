#ifndef SSX3_NATIVE_RENDERER_TARGETS_H
#define SSX3_NATIVE_RENDERER_TARGETS_H
#include "rendering/renderer_owner.h"
/* Admit the actual native presentation resources. Existing context/resource
 * construction remains an explicit outer migration boundary. No image is
 * allocated, copied, cleared or presented by this admission. */
int ssx3_renderer_default_targets_open(struct ssx3_renderer *);
/* Quiesce real renderer graphics leases and release every partial owner.
 * A failed release preserves its exact field for cleanup retry. */
int ssx3_renderer_default_targets_close(struct ssx3_renderer *);
int ssx3_renderer_live_targets(void *,unsigned,uint32_t,uint32_t);
#endif
