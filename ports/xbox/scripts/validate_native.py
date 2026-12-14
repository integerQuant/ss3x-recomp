import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import signal
import subprocess
import sys
import time

if os.name == 'nt':
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from windows_validation import acquire_lock, run_windows_stage
else:
    import fcntl
    from native_resources import NativeResourceMonitor

    def acquire_lock(lock):
        fcntl.flock(lock, fcntl.LOCK_EX)


def interrupt(number, frame):
    raise InterruptedError(number, signal.Signals(number).name)


def stop_group(process):
    previous = {number: signal.signal(number, signal.SIG_IGN)
                for number in (signal.SIGINT, signal.SIGTERM)}
    try:
        try:
            os.killpg(process.pid, signal.SIGTERM)
        except ProcessLookupError:
            return
        try:
            process.wait(timeout=3)
        except subprocess.TimeoutExpired:
            pass
        deadline = time.monotonic() + 3
        while time.monotonic() < deadline:
            try:
                os.killpg(process.pid, 0)
            except ProcessLookupError:
                return
            time.sleep(0.02)
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        process.wait()
    finally:
        for number, handler in previous.items():
            signal.signal(number, handler)


def run_stage(command, cwd, environment, output, lock_fd, timeout, resources=None):
    if os.name == 'nt':
        return run_windows_stage(command, cwd, environment, output, timeout, resources)
    started = time.monotonic()
    process = subprocess.Popen(command, cwd=cwd, env=environment, stdout=output,
                               stderr=subprocess.STDOUT, start_new_session=True,
                               pass_fds=(lock_fd,))
    monitor = None
    monitoring_error = None
    try:
        if resources:
            try:
                monitor = NativeResourceMonitor(process.pid, *resources)
                monitor.start()
            except Exception as error:
                monitoring_error = str(error)
        code = process.wait(timeout=timeout)
    except BaseException:
        stop_group(process)
        raise
    finally:
        if monitor:
            try:
                monitor.stop()
            except Exception as error:
                monitoring_error = str(error)
    stop_group(process)
    result = {'exit': code, 'elapsed_s': time.monotonic() - started}
    if monitor:
        result['resources'] = monitor.summary
    if monitoring_error is not None:
        result.setdefault('resources', {})['error'] = monitoring_error
    return result


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--name', required=True)
    parser.add_argument('--prepare-json')
    parser.add_argument('--no-build', action='store_true')
    parser.add_argument('--installed', action='store_true', help='run a Windows diagnostics ZIP executable with arguments after --')
    parser.add_argument('--target', choices=('ssx3_native_lifecycle_test', 'ssx3_native_title', 'ssx3_import', 'ssx3_check', 'ssx3_native_audio_test', 'ssx3_native_movie_test', 'ssx3_native_display_test', 'ssx3_native_storage_test', 'ssx3_native_files_test', 'ssx3_native_host_test'),
                        default='ssx3_native_lifecycle_test')
    parser.add_argument('--build-only', action='store_true')
    parser.add_argument('--audit', action='store_true')
    parser.add_argument('--no-resource-sampling', action='store_true')
    parser.add_argument('--timeout', type=float, default=240)
    parser.add_argument('command', nargs=argparse.REMAINDER)
    args = parser.parse_args()
    if not re.fullmatch(r'[a-z0-9][a-z0-9-]{0,95}', args.name):
        parser.error('name must be a unique lowercase receipt name')
    command = args.command[1:] if args.command[:1] == ['--'] else args.command
    installed = None
    if args.installed:
        if os.name != 'nt' or args.prepare_json or args.build_only or args.target not in ('ssx3_native_lifecycle_test', 'ssx3_native_title'):
            parser.error('--installed requires a Windows lifecycle or title run without preparation')
        if not command:
            parser.error('provide installed executable arguments after --')
        main_root = Path(__file__).resolve().parents[1]
        installed = main_root / ('SSX3.exe' if args.target == 'ssx3_native_title' else args.target + '.exe')
        command.insert(0, str(installed))
        args.no_build = True
    else:
        main_root = Path(__file__).resolve().parents[3]
    if args.timeout <= 0:
        parser.error('provide a positive timeout')
    if args.build_only:
        if command or args.no_build or args.prepare_json:
            parser.error('--build-only cannot combine with a command, --no-build or --prepare-json')
    elif not command:
        parser.error('provide a command after -- or use --build-only')
    try:
        prepare = json.loads(args.prepare_json) if args.prepare_json else None
    except json.JSONDecodeError as error:
        parser.error(str(error))
    if prepare is not None and (not isinstance(prepare, list) or not prepare or
                                any(not isinstance(value, str) for value in prepare)):
        parser.error('prepare-json must be a nonempty JSON array of arguments')
    local = main_root / '.local'
    build = Path(os.environ.get('SSX3_NATIVE_BUILD_DIR', local / 'build/NativeDebug')).resolve()
    reports = Path(os.environ.get('SSX3_NATIVE_REPORTS_DIR', local / 'reports')).resolve()
    lock_path = Path(os.environ.get('SSX3_NATIVE_VALIDATION_LOCK', local / 'locks/native-validation.lock')).resolve()
    reports.mkdir(parents=True, exist_ok=True)
    lock_path.parent.mkdir(parents=True, exist_ok=True)
    paths = {stage: reports / f'{args.name}.{stage}.log'
             for stage in ('prepare', 'build', 'run', 'result')}
    if args.target in ('ssx3_native_title', 'ssx3_native_lifecycle_test') and not args.build_only and not args.no_resource_sampling:
        paths['resources'] = reports / f'{args.name}.resources.log'
    result = {'name': args.name, 'audit': int(args.audit), 'command': command,
              'prepare_command': prepare, 'build_requested': not args.no_build,
              'target': args.target, 'build_only': args.build_only}
    streams = {}
    try:
        for stage, path in paths.items():
            streams[stage] = path.open('x')
        for number in (signal.SIGINT, signal.SIGTERM):
            signal.signal(number, interrupt)
        environment = os.environ.copy()
        environment['SSX3_RUNTIME_AUDIT'] = '1' if args.audit else '0'
        waiting = time.monotonic()
        with lock_path.open('a') as lock:
            print(f'VALIDATION_WAIT name={args.name}', flush=True)
            acquire_lock(lock)
            result['lock_wait_s'] = time.monotonic() - waiting
            print(f'VALIDATION_START name={args.name}', flush=True)
            if prepare:
                result['prepare'] = run_stage(prepare, main_root, environment,
                                              streams['prepare'], lock.fileno(), args.timeout)
                if result['prepare']['exit']:
                    return result['prepare']['exit']
            if not args.no_build:
                build_command = ['cmake', '--build', str(build), '--target',
                                 args.target, '--config', 'Debug', '--parallel', '4']
                result['build'] = run_stage(build_command, main_root, environment,
                                            streams['build'], lock.fileno(), args.timeout)
                if result['build']['exit']:
                    return result['build']['exit']
            directory = build / 'ports/xbox'
            record = directory / f'{args.target}-Debug.path'
            if installed:
                binary = installed
            elif record.is_file():
                binary = Path(record.read_text(encoding='utf-8'))
                if not binary.is_absolute() or binary.name not in (args.target, args.target + '.exe'):
                    raise OSError(f'invalid CMake target path in {record}')
            else:
                binary = directory / (args.target + ('.exe' if os.name == 'nt' else ''))
            result['binary_path'] = str(binary)
            with binary.open('rb') as source:
                result['binary_sha256'] = hashlib.file_digest(source, 'sha256').hexdigest()
            if args.build_only:
                return 0
            result['run'] = run_stage(command, main_root, environment,
                                      streams['run'], lock.fileno(), args.timeout,
                                      (binary, streams['resources']) if 'resources' in streams else None)
            return result['run']['exit']
    except FileExistsError as error:
        print(f'receipt already exists: {error.filename}', file=sys.stderr)
        result['error'] = str(error)
        return 2
    except (OSError, subprocess.TimeoutExpired) as error:
        result['error'] = str(error)
        print(str(error), file=sys.stderr)
        return 1
    finally:
        if 'result' in streams:
            json.dump(result, streams['result'], indent=2)
            streams['result'].write('\n')
        for stream in streams.values():
            stream.close()


if __name__ == '__main__':
    raise SystemExit(main())
