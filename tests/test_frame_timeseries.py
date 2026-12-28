import sys
import tempfile
from pathlib import Path
import struct
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from frame_timeseries import input_pose_intervals
from frame_timeseries import GRAPHICS_COUNTERS, IMAGE_COUNTERS, analyze, attach_course, course_markers, gpu_intervals, graphics_intervals, image_intervals, image_operations, intervals, read_mangohud, read_native


def bits(value):
    return struct.unpack('<I', struct.pack('<f', value))[0]


class FrameTimeseriesTests(unittest.TestCase):
    def test_first_contributing_pose(self):
        row = dict(owner=2, epoch=3, step=8, row=5, index=0, held=0, backlog=0,
                   begin_ns=10, end_ns=20, cutoff_ns=30, monotonic_ns=40)
        pose = dict(renderer=4, cycle=9, owner=2, epoch=3, step=7, next_step=8,
                    latest=9, alpha_ppm=250000, monotonic_ns=50)
        rotation = dict(renderer=4, cycle_before=9, cycle_after=10, frame_number=14,
                        start_ns=51, monotonic_ns=59, result=0, clock_valid=3)
        frame = dict(renderer=4, cycle=10, frame_number=14, publication=3, accepted_frame=True, start_ns=60, monotonic_ns=90)
        present = dict(accepted_frame=True, start_ns=70, monotonic_ns=80, submission=23)

        def match(inputs=(row,), poses=(pose,), frames=(frame,), api=(present,), cuts=(), rotations=(rotation,)):
            return input_pose_intervals({'NATIVE_STEP_INPUT': inputs, 'NATIVE_POSE_DRAW': poses,
                                         'NATIVE_RENDERER_FRAME': rotations, 'NATIVE_CAMERA_CLEAR': cuts}, frames, api)

        hit, = match()
        self.assertEqual((hit['draw_cycle'], hit['cycle']), (9, 10))
        self.assertFalse(match(frames=[dict(frame, cycle=9)]))
        self.assertFalse(match(rotations=[]))
        self.assertFalse(match(rotations=[rotation, rotation]))
        for change in (dict(result=1), dict(clock_valid=0), dict(frame_number=15), dict(cycle_after=11),
                       dict(monotonic_ns=61), dict(start_ns=48)):
            self.assertFalse(match(rotations=[dict(rotation, **change)]))
        self.assertEqual((hit['row'], hit['weight_ppm'], hit['submission']), (5, 250000, 23))
        self.assertEqual((hit['cutoff_ms'], hit['read_ms'], hit['draw_ms'], hit['present_ms']),
                         (0.00001, 0.00002, 0.00003, 0.00006))
        for change in (dict(held=1), dict(backlog=1), dict(epoch=4), dict(owner=1), dict(cutoff_ns=10)):
            self.assertFalse(match(inputs=[dict(row, **change)]))
        fresh = dict(row, held=1, poll_ns=29, polls=9)
        polled, = match(inputs=[fresh])
        self.assertEqual((polled['sample_ns'], polled['present_ms']), (29, 0.000051))
        self.assertFalse(match(inputs=[dict(fresh, polls=0)]))
        self.assertFalse(match(inputs=[dict(fresh, poll_ns=31)]))
        self.assertFalse(match(poses=[pose, pose]))
        self.assertFalse(match(api=[present, present]))
        self.assertFalse(match(api=[dict(present, accepted_frame=False)]))
        self.assertFalse(match(frames=[dict(frame, accepted_frame=False)]))
        self.assertFalse(match(cuts=[dict(monotonic_ns=45)]))
        self.assertFalse(match(poses=[dict(pose, alpha_ppm=0)]))
        later = dict(pose, cycle=10, step=8, next_step=9, monotonic_ns=100)
        rotations = [rotation, dict(rotation, cycle_before=10, cycle_after=11, frame_number=15,
                                    start_ns=101, monotonic_ns=109)]
        frames = [frame, dict(frame, cycle=11, frame_number=15, start_ns=110, monotonic_ns=140)]
        api = [present, dict(present, start_ns=120, monotonic_ns=130)]
        self.assertEqual(match(poses=[pose, later], frames=frames, api=api, rotations=rotations), [hit])
        second, = match(poses=[dict(pose, alpha_ppm=0), later], frames=frames, api=api, rotations=rotations)
        self.assertEqual((second['weight_ppm'], second['present_ns']), (750000, 130))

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
                                      'NATIVE_GPU_TIMING stream=0 serial=9 monotonic_ns=1000000000 '
                                      'gpu_begin=100 gpu_end=130 gpu_ticks=30 valid_bits=64 period_f32_bits=41200000',
                                      source.format(time=1_020_000_000, pub=2),
                                      marker.format(time=1_025_000_000, course=5, tick=1),
                                      source.format(time=1_040_000_000, pub=3)]))
            summary = analyze(log, root / 'output', plots=True)
            self.assertEqual(summary['source_publications'], 3)
            self.assertEqual(len(summary['course_bins']), 1)
            self.assertEqual(summary['course_bins'][0]['frames'], 1)
            self.assertEqual(summary['course_bins'][0]['p95_ms'], 20)
            self.assertEqual(summary['diagnostic_rows']['gpu-batches'], 1)
            self.assertIn('gpu_begin', (root / 'output/gpu-batches.csv').read_text())
            self.assertTrue((root / 'output/source-frames.csv').is_file())
            self.assertTrue((root / 'output/frametimes.svg').is_file())
            clipped = analyze(log, root / 'clipped', plots=False, begin=1.01)
            self.assertEqual(clipped['source_publications'], 2)
            self.assertEqual(clipped['course_bins'], [])
            self.assertEqual(clipped['diagnostic_rows']['gpu-batches'], 0)
            old = root / 'old.log'
            old.write_text('NATIVE_GPU_TIMING serial=1 monotonic_ns=100 gpu_ticks=10 valid_bits=64\n')
            self.assertEqual(read_native(old)['NATIVE_SOURCE_FRAME'], [])
            with self.assertRaisesRegex(ValueError, 'No Source/API'):
                analyze(old, root / 'old-output', plots=False)

    def test_windows_profile_separates_events_and_clipped_audio(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            log = root / 'native.log'
            log.write_text('NATIVE_PRESENT_TIMING start_ns=2000000000 monotonic_ns=2000000010 '
                           'accepted=1 image_index=1 clock_valid=1\n'
                           'NATIVE_WASAPI start_ns=900000000 monotonic_ns=1100000000 blocks=20 empty=1 '
                           'short_blocks=2 idle=3 full_scale_samples=7 read_underflows=3\n'
                           'NATIVE_WASAPI start_ns=1200000000 monotonic_ns=1400000000 blocks=27 '
                           'empty=0 short_blocks=0 idle=0 full_scale_samples=0 read_underflows=3\n'
                           'NATIVE_VIDEO_APPLY monotonic_ns=1300000000 operations=7\n'
                           'NATIVE_VIDEO_APPLY monotonic_ns=1400000000 operations=4\n'
                           'NATIVE_VIDEO_CHOICE monotonic_ns=1500000000 supported=0\n'
                           'NATIVE_FRAME_PACING monotonic_ns=1600000000 missed=2\n')
            summary = analyze(log, root / 'all', plots=False)
            self.assertEqual(summary['wasapi'], dict(blocks=47, empty=1, short_blocks=2,
                                                     idle=3, full_scale_samples=7))
            self.assertEqual(summary['display_mode_calls'], 1)
            self.assertEqual(summary['unsupported_render_choices'], 1)
            self.assertEqual(summary['diagnostic_rows']['frame-pacing'], 1)
            cropped = analyze(log, root / 'crop', begin=1.0, plots=False)
            self.assertEqual(cropped['wasapi']['blocks'], 27)
            self.assertEqual(cropped['wasapi']['empty'], 0)
            self.assertIsNone(analyze(log, root / 'late', begin=1.8, plots=False)['wasapi'])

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

    def test_graphics_counter_resets_gaps_owners_and_saturation(self):
        def row(time, cycle, value, graphics=1):
            return dict.fromkeys(GRAPHICS_COUNTERS, value) | {'graphics': graphics, 'renderer': 2,
                    'monotonic_ns': time, 'cycle': cycle, 'cache_count': 384, 'cache_max': 384}
        values = graphics_intervals([row(1, 1, 10), row(2, 2, 20), row(3, 3, 1),
                                     row(4, 5, 3), row(5, 6, 4, graphics=5),
                                     row(6, 6, (1 << 64) - 1), row(7, 1, 0)])
        self.assertEqual(len(values), 2)
        self.assertEqual(values[0]['batches'], 10)
        self.assertEqual(values[0]['packets_per_batch'], 1)
        self.assertTrue(values[0]['continuous'])
        self.assertFalse(values[1]['continuous'])
        self.assertEqual(values[1]['batches'], 2)

    def test_image_sparse_operations_owners_errors_and_saturation(self):
        def row(time, value, operation=17, factory=4):
            return dict.fromkeys(IMAGE_COUNTERS, value) | {'core': 1, 'core_generation': 2,
                    'factory': factory, 'renderer': 3, 'operation': operation, 'monotonic_ns': time}
        rows = [row(1, 0), row(10, 2), row(11, 0, operation=2), row(12, 7),
                row(13, 9, factory=5), row(14, 1), row(15, (1 << 64) - 1)]
        values = image_intervals(rows)
        self.assertEqual(len(values), 2)
        self.assertEqual(values[0]['source_calls'], 2)
        self.assertEqual(values[1]['source_calls'], 5)
        self.assertEqual(values[1]['interval_start_ns'], 10)
        totals = image_operations(values)
        self.assertEqual(totals[0]['source_calls'], 7)
        self.assertEqual(totals[0]['transport_errors'], 7)
        self.assertEqual(totals[0]['main_status_nonzero'], 7)
        self.assertAlmostEqual(totals[0]['main_wall_mean_ms'], .000001)

    def test_attribution_exports_and_clipped_counter_exclusion(self):
        import csv
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            log = root / 'attribution.log'
            def totals(time, value):
                fields = ' '.join(f'{key}={value}' for key in IMAGE_COUNTERS)
                return (f'NATIVE_IMAGE_TOTALS core=1 core_generation=2 factory=4 renderer=2 '
                        f'operation=17 monotonic_ns={time} {fields}\n')
            log.write_text('NATIVE_SOURCE_FRAME renderer=2 core=3 owner=4 publication=1 '
                           'monotonic_ns=3000000000 clock_valid=3 result=1 complete=1 acknowledged=1\n'
                           'NATIVE_DRAW_POLICY loop=1 renderer=2 monotonic_ns=2000000000 '
                           'setting_known=1 setting_bits=3f800000 query_x_bits=41200000 query_y_bits=41a00000 retail_draw_policy=1\n'
                           + totals(1_000_000_000, 0) + totals(2_000_000_000, 10) + totals(3_000_000_000, 20))
            result = analyze(log, root / 'output', begin=1.5, plots=False)
            self.assertEqual(len(result['image_operations']), 1)
            self.assertEqual(result['image_operations'][0]['source_calls'], 10)
            with (root / 'output/image-intervals.csv').open() as stream:
                intervals = list(csv.DictReader(stream))
            self.assertEqual(len(intervals), 1)
            self.assertEqual(intervals[0]['interval_start_ns'], '2000000000')
            with (root / 'output/draw-policy.csv').open() as stream:
                policy = list(csv.DictReader(stream))
            self.assertEqual(policy[0]['setting_value'], '1.0')
            self.assertEqual(policy[0]['query_y'], '20.0')


if __name__ == '__main__':
    unittest.main()
