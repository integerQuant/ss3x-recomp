#ifndef SSX3_HOST_CONDITION_H
#define SSX3_HOST_CONDITION_H
#include <pthread.h>
#include "platform/common/time.h"

int ssx3_host_condition_init(pthread_cond_t *);
int ssx3_host_condition_clock(pthread_condattr_t *);
int ssx3_host_condition_wait_until(pthread_cond_t *, pthread_mutex_t *, const struct timespec *);

#endif
