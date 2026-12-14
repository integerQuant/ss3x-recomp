#define _POSIX_C_SOURCE 200112L
#include "platform/common/aligned.h"
#include <errno.h>
#include <stdlib.h>
#ifdef _WIN32
#include <malloc.h>
#endif

int ssx3_host_allocate_128(void **out, size_t size)
{
    if (!out || *out || !size) return EINVAL;
#ifdef _WIN32
    void *memory = _aligned_malloc(size, 128);
    if (!memory) return ENOMEM;
    *out = memory;
    return 0;
#else
    return posix_memalign(out, 128, size);
#endif
}

void ssx3_host_release_128(void *memory)
{
#ifdef _WIN32
    _aligned_free(memory);
#else
    free(memory);
#endif
}
