#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <process.h>
#include <stdint.h>
#include <string.h>
#include "platform/windows/frame_trace.h"
#include "services/numeric/renderer_numeric.h"

enum { BLOCK_BYTES=256*1024, WAKE_BYTES=16*1024 };
static SRWLOCK lock=SRWLOCK_INIT;
static CONDITION_VARIABLE data_ready=CONDITION_VARIABLE_INIT,space_ready=CONDITION_VARIABLE_INIT;
static HANDLE worker;
static FILE *output;
static char blocks[2][BLOCK_BYTES];
static size_t used;
static unsigned current,stopping,failed;

static unsigned __stdcall write_frames(void *arg)
{
    (void)arg;
    int numeric=ssx3_native_numeric_thread_init();
    AcquireSRWLockExclusive(&lock);
    if(!numeric)failed=1;
    for(;;){
        while(!used&&!stopping)SleepConditionVariableSRW(&data_ready,&lock,INFINITE,0);
        if(!used)break;
        if(used<WAKE_BYTES&&!stopping)SleepConditionVariableSRW(&data_ready,&lock,4,0);
        size_t bytes=used;
        char *block=blocks[current];
        current^=1;
        used=0;
        WakeAllConditionVariable(&space_ready);
        ReleaseSRWLockExclusive(&lock);
        size_t written=fwrite(block,1,bytes,output);
        AcquireSRWLockExclusive(&lock);
        if(written!=bytes)failed=1;
    }
    ReleaseSRWLockExclusive(&lock);
    return 0;
}

int ssx3_windows_frame_trace_start(FILE *stream)
{
    if(!stream)return 0;
    AcquireSRWLockExclusive(&lock);
    if(worker){ReleaseSRWLockExclusive(&lock);return 0;}
    output=stream;
    used=0;current=stopping=failed=0;
    worker=(HANDLE)_beginthreadex(NULL,0,write_frames,NULL,0,NULL);
    int ok=worker!=NULL;
    ReleaseSRWLockExclusive(&lock);
    return ok;
}

int ssx3_windows_frame_trace_append(const char *row,size_t bytes)
{
    if(!row||bytes>BLOCK_BYTES)return 0;
    AcquireSRWLockExclusive(&lock);
    while(worker&&!stopping&&bytes>BLOCK_BYTES-used)
        SleepConditionVariableSRW(&space_ready,&lock,INFINITE,0);
    if(!worker||stopping){ReleaseSRWLockExclusive(&lock);return 0;}
    size_t before=used;
    memcpy(blocks[current]+used,row,bytes);
    used+=bytes;
    if(!before||(before<WAKE_BYTES&&used>=WAKE_BYTES))WakeConditionVariable(&data_ready);
    ReleaseSRWLockExclusive(&lock);
    return 1;
}

int ssx3_windows_frame_trace_stop(void)
{
    AcquireSRWLockExclusive(&lock);
    if(!worker||stopping){ReleaseSRWLockExclusive(&lock);return 0;}
    stopping=1;
    WakeAllConditionVariable(&space_ready);
    WakeConditionVariable(&data_ready);
    ReleaseSRWLockExclusive(&lock);
    if(WaitForSingleObject(worker,INFINITE)!=WAIT_OBJECT_0)return 0;
    AcquireSRWLockExclusive(&lock);
    int ok=CloseHandle(worker)&&!failed;
    worker=NULL;output=NULL;
    ReleaseSRWLockExclusive(&lock);
    return ok;
}
