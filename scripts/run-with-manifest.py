#!/usr/bin/env python3
"""Run a command and record a reproducible evidence manifest.

Adapted from the evidence-recording pattern of voluptuary/dssmm
`harnesses/run.py` (Apache-2.0): every run records the source commit,
branch, dirty paths, selected environment variables, per-tool versions,
exit status, duration and the complete log next to a JSON manifest.

Example:
    python3 scripts/run-with-manifest.py --label atari-matrix \
        --env A26_MATRIX_AUDIO_MODES --tool python3 --tool gcc \
        -- bash scripts/run-atari-performance-matrix.sh

The command's output is teed to the console and to the log file. The
wrapper exits with the command's status (124 on timeout).
"""
import argparse
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import threading
import time

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_DIR = ROOT / "build" / "manifests"
TERMINATE_GRACE_SECONDS = 5


def git_value(*arguments):
    result = subprocess.run(
        ["git", *arguments], cwd=ROOT, check=False, capture_output=True, text=True
    )
    return result.stdout.strip() if result.returncode == 0 else None


def tool_version(name):
    executable = shutil.which(name)
    if executable is None:
        return {"status": "missing"}
    try:
        result = subprocess.run(
            [executable, "--version"], cwd=ROOT, check=False,
            capture_output=True, text=True, stdin=subprocess.DEVNULL, timeout=10,
        )
    except (subprocess.TimeoutExpired, OSError) as error:
        return {"executable": executable, "status": "error",
                "error": f"{type(error).__name__}: {error}"}
    output = (result.stdout or result.stderr).strip().splitlines()
    return {
        "executable": executable,
        "exit_code": result.returncode,
        "version": output[0] if output else "",
        "status": "ok" if result.returncode == 0 else "error",
    }


def save_manifest(path, manifest):
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    os.replace(temporary, path)


def stop_process_tree(process):
    if process.poll() is not None:
        return
    try:
        os.killpg(process.pid, signal.SIGTERM)
    except ProcessLookupError:
        return
    try:
        process.wait(timeout=TERMINATE_GRACE_SECONDS)
        return
    except subprocess.TimeoutExpired:
        pass
    try:
        os.killpg(process.pid, signal.SIGKILL)
    except ProcessLookupError:
        pass
    process.wait()


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--label", default="run", help="short run name (default: run)")
    parser.add_argument("--manifest", type=Path, help="manifest path (default: build/manifests/<label>-<utc>.json)")
    parser.add_argument("--log", type=Path, help="log path (default: beside the manifest)")
    parser.add_argument("--env", action="append", default=[], metavar="KEY",
                        help="environment variable to record (repeatable)")
    parser.add_argument("--tool", action="append", default=[], metavar="NAME",
                        help="tool whose --version is recorded (repeatable)")
    parser.add_argument("--timeout", type=int, default=0, metavar="SECONDS",
                        help="kill the command after this many seconds (0 = no limit)")
    parser.add_argument("command", nargs=argparse.REMAINDER,
                        help="command to run (use -- before it)")
    args = parser.parse_args(argv)
    command = args.command
    if command and command[0] == "--":
        command = command[1:]
    if not command:
        parser.error("a command is required")
    if args.timeout < 0:
        parser.error("--timeout must be zero or positive")

    timestamp = datetime.now(timezone.utc)
    default_name = f"{args.label}-{timestamp.strftime('%Y%m%dT%H%M%SZ')}-{os.getpid()}"
    manifest_path = args.manifest or DEFAULT_DIR / f"{default_name}.json"
    log_path = args.log or manifest_path.with_suffix(".log")

    dirty_paths = (git_value("status", "--porcelain", "--untracked-files=normal") or "").splitlines()
    manifest = {
        "label": args.label,
        "started_utc": timestamp.isoformat(),
        "source_commit": git_value("rev-parse", "HEAD"),
        "source_branch": git_value("branch", "--show-current") or None,
        "working_tree_dirty": bool(dirty_paths),
        "dirty_paths": dirty_paths,
        "command": command,
        "log": str(log_path),
        "environment": {key: os.environ[key] for key in args.env if key in os.environ},
        "tools": {name: tool_version(name) for name in args.tool},
        "logical_cpus": len(os.sched_getaffinity(0)) if hasattr(os, "sched_getaffinity") else None,
        "timeout_seconds": args.timeout or None,
        "status": "running",
    }
    save_manifest(manifest_path, manifest)

    exit_code = 1
    started = time.monotonic()
    log_path.parent.mkdir(parents=True, exist_ok=True)
    with log_path.open("w", encoding="utf-8", errors="replace") as log:
        process = subprocess.Popen(
            command, cwd=ROOT, stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            text=True, errors="replace", bufsize=1, start_new_session=True,
        )
        timed_out = False
        watchdog = None
        if args.timeout:
            def kill():
                nonlocal timed_out
                timed_out = True
                stop_process_tree(process)

            # The reader below can block on a silent child, so the timeout is
            # enforced by a watchdog instead of process.wait(timeout=...).
            watchdog = threading.Timer(args.timeout, kill)
            watchdog.start()
        try:
            for line in process.stdout:
                sys.stdout.write(line)
                log.write(line)
            exit_code = process.wait()
            if timed_out:
                message = f"Step timed out after {args.timeout} seconds.\n"
                sys.stderr.write(message)
                log.write(message)
                manifest["timed_out"] = True
                exit_code = 124
        except KeyboardInterrupt:
            stop_process_tree(process)
            manifest["interrupted"] = True
            exit_code = 130
        finally:
            if watchdog:
                watchdog.cancel()
    manifest["status"] = (
        "passed" if exit_code == 0 else
        "timed-out" if manifest.get("timed_out") else
        "interrupted" if manifest.get("interrupted") else
        "failed"
    )
    manifest["exit_code"] = exit_code
    manifest["duration_seconds"] = round(time.monotonic() - started, 3)
    manifest["completed_utc"] = datetime.now(timezone.utc).isoformat()
    save_manifest(manifest_path, manifest)
    print(f"Manifest: {manifest_path}")
    return exit_code


if __name__ == "__main__":
    raise SystemExit(main())
