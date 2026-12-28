import argparse
import bisect
import csv
import io
import json
import math
from pathlib import Path
import re
import struct


DIAGNOSTICS = {
    'NATIVE_GPU_TIMING': 'gpu-batches',
    'NATIVE_WASAPI': 'wasapi', 'NATIVE_VIDEO_APPLY': 'display-changes',
    'NATIVE_VIDEO_CHOICE': 'render-choices', 'NATIVE_FRAME_PACING': 'frame-pacing',
    'NATIVE_STEP_INPUT': 'step-input', 'NATIVE_POSE_DRAW': 'pose-draw',
    'NATIVE_MODE4_CONTACT': 'mode4-contact', 'NATIVE_PAD_RATE': 'pad-rate',
}

KINDS = {
    *DIAGNOSTICS,
    'NATIVE_SOURCE_FRAME', 'NATIVE_PRESENT_TIMING', 'NATIVE_RENDERER_FRAME',
    'NATIVE_LOOP_FRAME', 'NATIVE_SCENE_FRAME', 'NATIVE_COURSE_MARKER',
    'NATIVE_GPU_TIMING_TOTALS', 'NATIVE_DRAW_POLICY', 'NATIVE_GRAPHICS_COUNTS',
    'NATIVE_IMAGE_TOTALS', 'NATIVE_CAMERA_CLEAR',
}

GRAPHICS_COUNTERS = ('batches', 'packets', 'other', 'capacity', 'target', 'eviction',
                     'image', 'cache_hits', 'cache_misses', 'cache_evictions')


def read_native(path):
    rows = {kind: [] for kind in KINDS}
    for line in Path(path).read_text(errors='replace').splitlines():
        kind = line.split(' ', 1)[0]
        if kind not in rows:
            continue
        row = {}
        for key, value in re.findall(r'(\w+)=(\S+)', line):
            try:
                row[key] = int(value, 16 if (key.endswith('_bits') and key != 'valid_bits') or value.startswith('0x') else 10)
            except ValueError:
                row[key] = value
        if not isinstance(row.get('monotonic_ns'), int):
            row['monotonic_ns'] = 0
            row['clock_valid'] = 0
        rows[kind].append(row)
    for values in rows.values():
        values.sort(key=lambda row: row.get('monotonic_ns', 0))
    return rows


def f32(bits):
    try:
        value = struct.unpack('<f', struct.pack('<I', bits))[0]
        return value if math.isfinite(value) else None
    except (TypeError, struct.error):
        return None


def course_markers(rows, player):
    output = []
    previous = {}
    epoch = 0
    for source in rows:
        if source.get('player') != player or source.get('monotonic_ns', 0) <= 0:
            continue
        row = dict(source)
        total, remaining = f32(row.get('total_bits')), f32(row.get('remaining_bits'))
        known = row.get('progress_known') == 1 and not row.get('progress_dirty') and not row.get('transition')
        row['course_percent'] = (100 * (total - remaining) / total
                                 if known and total is not None and total > 0 and remaining is not None else None)
        identity = (row.get('gameplay'), row.get('course'))
        prior = previous.get(row.get('renderer'))
        valid = row['course_percent'] is not None
        if (prior is None or identity != prior[0] or row.get('player_tick', 0) < prior[1]
                or valid != prior[2]):
            epoch += 1
            active_epoch = epoch
        else:
            active_epoch = prior[3]
        previous[row.get('renderer')] = (identity, row.get('player_tick', 0), valid, active_epoch)
        row['course_epoch'] = active_epoch
        for axis in ('x', 'y', 'z'):
            row[axis] = f32(row.get(axis + '_bits'))
        output.append(row)
    return output


def attach_course(rows, markers, max_age_ns=2_000_000_000):
    groups = {}
    for marker in markers:
        groups.setdefault(marker.get('renderer'), []).append(marker)
    times = {key: [row['monotonic_ns'] for row in values] for key, values in groups.items()}
    for row in rows:
        renderer = row.get('renderer')
        if renderer is None or renderer not in groups:
            continue
        timestamp = row.get('event_ns', row.get('monotonic_ns', 0))
        index = bisect.bisect_right(times[renderer], timestamp) - 1
        if index < 0:
            continue
        marker = groups[renderer][index]
        age = timestamp - marker['monotonic_ns']
        row['marker_age_ms'] = age / 1e6
        if age > max_age_ns or marker.get('course_percent') is None:
            continue
        for key in ('course_epoch', 'course', 'gameplay', 'player', 'course_percent', 'segment', 'x', 'y', 'z'):
            row[key] = marker.get(key)


def intervals(rows, source):
    output, previous, seen = [], {}, set()
    for value in rows:
        row = dict(value)
        valid = row.get('clock_valid', 0) & 1 and row.get('monotonic_ns', 0) > 0
        if source:
            accepted = (row.get('result') == 1 and row.get('complete') == 1
                        and row.get('acknowledged') == 1 and row.get('publication', 0) > 0)
            key = (row.get('renderer'), row.get('core'), row.get('owner'))
            identity = (*key, row.get('publication'))
            if accepted and valid and identity in seen:
                continue
            if accepted and valid:
                seen.add(identity)
            timestamp = row.get('monotonic_ns', 0)
        else:
            accepted = row.get('accepted') == 1
            key = (row.get('context'), row.get('presenter'))
            timestamp = row.get('start_ns', 0)
        valid = bool(valid and isinstance(timestamp, int) and timestamp > 0)
        row['event_ns'] = timestamp
        row['interval_ms'] = None
        row['continuous'] = False
        if valid and accepted and timestamp > 0:
            prior = previous.get(key)
            if prior is not None and timestamp > prior[0]:
                row['interval_ms'] = (timestamp - prior[0]) / 1e6
                row['interval_start_ns'] = prior[0]
                row['continuous'] = (row['publication'] == prior[1] + 1 if source
                                     else row.get('submission', 0) > prior[1])
            previous[key] = (timestamp, row.get('publication') if source else row.get('submission', 0))
        row['accepted_frame'] = bool(valid and accepted)
        output.append(row)
    return output


def input_pose_intervals(data, source, presented):
    if not data['NATIVE_STEP_INPUT'] or not data['NATIVE_POSE_DRAW']:
        return []

    def unique(rows, fields):
        result = {}
        for row in rows:
            key = tuple(row.get(name) for name in fields)
            if all(isinstance(value, int) for value in key):
                result[key] = row if key not in result else None
        return result

    steps = unique(data['NATIVE_STEP_INPUT'], ('owner', 'epoch', 'step', 'index'))
    poses = unique(data['NATIVE_POSE_DRAW'], ('renderer', 'cycle'))
    rotations = unique(data['NATIVE_RENDERER_FRAME'], ('renderer', 'cycle_after'))
    cuts = [r['monotonic_ns'] for r in data['NATIVE_CAMERA_CLEAR']]
    api = sorted((r for r in presented if r['accepted_frame']), key=lambda r: r['start_ns'])
    starts = [r['start_ns'] for r in api]
    output = []
    for frame in source:
        rotation = rotations.get((frame.get('renderer'), frame.get('cycle')))
        if not rotation or not frame['accepted_frame'] or rotation.get('result') != 0:
            continue
        cycle = rotation.get('cycle_before')
        if (not isinstance(cycle, int) or (cycle + 1) % (1 << 32) != frame['cycle']
                or not rotation.get('clock_valid', 0) & 1
                or rotation.get('frame_number') != frame.get('frame_number')
                or not isinstance(frame.get('frame_number'), int)):
            continue
        pose = poses.get((frame['renderer'], cycle))
        if not pose or not (0 < pose['monotonic_ns'] <= rotation.get('start_ns', 0)
                            <= rotation.get('monotonic_ns', 0) <= frame.get('start_ns', 0)):
            continue
        left = bisect.bisect_left(starts, frame['start_ns'])
        right = bisect.bisect_right(starts, frame['monotonic_ns'])
        if right != left + 1:
            continue
        present = api[left]
        end = present['monotonic_ns']
        if not present['start_ns'] <= end <= frame['monotonic_ns']:
            continue
        alpha = pose.get('alpha_ppm', -1)
        if not isinstance(alpha, int) or not 0 <= alpha <= 1000000 or not isinstance(pose.get('step'), int):
            continue
        if pose.get('next_step') != pose['step'] + 1 or pose['next_step'] > pose.get('latest', 0):
            continue
        for step, weight in ((pose['step'], 1000000 - alpha), (pose['next_step'], alpha)):
            if not weight:
                continue
            for index in range(2):
                row = steps.pop((pose.get('owner'), pose.get('epoch'), step, index), None)
                if not row or not row.get('row') or row.get('backlog') != 0:
                    continue
                captured, cutoff, read = row.get('end_ns', 0), row.get('cutoff_ns', 0), row['monotonic_ns']
                if not 0 < row.get('begin_ns', 0) <= captured <= cutoff <= read <= pose['monotonic_ns']:
                    continue
                if row.get('poll_ns'):
                    captured = row['poll_ns']
                    if not row.get('polls') or not 0 < captured <= cutoff:
                        continue
                elif row.get('held') != 0:
                    continue
                if bisect.bisect_right(cuts, captured) != bisect.bisect_right(cuts, end):
                    continue
                output.append(dict(row, draw_cycle=cycle, cycle=frame['cycle'], publication=frame['publication'],
                                   submission=present.get('submission'), source=pose.get('source'),
                                   weight_ppm=weight, sample_ns=captured, present_ns=end, draw_ns=pose['monotonic_ns'],
                                   cutoff_ms=(cutoff - captured) / 1e6, read_ms=(read - captured) / 1e6,
                                   draw_ms=(pose['monotonic_ns'] - captured) / 1e6,
                                   present_ms=(end - captured) / 1e6))
    return output


def gpu_intervals(rows):
    previous, output = {}, []
    fields = ('samples', 'total_ticks', 'cpu_samples', 'cpu_record_ns', 'cpu_submit_ns', 'cpu_wait_ns')
    for row in rows:
        key = (row.get('context'), row.get('stream'), row.get('generation'))
        now = row.get('monotonic_ns', 0)
        if now <= 0:
            continue
        prior = previous.get(key)
        previous[key] = row
        if prior is None or now <= prior['monotonic_ns']:
            continue
        if any(not isinstance(row.get(k), int) or not isinstance(prior.get(k), int)
               or row[k] < prior[k] or row[k] == (1 << 64) - 1 for k in fields):
            continue
        period = f32(row.get('period_f32_bits'))
        if period is None or period <= 0 or row.get('period_f32_bits') != prior.get('period_f32_bits'):
            continue
        seconds = (now - prior['monotonic_ns']) / 1e9
        item = {k: row.get(k) for k in ('context', 'stream', 'generation', 'monotonic_ns')}
        item.update(interval_start_ns=prior['monotonic_ns'], seconds=seconds)
        item['commands'] = row['samples'] - prior['samples']
        item['gpu_ms_per_second'] = (row['total_ticks'] - prior['total_ticks']) * period / 1e6 / seconds
        for name in ('cpu_record_ns', 'cpu_submit_ns', 'cpu_wait_ns'):
            item[name.replace('_ns', '_ms_per_second')] = (row[name] - prior[name]) / 1e6 / seconds
        item['cpu_samples'] = row['cpu_samples'] - prior['cpu_samples']
        output.append(item)
    return output


def read_mangohud(path):
    lines = Path(path).read_text(errors='replace').splitlines()
    for index, line in enumerate(lines):
        names = next(csv.reader([line]))
        if 'frametime' in names and 'elapsed' in names and 'fps' in names:
            reader = csv.DictReader(io.StringIO('\n'.join(lines[index:])))
            break
    else:
        raise ValueError('MangoHud CSV has no frame metrics header')
    rows = []
    for raw in reader:
        try:
            elapsed, frametime = float(raw['elapsed']), float(raw['frametime'])
        except (TypeError, ValueError):
            continue
        if not math.isfinite(elapsed) or not math.isfinite(frametime) or elapsed < 0 or frametime <= 0:
            continue
        row = {'logging_elapsed_s': elapsed / 1e9, 'frametime_ms': frametime}
        for name in ('fps', 'cpu_load', 'gpu_load', 'process_rss', 'gpu_vram_used'):
            try:
                value = float(raw.get(name, ''))
                if math.isfinite(value):
                    row[name] = value
            except (TypeError, ValueError):
                pass
        rows.append(row)
    return rows


def graphics_intervals(rows):
    output, previous = [], {}
    for row in rows:
        key = (row.get('graphics'), row.get('renderer'))
        now = row.get('monotonic_ns', 0)
        if now <= 0:
            continue
        prior = previous.get(key)
        previous[key] = row
        if prior is None or now <= prior['monotonic_ns']:
            continue
        if (not isinstance(row.get('cycle'), int) or not isinstance(prior.get('cycle'), int)
                or row['cycle'] <= prior['cycle']):
            continue
        if any(not isinstance(row.get(k), int) or not isinstance(prior.get(k), int)
               or prior[k] < 0 or row[k] < prior[k] or row[k] == (1 << 64) - 1
               for k in GRAPHICS_COUNTERS):
            continue
        item = {k: row.get(k) for k in ('graphics', 'renderer', 'cycle', 'monotonic_ns', 'cache_count', 'cache_max')}
        item.update(interval_start_ns=prior['monotonic_ns'], continuous=row['cycle'] == prior['cycle'] + 1)
        item.update({k: row[k] - prior[k] for k in GRAPHICS_COUNTERS})
        item['packets_per_batch'] = item['packets'] / item['batches'] if item['batches'] else None
        output.append(item)
    return output


IMAGE_COUNTERS = ('source_calls', 'source_wall_valid', 'source_cpu_valid', 'source_wall_ns',
                  'source_cpu_ns', 'main_calls', 'main_wall_valid', 'main_cpu_valid',
                  'main_wall_ns', 'main_cpu_ns', 'status_nonzero', 'transport_errors',
                  'main_status_nonzero', 'packets')


def image_intervals(rows):
    output, previous = [], {}
    for row in rows:
        key = tuple(row.get(k) for k in ('core', 'core_generation', 'factory', 'renderer', 'operation'))
        now = row.get('monotonic_ns', 0)
        if now <= 0:
            continue
        prior = previous.get(key)
        previous[key] = row
        if prior is None or now <= prior['monotonic_ns']:
            continue
        if any(not isinstance(row.get(k), int) or not isinstance(prior.get(k), int)
               or prior[k] < 0 or row[k] < prior[k] or row[k] == (1 << 64) - 1
               for k in IMAGE_COUNTERS):
            continue
        item = {k: row.get(k) for k in ('core', 'core_generation', 'factory', 'renderer',
                                       'cycle', 'operation', 'monotonic_ns')}
        item['interval_start_ns'] = prior['monotonic_ns']
        item.update({k: row[k] - prior[k] for k in IMAGE_COUNTERS})
        output.append(item)
    return output


def image_operations(rows):
    operations = {}
    for row in rows:
        operations.setdefault(row['operation'], []).append(row)
    output = []
    for operation, values in sorted(operations.items()):
        totals = {k: sum(row[k] for row in values) for k in IMAGE_COUNTERS}
        output.append({'operation': operation, **totals,
                       'source_wall_total_ms': totals['source_wall_ns'] / 1e6,
                       'main_wall_total_ms': totals['main_wall_ns'] / 1e6,
                       'source_wall_mean_ms': totals['source_wall_ns'] / 1e6 / totals['source_wall_valid']
                       if totals['source_wall_valid'] else None,
                       'main_wall_mean_ms': totals['main_wall_ns'] / 1e6 / totals['main_wall_valid']
                       if totals['main_wall_valid'] else None})
    return output


def percentile(values, fraction):
    values = sorted(values)
    if not values:
        return None
    index = (len(values) - 1) * fraction
    lower = int(index)
    return values[lower] + (values[min(lower + 1, len(values) - 1)] - values[lower]) * (index - lower)


def hotspots(rows, bin_width):
    bins = {}
    for row in rows:
        progress = row.get('course_percent')
        if (row.get('interval_ms') is None or not row.get('continuous')
                or not row.get('course_continuous') or progress is None or not 0 <= progress <= 100):
            continue
        start = math.floor(min(progress, 100 - 1e-9) / bin_width) * bin_width
        key = (row.get('course_epoch'), start)
        bins.setdefault(key, []).append(row)
    output = []
    for (epoch, start), values in bins.items():
        times = [row['interval_ms'] for row in values]
        output.append({'course_epoch': epoch, 'from_percent': start, 'to_percent': min(100, start + bin_width),
                       'frames': len(times), 'median_ms': percentile(times, .5), 'p95_ms': percentile(times, .95),
                       'p99_ms': percentile(times, .99), 'max_ms': max(times),
                       'over_16_667_ms': sum(value > 1000 / 60 for value in times),
                       'begin_monotonic_s': min(row['interval_start_ns'] for row in values) / 1e9,
                       'end_monotonic_s': max(row['monotonic_ns'] for row in values) / 1e9})
    return sorted(output, key=lambda row: row['p95_ms'], reverse=True)


def write_csv(path, rows):
    fields = sorted({key for row in rows for key in row})
    with Path(path).open('w', newline='') as stream:
        writer = csv.DictWriter(stream, fieldnames=fields)
        writer.writeheader()
        writer.writerows(rows)


def plot_series(out, source, presented, loops, renderer, gpu, markers, mango):
    import matplotlib
    matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    times = [row['event_ns'] for rows in (source, presented) for row in rows if row.get('accepted_frame')]
    origin = min(times)
    fig, axes = plt.subplots(4, 1, figsize=(15, 12), sharex=True, constrained_layout=True)
    for rows, label in ((source, 'Unique Source ACK intervals'), (presented, 'Accepted Vulkan API present intervals')):
        valid = [row for row in rows if row.get('interval_ms') is not None]
        axes[0].plot([(row['event_ns'] - origin) / 1e9 for row in valid],
                     [row['interval_ms'] for row in valid], label=label, linewidth=.7, alpha=.85)
    axes[0].axhline(1000 / 60, color='red', linestyle='--', linewidth=.8, label='16.667 ms / 60 Hz')
    axes[0].set_ylabel('Interval (ms)')
    for rows, label in ((loops, 'Source loop'), (renderer, 'Renderer cycle')):
        valid = [row for row in rows if row.get('clock_valid', 0) & 3 == 3]
        x = [(row['monotonic_ns'] - origin) / 1e9 for row in valid]
        axes[1].plot(x, [row['wall_ns'] / 1e6 for row in valid], label=label + ' wall', linewidth=.7)
        axes[1].plot(x, [row['cpu_ns'] / 1e6 for row in valid], label=label + ' thread CPU', linewidth=.7)
    axes[1].set_ylabel('Call duration (ms)')
    for stream in sorted({row['stream'] for row in gpu}):
        valid = [row for row in gpu if row['stream'] == stream]
        x = [(row['monotonic_ns'] - origin) / 1e9 for row in valid]
        axes[2].plot(x, [row['gpu_ms_per_second'] for row in valid], label=f'Stream {stream} GPU span')
        axes[2].plot(x, [row['cpu_wait_ms_per_second'] for row in valid], linestyle='--', label=f'Stream {stream} fence wait')
    axes[2].set_ylabel('Command span (ms/s)')
    for epoch in sorted({row['course_epoch'] for row in markers}):
        valid = [row for row in markers if row['course_epoch'] == epoch and row['course_percent'] is not None]
        axes[3].plot([(row['monotonic_ns'] - origin) / 1e9 for row in valid],
                     [row['course_percent'] for row in valid], label=f'Course epoch {epoch}')
    axes[3].set_ylabel('Course progress (%)')
    axes[3].set_xlabel(f'Seconds since monotonic {origin / 1e9:.6f}')
    for axis in axes:
        axis.grid(alpha=.2)
        if axis.lines:
            axis.legend(loc='upper left', fontsize=8)
    fig.suptitle('Frame cadence, profiling and course position — API/ACK timestamps, not scanout')
    fig.savefig(out / 'frametimes.png', dpi=150)
    fig.savefig(out / 'frametimes.svg')
    plt.close(fig)
    if mango:
        fig, axis = plt.subplots(figsize=(15, 4), constrained_layout=True)
        axis.plot([row['logging_elapsed_s'] for row in mango], [row['frametime_ms'] for row in mango], linewidth=.6)
        axis.axhline(1000 / 60, color='red', linestyle='--', linewidth=.8)
        axis.set(xlabel='Seconds since MangoHud logging started (independent clock origin)',
                 ylabel='Presented frame time (ms)', title='MangoHud presentation cadence, including repeated Replay')
        axis.grid(alpha=.2)
        fig.savefig(out / 'mangohud-frametimes.png', dpi=150)
        fig.savefig(out / 'mangohud-frametimes.svg')
        plt.close(fig)


def analyze(native, out, mango_path=None, player=0, bin_width=5, plots=True, begin=None, end=None):
    data = read_native(native)
    source = intervals(data['NATIVE_SOURCE_FRAME'], True)
    presented = intervals(data['NATIVE_PRESENT_TIMING'], False)
    if not source and not presented:
        raise ValueError('No Source/API frame time-series rows; enable SSX3_PROFILE_TIMESERIES=1')
    if not any(row['accepted_frame'] for row in source + presented):
        raise ValueError('No completed Source ACK or accepted API present with a valid clock')
    markers = course_markers(data['NATIVE_COURSE_MARKER'], player)
    for row in data['NATIVE_DRAW_POLICY']:
        if row.get('setting_known') == 1:
            row['setting_value'] = f32(row.get('setting_bits'))
            row['query_x'] = f32(row.get('query_x_bits'))
            row['query_y'] = f32(row.get('query_y_bits'))
    graphics = graphics_intervals(data['NATIVE_GRAPHICS_COUNTS'])
    images = image_intervals(data['NATIVE_IMAGE_TOTALS'])
    for rows in (source, presented, data['NATIVE_LOOP_FRAME'], data['NATIVE_RENDERER_FRAME'], graphics, images, data['NATIVE_DRAW_POLICY']):
        attach_course(rows, markers)
    previous = {}
    for row in source:
        key = (row.get('renderer'), row.get('core'), row.get('owner'))
        prior = previous.get(key)
        row['course_continuous'] = bool(row.get('continuous') and prior is not None
                                        and row.get('course_epoch') is not None
                                        and row.get('course_epoch') == prior.get('course_epoch'))
        if row['accepted_frame']:
            previous[key] = row
    gpu = gpu_intervals(data['NATIVE_GPU_TIMING_TOTALS'])
    inputs = input_pose_intervals(data, source, presented)
    def in_window(row):
        time = row.get('event_ns', row.get('monotonic_ns', 0)) / 1e9
        return (begin is None or time >= begin) and (end is None or time <= end)
    source = [row for row in source if in_window(row)]
    presented = [row for row in presented if in_window(row)]
    for row in source + presented:
        if begin is not None and row.get('interval_ms') is not None and row['interval_start_ns'] / 1e9 < begin:
            row['window_boundary'] = True
            row['interval_ms'] = None
            row['continuous'] = False
            row['course_continuous'] = False
    for kind in ('NATIVE_LOOP_FRAME', 'NATIVE_RENDERER_FRAME', 'NATIVE_SCENE_FRAME',
                 'NATIVE_DRAW_POLICY', 'NATIVE_GRAPHICS_COUNTS', 'NATIVE_IMAGE_TOTALS'):
        data[kind] = [row for row in data[kind] if in_window(row)]
    graphics = [row for row in graphics if in_window(row) and (begin is None or row['interval_start_ns'] / 1e9 >= begin)]
    images = [row for row in images if in_window(row) and (begin is None or row['interval_start_ns'] / 1e9 >= begin)]
    markers = [row for row in markers if in_window(row)]
    gpu = [row for row in gpu if in_window(row) and (begin is None or row['interval_start_ns'] / 1e9 >= begin)]
    if not any(row['accepted_frame'] for row in source + presented):
        raise ValueError('Selected time window has no valid Source ACK or accepted API present')
    mango = read_mangohud(mango_path) if mango_path else []
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    for name, rows in (('source-frames', source), ('api-presents', presented), ('course-markers', markers),
                       ('loop-calls', data['NATIVE_LOOP_FRAME']), ('renderer-cycles', data['NATIVE_RENDERER_FRAME']),
                       ('scene-calls', data['NATIVE_SCENE_FRAME']), ('gpu-intervals', gpu), ('mangohud', mango),
                       ('draw-policy', data['NATIVE_DRAW_POLICY']), ('graphics-counts', data['NATIVE_GRAPHICS_COUNTS']),
                       ('graphics-intervals', graphics), ('image-totals', data['NATIVE_IMAGE_TOTALS']),
                       ('image-intervals', images)):
        write_csv(out / (name + '.csv'), rows)
    details = {}
    details['input-poses'] = [row for row in inputs if in_window(row)
                              and (begin is None or row['sample_ns'] / 1e9 >= begin)
                              and (end is None or row['present_ns'] / 1e9 <= end)]
    write_csv(out / 'input-poses.csv', details['input-poses'])
    for kind, name in DIAGNOSTICS.items():
        rows = [row for row in data[kind] if row.get('monotonic_ns', 0) > 0 and in_window(row)
                and (begin is None or row.get('start_ns', row['monotonic_ns']) / 1e9 >= begin)]
        details[name] = rows
        write_csv(out / (name + '.csv'), rows)
    operations = image_operations(images)
    write_csv(out / 'image-operations.csv', operations)
    bins = hotspots(source, bin_width)
    spikes = sorted((row for row in source if row.get('course_continuous') and row.get('interval_ms') is not None
                     and row.get('course_percent') is not None), key=lambda row: row['interval_ms'], reverse=True)[:50]
    summary = {'native_log': str(native), 'begin_monotonic_s': begin, 'end_monotonic_s': end,
               'source_publications': sum(row['accepted_frame'] for row in source),
               'accepted_api_presents': sum(row['accepted_frame'] for row in presented), 'mangohud_rows': len(mango),
               'course_bins': bins, 'largest_source_intervals': spikes,
               'image_operations': operations,
               'diagnostic_rows': {name: len(rows) for name, rows in details.items()},
               'wasapi': ({key: sum(row.get(key, 0) for row in details['wasapi'])
                           for key in ('blocks', 'empty', 'short_blocks', 'idle', 'full_scale_samples')}
                          if details['wasapi'] else None),
               'display_mode_calls': sum(bool(row.get('operations', 0) & 2) for row in details['display-changes']),
               'unsupported_render_choices': sum(row.get('supported') == 0 for row in details['render-choices']),
               'limits': ['Source ACK and Vulkan API cadence are separate from physical scanout.',
                          'API presents can repeat retained Replay; renderer cycle IDs are not content frame IDs.',
                          'Course positions are preceding human markers, with explicit age and a two-second attachment limit.',
                          'Nested loop phases overlap; do not sum dispatch, service, waits, update and draw as exclusive time.',
                          'GPU command spans and CPU waits overlap; separate streams share a queue.',
                          'Image Source transport contains Main execution; their durations must not be added.',
                          'Image counters are cumulative per producer operation; first observations and clipped deltas are excluded.',
                          'Graphics counter deltas cover renderer cycles, not displayed content frames; attempts are not completions.',
                          'MangoHud uses its own logging-relative clock; it is not silently aligned to native monotonic time.',
                          'Profiling clocks, logging, GPU queries and external sampling add measurement overhead.']}
    (out / 'summary.json').write_text(json.dumps(summary, indent=2, allow_nan=False) + '\n')
    if plots:
        plot_series(out, source, presented, data['NATIVE_LOOP_FRAME'], data['NATIVE_RENDERER_FRAME'], gpu, markers, mango)
    return summary


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--native-log', type=Path, required=True)
    parser.add_argument('--mangohud', type=Path)
    parser.add_argument('--output-dir', type=Path, required=True)
    parser.add_argument('--player', type=int, default=0)
    parser.add_argument('--bin-percent', type=float, default=5)
    parser.add_argument('--no-plots', action='store_true')
    parser.add_argument('--begin', type=float)
    parser.add_argument('--end', type=float)
    args = parser.parse_args()
    if not 0 < args.bin_percent <= 100 or not math.isfinite(args.bin_percent):
        parser.error('--bin-percent must be finite and in (0,100]')
    if any(value is not None and not math.isfinite(value) for value in (args.begin, args.end)):
        parser.error('--begin/--end must be finite monotonic seconds')
    if args.begin is not None and args.end is not None and args.end <= args.begin:
        parser.error('--end must be after --begin')
    try:
        result = analyze(args.native_log, args.output_dir, args.mangohud, args.player, args.bin_percent,
                         not args.no_plots, args.begin, args.end)
    except (OSError, ValueError, ImportError) as error:
        parser.exit(1, str(error) + '\n')
    print(json.dumps({'source_publications': result['source_publications'],
                      'api_presents': result['accepted_api_presents'], 'mangohud_rows': result['mangohud_rows'],
                      'course_bins': len(result['course_bins']), 'output_dir': str(args.output_dir)}))


if __name__ == '__main__':
    main()
