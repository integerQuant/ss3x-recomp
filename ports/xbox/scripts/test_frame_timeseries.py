import tempfile
from pathlib import Path
import struct
import unittest

from frame_timeseries import analyze, attach_course, course_markers, gpu_intervals, intervals, read_mangohud, read_native


def bits(value):
    return struct.unpack('<I', struct.pack('<f', value))[0]


class FrameTimeseriesTests(unittest.TestCase):
    def test_source_ack_identity_failure_and_generation(self):
        def row(time, publication, owner=1, result=1, valid=3):
            return {'renderer': 2, 'core': 3, 'owner': owner, 'publication': publication,
                    'monotonic_ns': time, 'clock_valid': valid, 'result': result,
                    'complete': 1, 'acknowledged': 1}
        values = intervals([row(1_000_000_000, 1), row(1_010_000_000, 1),
                            row(1_015_000_000, 2, result=0), row(1_020_000_000, 2),
                            row(1_030_000_000, 3, valid=0), row(1_040_000_000, 4),
                            row(1_060_000_000, 1, owner=9)], True)
        self.assertEqual(sum(v['accepted_frame'] for v in values), 4)
        self.assertEqual(values[2]['interval_ms'], 20)
        self.assertTrue(values[2]['continuous'])
        self.assertFalse(values[-2]['continuous'])
        self.assertIsNone(values[-1]['interval_ms'])

    def test_replayed_api_presents_are_not_source_frames(self):
        values = [{'context': 1, 'presenter': 2, 'submission': serial, 'start_ns': time,
                   'monotonic_ns': time + 100, 'clock_valid': 3, 'accepted': 1}
                  for serial, time in ((5, 1_000_000_000), (6, 1_005_000_000), (1, 1_020_000_000))]
        output = intervals(values, False)
        self.assertEqual(output[1]['interval_ms'], 5)
        self.assertTrue(output[1]['continuous'])
        self.assertEqual(output[2]['interval_ms'], 15)
        self.assertFalse(output[2]['continuous'])

    def test_course_attachment_never_uses_future_or_stale_marker(self):
        raw = [{'player': 0, 'renderer': 2, 'gameplay': 1, 'course': 2, 'player_tick': 1,
                'monotonic_ns': 1_000_000_000, 'progress_known': 1, 'progress_dirty': 0,
                'transition': 0, 'total_bits': bits(1000), 'remaining_bits': bits(750),
                'x_bits': bits(20), 'y_bits': bits(30), 'z_bits': bits(40)}]
        markers = course_markers(raw, 0)
        rows = [{'renderer': 2, 'monotonic_ns': 900_000_000}, {'renderer': 2, 'monotonic_ns': 1_100_000_000},
                {'renderer': 2, 'monotonic_ns': 4_000_000_000}, {'renderer': 9, 'monotonic_ns': 1_100_000_000}]
        attach_course(rows, markers)
        self.assertNotIn('course_percent', rows[0])
        self.assertEqual(rows[1]['course_percent'], 25)
        self.assertEqual(rows[1]['x'], 20)
        self.assertNotIn('course_percent', rows[2])
        self.assertNotIn('course_percent', rows[3])
        raw[0]['total_bits'] = bits(float('nan'))
        self.assertIsNone(course_markers(raw, 0)[0]['course_percent'])

    def test_gpu_generations_clock_gaps_and_counter_resets(self):
        def row(time, count, ticks, generation=1):
            return {'context': 1, 'stream': 0, 'generation': generation,
                    'monotonic_ns': time, 'samples': count, 'total_ticks': ticks,
                    'cpu_samples': count, 'cpu_record_ns': count * 10,
                    'cpu_submit_ns': count * 20, 'cpu_wait_ns': count * 30,
                    'period_f32_bits': bits(10)}
        values = gpu_intervals([row(1_000_000_000, 1, 100), row(0, 2, 200),
                                row(2_000_000_000, 3, 300), row(3_000_000_000, 1, 100),
                                row(4_000_000_000, 10, 1000, generation=2)])
        self.assertEqual(len(values), 1)
        self.assertEqual(values[0]['commands'], 2)
        self.assertAlmostEqual(values[0]['gpu_ms_per_second'], .002)

    def test_mangohud_headers_relative_nanoseconds_and_bad_rows(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'mango.csv'
            path.write_text('os,cpu,gpu\nLinux,CPU,GPU\nfps,frametime,elapsed\n'
                            '60,16.667,2000000000\n30,33.333,3000000000\n0,nan,4000000000\n')
            rows = read_mangohud(path)
            self.assertEqual(len(rows), 2)
            self.assertEqual(rows[0]['logging_elapsed_s'], 2)
            self.assertEqual(rows[1]['frametime_ms'], 33.333)

    def test_end_to_end_course_boundaries_and_clock_domains(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            log = root / 'native.log'
            marker = ('NATIVE_COURSE_MARKER monotonic_ns={time} renderer=2 player=0 gameplay=1 course={course} '
                      'player_tick={tick} progress_known=1 progress_dirty=0 transition=0 '
                      'total_bits=447a0000 remaining_bits=443b8000 x_bits=41a00000 y_bits=41f00000 z_bits=42200000')
            source = ('NATIVE_SOURCE_FRAME renderer=2 core=3 owner=4 publication={pub} '
                      'monotonic_ns={time} clock_valid=3 result=1 complete=1 acknowledged=1')
            log.write_text('\n'.join([marker.format(time=990_000_000, course=2, tick=1),
                                      source.format(time=1_000_000_000, pub=1),
                                      source.format(time=1_020_000_000, pub=2),
                                      marker.format(time=1_025_000_000, course=5, tick=1),
                                      source.format(time=1_040_000_000, pub=3)]))
            summary = analyze(log, root / 'output', plots=True)
            self.assertEqual(summary['source_publications'], 3)
            self.assertEqual(len(summary['course_bins']), 1)
            self.assertEqual(summary['course_bins'][0]['frames'], 1)
            self.assertEqual(summary['course_bins'][0]['p95_ms'], 20)
            self.assertTrue((root / 'output/source-frames.csv').is_file())
            self.assertTrue((root / 'output/frametimes.svg').is_file())
            clipped = analyze(log, root / 'clipped', plots=False, begin=1.01)
            self.assertEqual(clipped['source_publications'], 2)
            self.assertEqual(clipped['course_bins'], [])
            old = root / 'old.log'
            old.write_text('NATIVE_GPU_TIMING serial=1 monotonic_ns=100 gpu_ticks=10 valid_bits=64\n')
            self.assertEqual(read_native(old)['NATIVE_SOURCE_FRAME'], [])
            with self.assertRaisesRegex(ValueError, 'No Source/API'):
                analyze(old, root / 'old-output', plots=False)

    def test_invalid_receipt_clock_does_not_hide_later_valid_duplicate(self):
        row = {'renderer': 2, 'core': 3, 'owner': 4, 'publication': 1,
               'monotonic_ns': 1_000_000_000, 'clock_valid': 0, 'result': 1,
               'complete': 1, 'acknowledged': 1}
        values = intervals([row, dict(row, monotonic_ns=1_001_000_000, clock_valid=3)], True)
        self.assertEqual(sum(value['accepted_frame'] for value in values), 1)

    def test_invalid_course_boundary_breaks_epoch(self):
        row = {'player': 0, 'renderer': 2, 'gameplay': 1, 'course': 3, 'player_tick': 1,
               'monotonic_ns': 1_000_000_000, 'progress_known': 1, 'progress_dirty': 0,
               'transition': 0, 'total_bits': bits(1000), 'remaining_bits': bits(750)}
        rows = course_markers([row, dict(row, monotonic_ns=1_010_000_000, progress_dirty=1),
                               dict(row, monotonic_ns=1_020_000_000)], 0)
        self.assertNotEqual(rows[0]['course_epoch'], rows[2]['course_epoch'])

    def test_all_invalid_frame_clocks_are_rejected(self):
        with tempfile.TemporaryDirectory() as folder:
            log = Path(folder) / 'invalid.log'
            log.write_text('NATIVE_SOURCE_FRAME renderer=2 core=3 owner=4 publication=1 '
                           'monotonic_ns=0 clock_valid=0 result=1 complete=1 acknowledged=1\n')
            with self.assertRaisesRegex(ValueError, 'valid clock'):
                analyze(log, Path(folder) / 'output', plots=False)


if __name__ == '__main__':
    unittest.main()
