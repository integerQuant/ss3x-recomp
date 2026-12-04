#!/usr/bin/env python3
"""Run the existing real-resource fixture explicitly, keeping logs outside Git."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import resource
import subprocess
import sys
import time

from runtime_audit import runtime_audit_enabled


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('executable', type=Path)
    parser.add_argument('image', type=Path)
    parser.add_argument('xbe', type=Path)
    parser.add_argument('settings', type=Path, help='native fixture settings file')
    parser.add_argument('bam', type=Path, help='read-only BAM record directory')
    parser.add_argument('--log', required=True, type=Path)
    parser.add_argument('--timeout', type=float, default=60)
    parser.add_argument('--save-dir', type=Path, action='append')
    parser.add_argument('--save-platform-key', type=Path, action='append')
    parser.add_argument('--save-signature-key', type=Path, action='append')
    args = parser.parse_args()
    for name in ('save_dir', 'save_platform_key', 'save_signature_key'):
        values = getattr(args, name)
        if values and len(values) != 1:
            parser.error('duplicate save capability option')
        setattr(args, name, values[0] if values else None)
    if args.timeout <= 0:
        parser.error('--timeout must be positive')
    if (args.save_platform_key or args.save_signature_key) and args.save_dir is None:
        parser.error('save key inputs require --save-dir')
    repo = Path(__file__).resolve().parents[3]
    bam_path = args.bam.resolve()
    log_path = args.log.resolve()
    if log_path.is_relative_to(repo) or log_path.is_relative_to(bam_path):
        parser.error('fixture logs must stay outside the source repository and BAM inputs')
    if not bam_path.is_dir() or bam_path.is_relative_to(repo):
        parser.error('BAM records require a private directory outside the source repository')
    environment = os.environ.copy()
    computer28 = bool(environment.get('SSX3_NATIVE_TEST_COMPUTER28'))
    career_awards28 = bool(environment.get('SSX3_NATIVE_TEST_CAREER_AWARDS28'))
    chartune46 = bool(environment.get('SSX3_NATIVE_TEST_AUDIO46_CHARTUNE'))
    collectible28 = bool(environment.get('SSX3_NATIVE_TEST_COLLECTIBLE28'))
    challenge28 = bool(environment.get('SSX3_NATIVE_TEST_CHALLENGE28'))
    challenge_route12 = bool(environment.get('SSX3_NATIVE_TEST_CHALLENGE28_ROUTE12'))
    if challenge_route12 and not challenge28:
        parser.error('CHALLENGE28_ROUTE12 requires CHALLENGE28')
    if collectible28 and challenge28:
        parser.error('select only one career component fixture')
    if (collectible28 or challenge28) and (not environment.get('SSX3_NATIVE_TEST_MANAGER28') or computer28):
        parser.error('career component fixtures require MANAGER28 without COMPUTER28')
    if collectible28 or challenge28:
        world_a = environment.get('SSX3_NATIVE_TEST_COLLECTIBLE28_DIR')
        if not world_a or not Path(world_a).is_dir():
            parser.error('career component fixtures require their original course resource directory')
    if chartune46 and (not computer28 or career_awards28):
        parser.error('AUDIO46_CHARTUNE requires COMPUTER28 without CAREER_AWARDS28')
    if career_awards28 and not computer28:
        parser.error('CAREER_AWARDS28 requires the COMPUTER28 owner fixture')
    script65_hit28 = bool(environment.get('SSX3_NATIVE_TEST_SCRIPT65_HIT28'))
    if script65_hit28 and (not environment.get('SSX3_NATIVE_TEST_MANAGER28') or computer28):
        parser.error('SCRIPT65_HIT28 requires MANAGER28 without COMPUTER28')
    if computer28 and (not environment.get('SSX3_NATIVE_TEST_MANAGER28') or
                       not environment.get('SSX3_NATIVE_TEST_BAM8_DIR')):
        parser.error('COMPUTER28 requires MANAGER28 and the BAM8 record directory')
    if environment.get('SSX3_NATIVE_TEST_MANAGER28') and not computer28:
        threshold_path = environment.get('SSX3_NATIVE_TEST_THRESHOLD28_PATH')
        if not threshold_path or not Path(threshold_path).is_file():
            parser.error('MANAGER28 requires SSX3_NATIVE_TEST_THRESHOLD28_PATH naming the extracted original ASS1 kind14 record')
    if environment.get('SSX3_NATIVE_TEST_AUDIO46_GATES') == '1':
        needed = ('SSX3_NATIVE_TEST_AUDIO46', 'SSX3_NATIVE_TEST_AUDIO46_LIFETIME',
                  'SSX3_NATIVE_TEST_AUDIO46_CONTEXT', 'SSX3_NATIVE_TEST_AUDIO46_NATIVE_FAILURE')
        if any(environment.get(flag) != '1' for flag in needed) or environment.get('SSX3_NATIVE_TEST_AUDIO46_MUSIC_LOOP') != 'only':
            parser.error('AUDIO46_GATES requires the explicit lifetime/context/failure/music fixture')
        if environment.get('SSX3_NATIVE_TEST_AUDIO46_GATE_CARRIER') not in ('delayed', 'music'):
            parser.error('AUDIO46_GATES requires a delayed or music carrier')
    requested_fixture = environment.get('SSX3_NATIVE_TEST_FIXTURE')
    legacy_fixture = environment.get('SSX3_NATIVE_TEST_ROW44')
    if requested_fixture and legacy_fixture and requested_fixture != legacy_fixture:
        parser.error('select one shared fixture case')
    row44 = requested_fixture or legacy_fixture
    if row44:
        if row44 not in ('self', 'predecessor', 'mission', 'mission39', 'mission39-two', 'replay41', 'replay41-surface', 'replay41-manager', 'replay41-wscript'):
            parser.error('shared fixture requires self, predecessor, mission, mission39, mission39-two, replay41, replay41-surface, replay41-manager or replay41-wscript')
        if not environment.get('SSX3_NATIVE_TEST_BAM8_DIR'):
            parser.error('ROW44 requires the original BAM8 resources')
        if row44 in ('mission', 'replay41-wscript') and (not environment.get('SSX3_NATIVE_TEST_COLLECTIBLE28_DIR') or
                                   not Path(environment['SSX3_NATIVE_TEST_COLLECTIBLE28_DIR']).is_dir()):
            parser.error('ROW44 mission requires original course resources')
    capture_dir = environment.pop('SSX3_NATIVE_TEST_CAPTURE_DIR', None)
    artifacts = Path(capture_dir).resolve() if capture_dir else None
    if artifacts is not None:
        if artifacts.is_relative_to(repo) or artifacts.is_relative_to(bam_path):
            parser.error('fixture captures must stay outside the source repository and BAM inputs')
        environment['SSX3_NATIVE_TEST_CAPTURE_DIR'] = str(artifacts)
    audit = runtime_audit_enabled(environment)
    environment['SSX3_RUNTIME_AUDIT'] = '1' if audit else '0'
    environment['MANGOHUD'] = '0'
    command = [str(path.resolve(strict=True)) for path in
               (args.executable, args.image, args.xbe, args.settings, bam_path)]
    for flag, path in (('--save-dir', args.save_dir),
                       ('--save-platform-key', args.save_platform_key),
                       ('--save-signature-key', args.save_signature_key)):
        if path is not None:
            command.extend((flag, str(path.absolute())))
    with Path(command[0]).open('rb') as executable:
        binary_sha256 = hashlib.file_digest(executable, 'sha256').hexdigest()
    log_path.parent.mkdir(parents=True, exist_ok=True)
    before = resource.getrusage(resource.RUSAGE_CHILDREN)
    started = time.monotonic()
    # Exclusive creation avoids overwriting an earlier check's evidence.
    with log_path.open('x') as output:
        try:
            code = subprocess.run(command, env=environment, stdout=output,
                                  stderr=subprocess.STDOUT, timeout=args.timeout).returncode
        except subprocess.TimeoutExpired:
            code = 'timeout'
    if code == 0 and computer28:
        result_text = log_path.read_text()
        required = (('AUDIO46_CHARTUNE_ABORT actual_full_context EINVAL',
                     'AUDIO46_CHARTUNE_CYCLE cycle=0', 'AUDIO46_CHARTUNE_CYCLE cycle=1',
                     'AUDIO46_CHARTUNE_PASS', 'AUDIO46_CHARTUNE_PARENTS_PASS', 'RACE_FINISH28_REUSE_PASS',
                     'PLAYER_DYNAMIC_LIFETIME_PASS', 'GRID_STREAM_PASS', 'RENDERER_PROCESS_PASS') if chartune46 else
                    ('CAREER_AWARDS28_GAP_PASS case=1', 'CAREER_AWARDS28_GAP_PASS case=2',
                     'CAREER_AWARDS28_GAP_RESTORE_PASS') if career_awards28 else
                    ('COMPUTER28_RACE_MODE6_PASS', 'COMPUTER28_FOLLOW_PASS',
                     'COMPUTER28_RACE_REUSE_PASS'))
        if any(marker not in result_text for marker in required):
            code = 'missing Computer28 qualification marker'
    if code == 0 and script65_hit28:
        result_text = log_path.read_text()
        required = ('ACTIVE_FRAME28_HIT', 'ACTIVE_FRAME28_PASS')
        if any(marker not in result_text for marker in required):
            code = 'missing Script65 projection-hit qualification marker'
    if code == 0 and collectible28:
        result_text = log_path.read_text()
        required = ('CAREER_AWARDS28_COLLECTIBLES_PASS',
                    'CAREER_AWARDS28_COLLECTIBLE_FAILURE_REUSE_PASS')
        if any(marker not in result_text for marker in required):
            code = 'missing collectible qualification marker'
    if code == 0 and challenge28:
        result_text = log_path.read_text()
        required = (('CAREER_AWARDS28_MENUSYS_PASS', 'CBE60_REQUEST8_SKIP_PASS',
                     'HUD47_FAILURE_POPUP_PASS', 'CAREER_AWARDS28_FAILURE_COMPONENT_PASS',
                     'PLAYER_DYNAMIC_LIFETIME_PASS', 'GRID_STREAM_PASS', 'RENDERER_PROCESS_PASS')
                    if environment.get('SSX3_NATIVE_TEST_HUD47_FAILURE') else
                    ('CAREER_AWARDS28_MENUSYS_PASS', 'HUD47_NATIVE67_STATE1_PASS',
                     'HUD47_DECLINE_SCRIPT_COURSE_PASS', 'HUD47_DECLINE_SCRIPT_RETIRE_PASS',
                     'HUD47_DECLINE_PROMPT_PASS', 'CAREER_AWARDS28_DECLINE_COMPONENT_PASS',
                     'PLAYER_DYNAMIC_LIFETIME_PASS', 'GRID_STREAM_PASS', 'RENDERER_PROCESS_PASS')
                    if environment.get('SSX3_NATIVE_TEST_HUD47_DECLINE') else
                    ('CAREER_AWARDS28_MENUSYS_PASS',
                     'CAREER_AWARDS28_CHALLENGE_FAILURE_REUSE_PASS',
                     'CAREER_AWARDS28_CHALLENGE_SUCCESS_PASS',
                     'CAREER_AWARDS28_CHALLENGE_COMPONENT_PASS'))
        if any(marker not in result_text for marker in required):
            code = 'missing challenge component qualification marker'
        if challenge_route12:
            required = ('CAREER_AWARDS28_COLLECTIBLES_PASS',
                        'CAREER_AWARDS28_ROUTE12_PASS',
                        'CAREER_AWARDS28_LATE_FAILURE_PASS',
                        'CAREER_AWARDS28_LATE_FAILURE_REUSE_PASS')
            if any(marker not in result_text for marker in required):
                code = 'missing career recursive reward qualification marker'
    audio46_markers = [marker for flag, marker in (
        ('SSX3_NATIVE_TEST_AUDIO46_FADE', 'AUDIO46_FADE_PASS'),
        ('SSX3_NATIVE_TEST_AUDIO46_METER', 'AUDIO46_METER_PASS'),
        ('SSX3_NATIVE_TEST_AUDIO46_CUE104', 'AUDIO46_CUE104_PASS'),
        ('SSX3_NATIVE_TEST_AUDIO46_COUNTDOWN',
         'AUDIO46_CUE104_PASS' if environment.get('SSX3_NATIVE_TEST_AUDIO46_CUE104') == '1' else 'AUDIO46_COUNTDOWN_PASS'),
    ) if environment.get(flag) == '1']
    if code == 0 and audio46_markers:
        result_text = log_path.read_text()
        if any(marker not in result_text for marker in
               audio46_markers + ['AUDIO46_PULSE23_PARENTS_PASS']):
            code = 'missing audio46 effect or parent retirement qualification marker'
    if code == 0 and environment.get('SSX3_NATIVE_TEST_AUDIO46_PAUSE') == '1':
        result_text = log_path.read_text()
        required = ('AUDIO46_PAUSE_MIDI_PASS', 'AUDIO46_PAUSE_TRANSITION_PASS',
                    'AUDIO46_PAUSE_EFFECT_PASS', 'AUDIO46_PAUSE_RETIRE_PASS',
                    'AUDIO46_PAUSE_PARENTS_PASS', 'GRID_STREAM_PASS', 'RENDERER_PROCESS_PASS')
        if any(marker not in result_text for marker in required):
            code = 'missing pause effect or parent retirement qualification marker'
    if code == 0 and environment.get('SSX3_NATIVE_TEST_AUDIO46_GATES') == '1':
        result_text = log_path.read_text()
        carrier = environment['SSX3_NATIVE_TEST_AUDIO46_GATE_CARRIER'].upper()
        required = ('AUDIO46_PCM16_PASS', 'AUDIO46_POSITIVE_DELAY_PASS',
                    'AUDIO46_' + carrier + '_POSTVOICE_PASS',
                    'AUDIO46_CALLBACK_ERROR_SOURCE_RETIRE', 'AUDIO46_CALLBACK_ERROR_JOIN',
                    'AUDIO46_FIRST_SOUND_RETIRED', 'AUDIO46_MUSIC_ONLY_PASS',
                    'AUDIO46_PARENTS_PASS', 'GRID_STREAM_PASS', 'RENDERER_PROCESS_PASS')
        if any(marker not in result_text for marker in required):
            code = 'missing constructed audio gate or parent retirement qualification marker'
    lifecycle = None
    if row44:
        result_text = log_path.read_text()
        profile = 'map' if row44 in ('mission', 'mission39', 'mission39-two', 'replay41', 'replay41-manager', 'replay41-wscript') else 'stream'
        setup = result_text.count('FIXTURE_LIFECYCLE_SETUP_PASS profile=' + profile)
        cleanup = result_text.count('FIXTURE_LIFECYCLE_CLEANUP_PASS profile=' + profile)
        failures = [line for line in result_text.splitlines()
                    if line.startswith('FIXTURE_LIFECYCLE_STOP ')]
        lifecycle = {'case': row44, 'profile': profile, 'setup_passes': setup,
                     'cleanup_passes': cleanup,
                     'first_failure': failures[0] if failures else None}
        if code == 0:
            branch = ('ROW44_MISSION_METHOD_REUSE_PASS cycles=2' if row44 == 'mission' else
                      'SKY_ALIAS_PASS kind=' + ('1' if row44 == 'self' else '2'))
            required = (branch, 'ROW44_PARENTS_PASS', 'PLAYER_DYNAMIC_LIFETIME_PASS',
                        'GRID_STREAM_PASS', 'RENDERER_PROCESS_PASS')
            if row44 == 'mission39':
                required = ('MISSION39_FACTORY_PASS', 'MISSION39_SCALE_PASS',
                            'MISSION39_RESET_PASS', 'MISSION39_ABORT_REUSE_PASS',
                            'MISSION39_PASS', 'MISSION39_PARENTS_PASS',
                            'PLAYER_DYNAMIC_LIFETIME_PASS', 'GRID_STREAM_PASS',
                            'RENDERER_PROCESS_PASS')
            if row44 == 'mission39-two':
                required = ('MISSION28_OWNER_PASS', 'MISSION39_TWO_PASS',
                            'MISSION39_PARENTS_PASS', 'PLAYER_DYNAMIC_LIFETIME_PASS',
                            'GRID_STREAM_PASS', 'RENDERER_PROCESS_PASS')
            if row44 == 'replay41':
                required = ('REPLAY41_INITIALIZATION_PASS', 'REPLAY41_SERVICES_PASS',
                            'REPLAY41_PLAYER_PREFIX_PASS', 'REPLAY41_TRACK_PASS',
                            'REPLAY41_FINISH_PASS', 'REPLAY41_RESET_TRANSITION_PASS',
                            'REPLAY41_EARLY_FRAME_PASS',
                            'REPLAY41_STOP_PASS', 'REPLAY41_COMPONENT_PASS',
                            'REPLAY41_PARENTS_PASS', 'PLAYER_DYNAMIC_LIFETIME_PASS',
                            'GRID_STREAM_PASS', 'RENDERER_PROCESS_PASS')
            if row44 == 'replay41-surface':
                required = ('REPLAY41_WHOLE_PLAYER_PASS', 'REPLAY41_SUBMODES_PASS',
                            'REPLAY41_AUX_PASS',
                            'REPLAY41_HINTS_PASS',
                            'REPLAY41_PROCESS_PASS',
                            'REPLAY41_SURFACE_RESTORE_PASS', 'REPLAY41_SURFACE_PARTIAL_PASS',
                            'REPLAY41_SURFACE_COMPONENT_PASS', 'REPLAY41_PARENTS_PASS',
                            'PLAYER_DYNAMIC_LIFETIME_PASS', 'GRID_STREAM_PASS',
                            'RENDERER_PROCESS_PASS')
            if row44 == 'replay41-manager':
                required = ('REPLAY41_MANAGER_PASS', 'REPLAY41_PARENTS_PASS',
                            'GAME_SERVICES_COURSE_DESCRIPTOR_PASS', 'PLAYER_DYNAMIC_LIFETIME_PASS',
                            'GRID_STREAM_PASS', 'RENDERER_PROCESS_PASS')
            if row44 == 'replay41-wscript':
                required = ('REPLAY41_WSCRIPT_RESTORE_PASS', 'REPLAY41_WSCRIPT_PARTIAL_PASS',
                            'REPLAY41_WSCRIPT_IDENTITY_PASS', 'REPLAY41_WSCRIPT_LOANS_PASS',
                            'REPLAY41_WSCRIPT_COMPONENT_PASS', 'REPLAY41_PARENTS_PASS',
                            'PLAYER_DYNAMIC_LIFETIME_PASS', 'GRID_STREAM_PASS',
                            'RENDERER_PROCESS_PASS')
            if row44 == 'mission':
                required += ('FIXTURE_LIFECYCLE_RECOVERY_PASS',
                             'FIXTURE_LIFECYCLE_BORROWED_OWNER_PASS profile=map caller_binding_preserved',
                             'FIXTURE_LIFECYCLE_IDEMPOTENCE_PASS profile=map zero_close',
                             'FIXTURE_LIFECYCLE_IDEMPOTENCE_PASS profile=map borrowed_close_repeated',
                             'FIXTURE_LIFECYCLE_IDEMPOTENCE_PASS profile=map owned_close_repeated')
            missing = [marker for marker in required if marker not in result_text]
            if missing:
                code = 'missing qualification markers: ' + ', '.join(missing)
            elif setup < (3 if row44 == 'mission' else 1) or cleanup != setup or failures:
                code = 'incomplete fixture lifecycle or recorded failure'
    if lifecycle is None:
        result_text = log_path.read_text()
        profiles = []
        failures = [line for line in result_text.splitlines()
                    if line.startswith('FIXTURE_LIFECYCLE_STOP ')]
        for profile in ('map', 'stream', 'body'):
            setup = result_text.count('FIXTURE_LIFECYCLE_SETUP_PASS profile=' + profile)
            cleanup = result_text.count('FIXTURE_LIFECYCLE_CLEANUP_PASS profile=' + profile)
            if setup or cleanup:
                profiles.append({'profile': profile, 'setup_passes': setup,
                                 'cleanup_passes': cleanup})
        if profiles or failures:
            lifecycle = {'case': 'production' if environment.get('SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME') else 'detected',
                         'profiles': profiles,
                         'first_failure': failures[0] if failures else None}
            if code == 0 and (failures or any(p['setup_passes'] != p['cleanup_passes']
                                             for p in profiles)):
                code = 'incomplete fixture lifecycle or recorded failure'
        if code == 0 and environment.get('SSX3_NATIVE_TEST_HUD47_PRODUCTION_FRAME'):
            required = ('FIXTURE_LIFECYCLE_SETUP_PASS profile=body',
                        'FIXTURE_LIFECYCLE_CLEANUP_PASS profile=body',
                        'HUD47_PRODUCTION_PARENTS_PASS', 'GRID_STREAM_PASS',
                        'RENDERER_PROCESS_PASS')
            if any(marker not in result_text for marker in required):
                code = 'missing production fixture or outer-parent retirement marker'
    after = resource.getrusage(resource.RUSAGE_CHILDREN)
    print(json.dumps({'exit': code, 'elapsed_s': time.monotonic() - started,
                      'user_s': after.ru_utime - before.ru_utime,
                      'system_s': after.ru_stime - before.ru_stime,
                      'audit': int(audit), 'log': str(log_path),
                      'binary_sha256': binary_sha256,
                      'fixture_lifecycle': lifecycle,
                      'artifacts': str(artifacts) if artifacts is not None else None}))
    return 0 if code == 0 else 1


if __name__ == '__main__':
    sys.exit(main())
