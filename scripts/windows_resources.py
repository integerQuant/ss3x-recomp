import _winapi
import ctypes as c
from ctypes import wintypes as w
import math
import os
import time
from resource_monitor import NativeResourceMonitor


class Memory(c.Structure):
    _fields_ = [('size', w.DWORD), ('faults', w.DWORD)] + [
        (name, c.c_size_t) for name in ('peak_rss', 'rss', 'peak_paged', 'paged',
                                        'peak_nonpaged', 'nonpaged', 'commit', 'peak_commit', 'private')]


class ThreadEntry(c.Structure):
    _fields_ = [(name, w.DWORD) for name in ('size', 'usage', 'tid', 'pid', 'priority', 'delta', 'flags')]


class Value(c.Structure):
    _fields_ = [('status', w.DWORD), ('value', c.c_double)]


class CounterItem(c.Structure):
    _fields_ = [('name', w.LPWSTR), ('value', Value)]


def api(lib, name, returns, *args):
    function = getattr(lib, name)
    function.argtypes = args
    function.restype = returns
    return function


def checked(value):
    if not value:
        raise c.WinError(c.get_last_error())
    return value


kernel = c.WinDLL('kernel32', use_last_error=True)
image_name = api(kernel, 'QueryFullProcessImageNameW', w.BOOL, w.HANDLE, w.DWORD, w.LPWSTR, w.LPDWORD)
process_times = api(kernel, 'GetProcessTimes', w.BOOL, w.HANDLE, *([c.POINTER(c.c_uint64)] * 4))
thread_times = api(kernel, 'GetThreadTimes', w.BOOL, w.HANDLE, *([c.POINTER(c.c_uint64)] * 4))
memory_info = api(c.WinDLL('psapi', use_last_error=True), 'GetProcessMemoryInfo',
                  w.BOOL, w.HANDLE, c.POINTER(Memory), w.DWORD)
io_info = api(kernel, 'GetProcessIoCounters', w.BOOL, w.HANDLE, c.POINTER(c.c_uint64))
handle_count = api(kernel, 'GetProcessHandleCount', w.BOOL, w.HANDLE, w.LPDWORD)
snapshot = api(kernel, 'CreateToolhelp32Snapshot', w.HANDLE, w.DWORD, w.DWORD)
thread_first = api(kernel, 'Thread32First', w.BOOL, w.HANDLE, c.POINTER(ThreadEntry))
thread_next = api(kernel, 'Thread32Next', w.BOOL, w.HANDLE, c.POINTER(ThreadEntry))


def threads(pid):
    handle = snapshot(4, 0)
    if handle == w.HANDLE(-1).value:
        raise c.WinError(c.get_last_error())
    try:
        entry = ThreadEntry(size=c.sizeof(ThreadEntry))
        more = thread_first(handle, c.byref(entry))
        count = 0
        while more:
            if entry.size >= 16 and entry.pid == pid:
                count += 1
            entry.size = c.sizeof(entry)
            more = thread_next(handle, c.byref(entry))
        if c.get_last_error() != 18:
            raise c.WinError(c.get_last_error())
        return count
    finally:
        _winapi.CloseHandle(handle)


class GpuCounters:
    paths = {
        'dedicated_bytes': r'\GPU Process Memory(*)\Dedicated Usage',
        'shared_bytes': r'\GPU Process Memory(*)\Shared Usage',
        'engine_busy_percent': r'\GPU Engine(*)\Utilization Percentage',
    }

    def __init__(self, pid, summary):
        self.prefix = f'pid_{pid}_'
        self.summary = summary
        self.counters = {}
        pdh = c.WinDLL('pdh')
        open_query = api(pdh, 'PdhOpenQueryW', w.DWORD, w.LPCWSTR, c.c_size_t, w.PHANDLE)
        add = api(pdh, 'PdhAddEnglishCounterW', w.DWORD, w.HANDLE, w.LPCWSTR, c.c_size_t, w.PHANDLE)
        self.collect = api(pdh, 'PdhCollectQueryData', w.DWORD, w.HANDLE)
        self.array = api(pdh, 'PdhGetFormattedCounterArrayW', w.DWORD, w.HANDLE, w.DWORD,
                         w.LPDWORD, w.LPDWORD, c.c_void_p)
        self.close_query = api(pdh, 'PdhCloseQuery', w.DWORD, w.HANDLE)
        self.query = w.HANDLE()
        status = open_query(None, 0, c.byref(self.query))
        if status:
            raise OSError(f'PdhOpenQueryW failed 0x{status:08x}')
        try:
            for name, path in self.paths.items():
                counter = w.HANDLE()
                status = add(self.query, path, 0, c.byref(counter))
                if status:
                    self.error(name, status)
                else:
                    self.counters[name] = counter
        except BaseException:
            self.close()
            raise

    def error(self, name, status):
        self.summary.setdefault('gpu_counter_errors', {})[name] = f'0x{status:08x}'

    def values(self, name, handle):
        size, count = w.DWORD(), w.DWORD()
        for _ in range(3):
            buffer = c.create_string_buffer(size.value) if size.value else None
            status = self.array(handle, 0x200 | 0x8000, c.byref(size), c.byref(count), buffer)
            if status == 0x800007d2:
                continue
            if status:
                break
            if not count.value:
                return {}
            if buffer is None or count.value * c.sizeof(CounterItem) > len(buffer):
                raise ValueError('Invalid GPU counter result size')
            result = {}
            for row in (CounterItem * count.value).from_buffer(buffer):
                if not row.name or not row.name.startswith(self.prefix):
                    continue
                value = row.value.value
                if row.value.status in (0, 1) and math.isfinite(value) and value >= 0:
                    result[row.name] = value if name == 'engine_busy_percent' else int(value)
            return result
        self.error(name, status)
        return {}

    def sample(self):
        if not self.counters:
            return {}
        status = self.collect(self.query)
        if status:
            self.error('collect', status)
            return {}
        return {name: self.values(name, counter) for name, counter in self.counters.items()}

    def close(self):
        status = self.close_query(self.query)
        if status:
            self.error('close', status)


class WindowsResourceMonitor(NativeResourceMonitor):
    def __init__(self, process, primary, pid, binary, output):
        super().__init__(pid, binary, output)
        self.process = process
        self.primary = primary
        self.wine = hasattr(c.WinDLL('ntdll'), 'wine_get_version')
        self.gpu = None
        self.summary = {'samples': 0, 'peak_sampled_rss_bytes': None, 'peak_reported_rss_bytes': None,
                        'peak_private_bytes': None, 'peak_gpu_bytes': {}}
        if self.wine:
            self.summary['unavailable'] = ['process_cpu', 'private_commit', 'page_faults', 'handles', 'io']
            self.summary['gpu_error'] = 'WDDM counters unavailable under Wine'
        size = w.DWORD(32768)
        path = c.create_unicode_buffer(size.value)
        try:
            checked(image_name(process, 0, path, c.byref(size)))
            if not os.path.samefile(path.value, self.binary):
                raise ValueError('Command image does not match the selected executable')
        except (OSError, ValueError) as error:
            self.summary['error'] = str(error)
            self.stop_event.set()

    def schema(self):
        return {'kind': 'resource_schema', 'version': 1, 'pid': self.pid, 'binary': self.binary,
                'interval_s': 0.5, 'scope': 'Windows command process handle with matching image',
                'gpu_scope': 'Optional WDDM counters by PID and adapter or engine instance',
                'memory_note': 'RSS is working set. Private commit and GPU regions may overlap.',
                'timing_note': 'Kernel and user time in 100 ns units. Utilization uses intervals.',
                'platform': 'wine' if self.wine else 'windows'}

    def run(self):
        try:
            super().run()
        finally:
            if self.gpu:
                self.gpu.close()

    def sample(self):
        if _winapi.WaitForSingleObject(self.process, 0) != _winapi.WAIT_TIMEOUT:
            self.stop_event.set()
            return
        times = [c.c_uint64() for _ in range(4)]
        memory = Memory(size=c.sizeof(Memory))
        now = time.monotonic()
        checked(memory_info(self.process, c.byref(memory), memory.size))
        item = {'kind': 'resource_sample', 'pid': self.pid, 'monotonic': now, 'wall_time': time.time(),
                'ticks_per_second': 10000000, 'rss_bytes': memory.rss, 'rss_peak_bytes': memory.peak_rss}
        if thread_times(self.primary, *(c.byref(value) for value in times)):
            item['primary_thread_cpu_ticks'] = times[2].value + times[3].value
        if not self.wine:
            checked(process_times(self.process, *(c.byref(value) for value in times)))
            item.update(cpu_ticks=times[2].value + times[3].value, private_bytes=memory.private,
                        page_faults=memory.faults)
            handles = w.DWORD()
            if handle_count(self.process, c.byref(handles)):
                item['handles'] = handles.value
            io = (c.c_uint64 * 6)()
            if io_info(self.process, io):
                item.update(read_bytes=io[3], write_bytes=io[4], other_io_bytes=io[5])
        if self.previous and now > self.previous['monotonic']:
            elapsed = now - self.previous['monotonic']
            for prefix in ('', 'primary_thread_'):
                key = prefix + 'cpu_ticks'
                if key in item and key in self.previous and item[key] >= self.previous[key]:
                    item[prefix + 'cpu_core_equivalents'] = (item[key] - self.previous[key]) / 10000000 / elapsed
        self.previous = item
        try:
            item['threads'] = threads(self.pid)
        except OSError as error:
            self.summary['thread_error'] = str(error)
        try:
            if not self.gpu and 'gpu_error' not in self.summary:
                self.gpu = GpuCounters(self.pid, self.summary)
            if self.gpu:
                item['gpu'] = self.gpu.sample()
        except (AttributeError, OSError, ValueError) as error:
            self.summary['gpu_error'] = str(error)
            if self.gpu:
                self.gpu.close()
                self.gpu = None
        if _winapi.WaitForSingleObject(self.process, 0) != _winapi.WAIT_TIMEOUT:
            return
        self.summary['samples'] += 1
        for key, source in (('peak_sampled_rss_bytes', 'rss_bytes'), ('peak_reported_rss_bytes', 'rss_peak_bytes'),
                            ('peak_private_bytes', 'private_bytes')):
            if source in item:
                self.summary[key] = max(self.summary[key] or 0, item[source])
        for name, values in item.get('gpu', {}).items():
            if name.endswith('_bytes') and values:
                peaks = self.summary['peak_gpu_bytes'].setdefault(name, {})
                for instance, value in values.items():
                    peaks[instance] = max(peaks.get(instance, 0), value)
        self.write(item)
