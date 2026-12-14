import json
import os
from pathlib import Path
import threading
import time


def fields(text):
    return {key.strip(): value.strip() for line in text.splitlines()
            if ':' in line for key, value in [line.split(':', 1)]}


def quantity(value, units):
    parts = value.split()
    if len(parts) not in (1, 2) or not parts[0].isdigit():
        return None
    factor = units.get(parts[1] if len(parts) == 2 else '')
    return int(parts[0]) * factor if factor is not None else None


def drm_clients(directory):
    clients = {}
    try:
        files = list(directory.iterdir())
    except OSError:
        return []
    for file in files:
        try:
            values = fields(file.read_text())
        except (OSError, UnicodeError):
            continue
        if 'drm-driver' not in values or 'drm-client-id' not in values:
            continue
        device = values.get('drm-pdev', '')
        identity = (values['drm-driver'], device, values['drm-client-id'])
        if identity in clients:
            continue
        client = {'device': device, 'client_id': values['drm-client-id'],
                  'driver': values['drm-driver'], 'memory_bytes': {},
                  'engine_time_ns': {}, 'engine_capacity': {}}
        for key, value in values.items():
            if key.startswith(('drm-total-', 'drm-shared-', 'drm-resident-',
                               'drm-memory-', 'drm-purgeable-', 'drm-active-')):
                parsed = quantity(value, {'': 1, 'KiB': 1024, 'MiB': 1024 * 1024})
                if parsed is not None:
                    client['memory_bytes'][key] = parsed
            elif key.startswith('drm-engine-capacity-'):
                parsed = quantity(value, {'': 1})
                if parsed:
                    client['engine_capacity'][key[20:]] = parsed
            elif key.startswith('drm-engine-'):
                parsed = quantity(value, {'ns': 1})
                if parsed is not None:
                    client['engine_time_ns'][key[11:]] = parsed
        clients[identity] = client
    return list(clients.values())


class NativeResourceMonitor:
    def __init__(self, pid, binary, output):
        self.pid = pid
        self.binary = str(Path(binary).resolve())
        self.output = output
        self.stop_event = threading.Event()
        self.thread = None
        self.identity = None
        self.previous = None
        self.engine_peaks = {}
        self.summary = {'samples': 0, 'peak_sampled_rss_bytes': None,
                        'peak_reported_rss_bytes': None, 'peak_sampled_swap_bytes': None,
                        'peak_sampled_client_resident_bytes': {}}

    def write(self, value):
        try:
            self.output.write(json.dumps(value) + '\n')
            self.output.flush()
        except (OSError, ValueError) as error:
            self.summary['error'] = str(error)
            self.stop_event.set()

    def schema(self):
        return {'kind': 'resource_schema', 'version': 1, 'pid': self.pid,
                    'binary': self.binary, 'interval_s': 0.5,
                    'scope': 'command PID while its executable matches the selected target',
                    'gpu_scope': 'deduplicated DRM clients; optional driver fields',
                    'memory_note': 'RSS/GPU regions and shared client buffers may overlap; do not sum them',
                    'timing_note': 'interval CPU/engine activity, not per-frame duration'}

    def start(self):
        self.write(self.schema())
        try:
            self.thread = threading.Thread(target=self.run, daemon=True)
            self.thread.start()
        except RuntimeError as error:
            self.summary['error'] = str(error)
            self.thread = None

    def sample(self):
        root = Path('/proc') / str(self.pid)
        try:
            if os.readlink(root / 'exe') != self.binary:
                return
            stat = (root / 'stat').read_text().rsplit(')', 1)[1].split()
            identity = stat[19]
            if self.identity is not None and self.identity != identity:
                return
            self.identity = identity
            values = fields((root / 'status').read_text())
            now = time.monotonic()
            ticks = int(stat[11]) + int(stat[12])
            item = {'kind': 'resource_sample', 'monotonic': now,
                    'wall_time': time.time(), 'pid': self.pid,
                    'cpu_ticks': ticks, 'ticks_per_second': os.sysconf('SC_CLK_TCK')}
            for source, destination in [('VmRSS', 'rss_bytes'), ('VmHWM', 'rss_peak_bytes'),
                                        ('VmSwap', 'swap_bytes'), ('VmSize', 'virtual_bytes'),
                                        ('RssAnon', 'anonymous_bytes'), ('RssFile', 'file_bytes'),
                                        ('RssShmem', 'shared_bytes')]:
                if source in values:
                    value = quantity(values[source], {'kB': 1024})
                    if value is not None:
                        item[destination] = value
            if self.previous is not None:
                elapsed = now - self.previous[0]
                item['cpu_core_equivalents'] = max(0, ticks - self.previous[1]) / item['ticks_per_second'] / elapsed
            item['threads'] = int(values.get('Threads', '0'))
            item['drm_clients'] = drm_clients(root / 'fdinfo')
            for client in item['drm_clients']:
                key = (client['device'], client['client_id'])
                for engine, value in client['engine_time_ns'].items():
                    prior = self.engine_peaks.get((key, engine))
                    if prior is not None:
                        capacity = client['engine_capacity'].get(engine, 1)
                        client.setdefault('engine_busy_percent', {})[engine] = 100 * max(0, value - prior[0]) / ((now - prior[1]) * 1e9 * capacity)
                    self.engine_peaks[(key, engine)] = (max(value, prior[0] if prior else 0), now)
            again = (root / 'stat').read_text().rsplit(')', 1)[1].split()
            if again[19] != identity:
                return
        except (OSError, ValueError, IndexError, UnicodeError):
            return
        self.previous = (now, ticks)
        self.summary['samples'] += 1
        for source, destination in [('rss_bytes', 'peak_sampled_rss_bytes'),
                                    ('rss_peak_bytes', 'peak_reported_rss_bytes'),
                                    ('swap_bytes', 'peak_sampled_swap_bytes')]:
            if source in item:
                self.summary[destination] = max(self.summary[destination] or 0, item[source])
        resident = {}
        for client in item['drm_clients']:
            memory = client['memory_bytes']
            regions = {key[len('drm-resident-'):] for key in memory if key.startswith('drm-resident-')}
            if client['driver'] == 'amdgpu':
                regions.update(key[len('drm-memory-'):] for key in memory if key.startswith('drm-memory-'))
            for region in regions:
                key = client['driver'] + '/' + client['device'] + '/' + client['client_id'] + '/' + region
                value = memory.get('drm-resident-' + region, memory.get('drm-memory-' + region, 0))
                resident[key] = resident.get(key, 0) + value
        for key, value in resident.items():
            peaks = self.summary['peak_sampled_client_resident_bytes']
            peaks[key] = max(peaks.get(key, 0), value)
        self.write(item)

    def run(self):
        while not self.stop_event.is_set():
            try:
                self.sample()
            except Exception as error:
                self.summary['error'] = str(error)
                break
            self.stop_event.wait(0.5)

    def stop(self):
        self.stop_event.set()
        if self.thread is not None:
            self.thread.join()
        self.write({'kind': 'resource_summary', **self.summary})
