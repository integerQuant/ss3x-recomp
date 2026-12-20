#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "services/errors/diagnostics.h"
#include <errno.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#ifdef _WIN32
#include "platform/windows/path.h"
static wchar_t *path;
static LPTOP_LEVEL_EXCEPTION_FILTER previous;
typedef HANDLE output_file;
#else
#include <dlfcn.h>
#include <execinfo.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <ucontext.h>
#include <unistd.h>
static const int signals[]={SIGABRT,SIGSEGV,SIGBUS,SIGILL,SIGFPE};
static struct sigaction previous[sizeof signals/sizeof *signals];
static unsigned installed;
static int directory;
typedef int output_file;
#endif

enum {history=48,capacity=320};
_Static_assert(ATOMIC_INT_LOCK_FREE==2,"diagnostics require lock-free integers");
static struct record {
 atomic_uint busy;
 unsigned sequence,length;
 char text[capacity];
} records[history];
static atomic_uint enabled,next_record;
static atomic_flag dumping=ATOMIC_FLAG_INIT;
static uintptr_t image;

void ssx3_diagnostic(const char *format,...)
{
 if(!atomic_load(&enabled))return;
 int saved=errno;
 unsigned seq=atomic_fetch_add(&next_record,1);
 struct record *r=&records[seq%history];
 if(!atomic_exchange(&r->busy,1)){
  int n=snprintf(r->text,capacity,"%u %lld ",seq,(long long)time(NULL));
  r->length=0;
  if(n>0&&n<capacity-1){
   va_list args;va_start(args,format);
   int count=vsnprintf(r->text+n,capacity-n,format,args);
   va_end(args);
   if(count>=0){
    unsigned used=count>=capacity-n?capacity-1:(unsigned)(n+count);
    r->text[used++]='\n';r->length=used;r->sequence=seq;
   }
  }
  atomic_store(&r->busy,0);
 }
 errno=saved;
}

static void emit(output_file file,const char *p,unsigned size)
{
 while(size){
#ifdef _WIN32
  DWORD n;
  if(!WriteFile(file,p,size,&n,NULL)||!n)return;
#else
  ssize_t n=write(file,p,size);
  if(n<0&&errno==EINTR)continue;
  if(n<=0)return;
#endif
  p+=n;size-=(unsigned)n;
 }
}
static void number(output_file file,uintptr_t value)
{
 char digits[sizeof value*2];
 for(unsigned i=sizeof digits;i;){digits[--i]="0123456789abcdef"[value&15];value>>=4;}
 emit(file,digits,sizeof digits);
}
#define EMIT(s) emit(file,s,sizeof(s)-1)
static void dump(unsigned code,uintptr_t pc,int fatal)
{
 if(!atomic_load(&enabled)||atomic_flag_test_and_set(&dumping))return;
#ifdef _WIN32
 output_file file=CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,OPEN_ALWAYS,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
 if(file==INVALID_HANDLE_VALUE)return;
 BY_HANDLE_FILE_INFORMATION info;
 if(!GetFileInformationByHandle(file,&info)||info.nNumberOfLinks!=1||
    (info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)||!SetEndOfFile(file)){CloseHandle(file);return;}
 EMIT("ss3x-recomp Windows ");
#else
 output_file file=openat(directory,"crash.log",O_CREAT|O_WRONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK,0600);
 if(file<0)return;
 struct stat st;
 if(fstat(file,&st)||!S_ISREG(st.st_mode)||st.st_nlink!=1||ftruncate(file,0)){close(file);return;}
 EMIT("ss3x-recomp Linux ");
#endif
 if(fatal){EMIT("fatal=0x");}else{EMIT("error=0x");}
 number(file,code);EMIT(" image=0x");number(file,image);EMIT(" pc=0x");number(file,pc);
 EMIT("\nsequence unix_time event\n");
 unsigned end=atomic_load(&next_record);
 for(unsigned i=history;i;i--){
  unsigned seq=end-i;
  struct record *r=&records[seq%history];
  if(atomic_exchange(&r->busy,1))continue;
  if(r->sequence==seq&&r->length)emit(file,r->text,r->length);
  atomic_store(&r->busy,0);
 }
#ifdef _WIN32
 CloseHandle(file);
#else
 close(file);
#endif
}
#undef EMIT

void ssx3_diagnostic_stack(void)
{
 if(!atomic_load(&enabled))return;
 void *frames[12];
#ifdef _WIN32
 int n=CaptureStackBackTrace(1,12,frames,NULL);
#else
 int n=backtrace(frames,12);
#endif
 for(int i=0;i<n;i++)ssx3_diagnostic("frame=%d address=%p",i,frames[i]);
}

#ifdef _WIN32
static LONG WINAPI exception_filter(EXCEPTION_POINTERS *p)
{
 dump(p->ExceptionRecord->ExceptionCode,(uintptr_t)p->ExceptionRecord->ExceptionAddress,1);
 return previous?previous(p):EXCEPTION_CONTINUE_SEARCH;
}
#else
static void fault(int sig,siginfo_t *info,void *context)
{
 (void)info;
 uintptr_t pc=0;
#if defined(__x86_64__)
 pc=(uintptr_t)((ucontext_t *)context)->uc_mcontext.gregs[REG_RIP];
#elif defined(__aarch64__)
 pc=((ucontext_t *)context)->uc_mcontext.pc;
#else
 (void)context;
#endif
 dump((unsigned)sig,pc,1);
 raise(sig);
}
#endif

void ssx3_diagnostics_open(ssx3_host_directory root)
{
 if(!ssx3_host_directory_valid(root)||atomic_load(&enabled))return;
 atomic_flag_clear(&dumping);
 atomic_store(&next_record,0);
 for(unsigned i=0;i<history;i++)records[i].length=0;
#ifdef _WIN32
 if(ssx3_windows_child_path(root,"crash.log",&path))return;
 image=(uintptr_t)GetModuleHandleW(NULL);
 previous=SetUnhandledExceptionFilter(exception_filter);
#else
 directory=root;
 Dl_info module={0};
 if(dladdr(&image,&module))image=(uintptr_t)module.dli_fbase;
 installed=0;
 struct sigaction action={0};
 action.sa_sigaction=fault;action.sa_flags=SA_SIGINFO|SA_RESETHAND;
 sigemptyset(&action.sa_mask);
 for(unsigned i=0;i<sizeof signals/sizeof *signals;i++){
  if(!sigaction(signals[i],NULL,&previous[i])&&previous[i].sa_handler==SIG_DFL&&
     !sigaction(signals[i],&action,NULL))installed|=1u<<i;
 }
#endif
 atomic_store(&enabled,1);
 ssx3_diagnostic("startup");
}

void ssx3_diagnostics_close(int error)
{
 if(!atomic_load(&enabled))return;
 if(error){ssx3_diagnostic("title exit error=%d",error);dump((unsigned)error,0,0);}
 atomic_store(&enabled,0);
#ifdef _WIN32
 SetUnhandledExceptionFilter(previous);
 free(path);path=NULL;
#else
 for(unsigned i=0;i<sizeof signals/sizeof *signals;i++)if(installed&(1u<<i)){
  struct sigaction current;
  if(!sigaction(signals[i],NULL,&current)&&current.sa_sigaction==fault)
   sigaction(signals[i],&previous[i],NULL);
 }
#endif
}
