#include "platform/common/thread.h"
#include <stdatomic.h>

static atomic_flag registered = ATOMIC_FLAG_INIT;
static _Thread_local int entry_thread;

int ssx3_host_register_main_thread(void)
{
    if (!entry_thread && atomic_flag_test_and_set(&registered)) return 0;
    entry_thread = 1;
    return 1;
}

int ssx3_host_is_main_thread(void)
{
    return entry_thread;
}
