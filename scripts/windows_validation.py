import _winapi
import ctypes
from ctypes import wintypes
import errno
import msvcrt
import os
import subprocess
import time


class Accounting(ctypes.Structure):
    _fields_ = [('times', ctypes.c_int64 * 4), ('page_faults', wintypes.DWORD),
                ('total_processes', wintypes.DWORD), ('active_processes', wintypes.DWORD),
                ('terminated_processes', wintypes.DWORD)]


class Limits(ctypes.Structure):
    _fields_ = [('process_time', ctypes.c_int64), ('job_time', ctypes.c_int64),
                ('flags', wintypes.DWORD), ('minimum', ctypes.c_size_t),
                ('maximum', ctypes.c_size_t), ('limit', wintypes.DWORD),
                ('affinity', ctypes.c_size_t), ('priority', wintypes.DWORD),
                ('scheduling', wintypes.DWORD)]


class ExtendedLimits(ctypes.Structure):
    _fields_ = [('basic', Limits), ('io', ctypes.c_uint64 * 6),
                ('memory', ctypes.c_size_t * 4)]


kernel = ctypes.WinDLL('kernel32', use_last_error=True)
create_job = kernel.CreateJobObjectW
create_job.restype = wintypes.HANDLE
create_job.argtypes = [ctypes.c_void_p, wintypes.LPCWSTR]
set_job = kernel.SetInformationJobObject
set_job.argtypes = [wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD]
assign_job = kernel.AssignProcessToJobObject
assign_job.argtypes = [wintypes.HANDLE, wintypes.HANDLE]
resume = kernel.ResumeThread
resume.restype = wintypes.DWORD
resume.argtypes = [wintypes.HANDLE]
terminate_job = kernel.TerminateJobObject
terminate_job.argtypes = [wintypes.HANDLE, wintypes.UINT]
query_job = kernel.QueryInformationJobObject
query_job.argtypes = [wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD, ctypes.c_void_p]


def acquire_lock(lock):
    lock.seek(0)
    while True:
        try:
            msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
            return
        except OSError as error:
            if error.errno not in (errno.EACCES, errno.EAGAIN, errno.EDEADLK):
                raise
            time.sleep(0.05)


def start_process(command, cwd, environment, output):
    info = subprocess.STARTUPINFO()
    info.dwFlags = subprocess.STARTF_USESTDHANDLES
    with open(os.devnull, 'rb') as stdin:
        info.hStdInput = msvcrt.get_osfhandle(stdin.fileno())
        info.hStdOutput = info.hStdError = msvcrt.get_osfhandle(output.fileno())
        handles = [info.hStdInput, info.hStdOutput]
        info.lpAttributeList = {'handle_list': handles}
        try:
            for handle in handles:
                os.set_handle_inheritable(handle, True)
            return _winapi.CreateProcess(None, subprocess.list2cmdline(command), None, None,
                                         True, 0x00000004, environment, str(cwd), info)
        finally:
            for handle in handles:
                os.set_handle_inheritable(handle, False)


def stop_job(job):
    if not terminate_job(job, 1):
        raise ctypes.WinError(ctypes.get_last_error())
    accounting = Accounting()
    deadline = time.monotonic() + 10
    while True:
        if not query_job(job, 1, ctypes.byref(accounting), ctypes.sizeof(accounting), None):
            raise ctypes.WinError(ctypes.get_last_error())
        if not accounting.active_processes:
            return
        if time.monotonic() >= deadline:
            raise TimeoutError('Windows validation job did not retire')
        time.sleep(0.02)


def run_windows_stage(command, cwd, environment, output, timeout, resources):
    started = time.monotonic()
    job = create_job(None, None)
    if not job:
        raise ctypes.WinError(ctypes.get_last_error())
    try:
        limits = ExtendedLimits()
        limits.basic.flags = 0x2000
        if not set_job(job, 9, ctypes.byref(limits), ctypes.sizeof(limits)):
            raise ctypes.WinError(ctypes.get_last_error())
        process, thread, pid, _ = start_process(command, cwd, environment, output)
        assigned = False
        monitor = monitoring_error = None
        try:
            if not assign_job(job, process):
                raise ctypes.WinError(ctypes.get_last_error())
            assigned = True
            if resources:
                try:
                    from windows_resources import WindowsResourceMonitor
                    monitor = WindowsResourceMonitor(process, thread, pid, *resources)
                except Exception as error:
                    monitoring_error = str(error)
            if resume(thread) != 1:
                raise ctypes.WinError(ctypes.get_last_error())
            deadline = time.monotonic() + timeout
            if monitor:
                try:
                    monitor.start()
                except Exception as error:
                    monitoring_error = str(error)
            while _winapi.WaitForSingleObject(process, 50) == _winapi.WAIT_TIMEOUT:
                if time.monotonic() >= deadline:
                    raise subprocess.TimeoutExpired(command, timeout)
            code = _winapi.GetExitCodeProcess(process)
        finally:
            try:
                if assigned:
                    stop_job(job)
                else:
                    _winapi.TerminateProcess(process, 1)
                    _winapi.WaitForSingleObject(process, 10000)
            finally:
                try:
                    if monitor:
                        monitor.stop()
                except Exception as error:
                    monitoring_error = str(error)
                finally:
                    _winapi.CloseHandle(thread)
                    _winapi.CloseHandle(process)
    finally:
        _winapi.CloseHandle(job)
    result = {'exit': code, 'elapsed_s': time.monotonic() - started}
    if monitor:
        result['resources'] = monitor.summary
    if monitoring_error is not None:
        result.setdefault('resources', {})['error'] = monitoring_error
    return result
