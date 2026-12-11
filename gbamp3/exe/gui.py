#!/usr/bin/env python3
"""GBAmp3 Re-encoder — single-file Windows GUI.

Built with PyInstaller (--onefile --windowed) into one self-contained
GBAmp3-Reencoder.exe: CPython + Tkinter GUI + a static ffmpeg.exe are
all inside it. No installer, no Python/FFmpeg install needed on the
target machine, works fully offline.

Usage modes:
  GBAmp3-Reencoder.exe                  -> open the GUI
  GBAmp3-Reencoder.exe folder [folder|file ...]
                                        -> open the GUI with paths queued
  GBAmp3-Reencoder.exe --mp3-encode <folder> <outfolder> <rate> <bitrate_kbps> <overwrite:0|1> [normalize:0|1]
                         (legacy 4-arg form without <outfolder> defaults
                         the output to <folder>/GBAmp3)
                                        -> hidden headless batch mode used
                                           by the GUI (same child-process
                                           pattern as gbavid/exe/gui.py)

What it does: finds every .mp3 under the chosen folder (recursively,
skipping the output folder itself), re-encodes each to mono at the
selected sample rate/bitrate with FFmpeg, and writes the copies into
the output folder (default <folder>/GBAmp3, user-definable in the
GUI) preserving relative paths and ID3 metadata. Partial files are
staged inside the output folder and renamed on success. All temp
locations are pinned to the output folder (TEMP/TMP/TMPDIR env for
FFmpeg's av_tempfile, Python tempfile, and our staging files), the
bundled ffmpeg runs from a copy staged in the output folder, and
every child process is spawned windowless (CREATE_NO_WINDOW) so a
batch never pops up console windows.

Defaults (22050 Hz mono, 64 kbps) target the GBAmp3 plugin's
performance envelope on ARM7TDMI (see ../README.md). For the
smoothest playback on long/loud files use 16000 Hz (decode load
scales with sample rate) and/or the loudnorm option, which
normalizes loudness to -16 LUFS / -2 dBTP instead of passing
hot masters through at full level.
"""

import os
import queue as queue_mod
import subprocess
import sys
import tempfile
import threading

try:
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk
except ImportError:  # headless encode mode does not need Tk
    tk = ttk = filedialog = messagebox = None

APP_TITLE = "GBAmp3 Re-encoder — mono / 22050 Hz MP3 copies for GBAmp3"
APP_VERSION = "1.2.0"

RATE_CHOICES = [
    ("22050 Hz (recommended for GBAmp3)", "22050"),
    ("16000 Hz (smoothest playback, voice-grade)", "16000"),
    ("32000 Hz", "32000"),
    ("44100 Hz (original rate class)", "44100"),
]
BITRATE_CHOICES = [
    ("64 kbps (recommended)", "64k"),
    ("48 kbps (smaller)", "48k"),
    ("96 kbps", "96k"),
    ("128 kbps (best quality)", "128k"),
]

OUT_DIRNAME = "GBAmp3"


def _no_window_kwargs():
    """subprocess kwargs that keep console children windowless.

    Without CREATE_NO_WINDOW every ffmpeg invocation pops up its own
    console window (hundreds during a batch). Pattern mirrors
    gbavid/exe/gui.py."""
    if sys.platform != "win32":
        return {}
    startupinfo = subprocess.STARTUPINFO()
    startupinfo.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startupinfo.wShowWindow = 0  # SW_HIDE
    return {
        "creationflags": getattr(subprocess, "CREATE_NO_WINDOW", 0x08000000),
        "startupinfo": startupinfo,
    }


def find_mp3s(root, out_root=None):
    """All .mp3 files under root (recursive).

    Skips the actual output folder and the default <root>/GBAmp3
    folder, so previous outputs are never re-encoded as sources."""
    root = os.path.abspath(root)
    skip = {os.path.join(root, OUT_DIRNAME)}
    if out_root:
        skip.add(os.path.abspath(out_root))
    found = []
    for dirpath, dirnames, filenames in os.walk(root):
        # Do not descend into output folders.
        dirnames[:] = [d for d in dirnames
                       if os.path.join(dirpath, d) not in skip]
        for name in filenames:
            if name.lower().endswith(".mp3"):
                found.append(os.path.join(dirpath, name))
    found.sort(key=lambda p: os.path.relpath(p, root).lower())
    return found


def ffmpeg_exe():
    """Bundled ffmpeg.exe when frozen; plain ffmpeg on PATH otherwise."""
    if getattr(sys, "frozen", False):
        return os.path.join(sys._MEIPASS, "ffmpeg.exe")
    return "ffmpeg"


def _encoder_in_output(out_root):
    """ffmpeg path for a batch: when frozen, a copy staged in the
    output folder, so the encoder itself runs from the output
    location rather than PyInstaller's temp extraction directory.
    Returns (exe_path, staged_path_or_None)."""
    exe = ffmpeg_exe()
    if not getattr(sys, "frozen", False):
        return exe, None
    staged = os.path.join(out_root, ".gbamp3-ffmpeg.exe")
    try:
        if not (os.path.isfile(staged)
                and os.path.getsize(staged) == os.path.getsize(exe)):
            import shutil
            shutil.copyfile(exe, staged)
        return staged, staged
    except OSError:
        return exe, None


def encode_one(src, dst, rate, bitrate_kbps, exe=None, norm=False):
    """Encode src -> dst via a .tmp.mp3 staging file in the output dir.

    Returns (ok, message). The staging file lives next to the final
    output and is removed on failure / renamed on success.
    """
    tmp = dst + ".tmp.mp3"
    parent = os.path.dirname(dst)
    if parent:
        os.makedirs(parent, exist_ok=True)
    cmd = [
        exe or ffmpeg_exe(), "-y", "-v", "error",
        "-i", src,
        "-vn", "-ac", "1", "-ar", str(rate),
        "-codec:a", "libmp3lame", "-b:a", str(bitrate_kbps),
        "-id3v2_version", "3",
    ]
    if norm:
        cmd += ["-af", "loudnorm=I=-16:TP=-2:LRA=11"]
    cmd.append(tmp)
    try:
        proc = subprocess.run(cmd, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, text=True,
                              **_no_window_kwargs())
    except OSError as e:
        return False, f"cannot run ffmpeg: {e}"
    if proc.returncode != 0 or not os.path.isfile(tmp) or os.path.getsize(tmp) == 0:
        try:
            if os.path.isfile(tmp):
                os.remove(tmp)
        except OSError:
            pass
        tail = (proc.stdout or "").strip().splitlines()
        return False, (tail[-1] if tail else f"ffmpeg exit {proc.returncode}")
    os.replace(tmp, dst)
    return True, f"{os.path.getsize(dst) // 1024} KiB"


def encode_folder(folder, out_root, rate, bitrate_kbps, overwrite, log,
                  norm=False):
    """Batch encode folder -> out_root; log(msg) receives progress lines.

    Returns (ok, failed). Every temp location (FFmpeg av_tempfile via
    TMPDIR/TMP/TEMP, Python tempfile, our .tmp.mp3 staging) is pinned
    to the output folder, and the bundled ffmpeg runs from a copy
    staged there -- nothing is written to the system temp folder.
    """
    folder_abs = os.path.abspath(folder)
    out_root = os.path.abspath(out_root)
    if out_root == folder_abs:
        log("Output folder must differ from the music folder "
            "(sources would be overwritten).")
        return 0, 1
    files = find_mp3s(folder_abs, out_root)
    if not files:
        log(f"No .mp3 files found under {folder_abs}")
        return 0, 0
    os.makedirs(out_root, exist_ok=True)
    # Pin temp dirs to the output folder (pattern from gbavid/exe):
    # FFmpeg's av_tempfile() checks TMPDIR before TMP/TEMP, and
    # tempfile may already have cached the system temp default.
    for var in ("TEMP", "TMP", "TMPDIR"):
        os.environ[var] = out_root
    tempfile._tempdir = None
    tempfile.tempdir = tempfile.gettempdir()
    exe, cleanup = _encoder_in_output(out_root)
    log(f"{len(files)} file(s) -> {out_root} @ {rate} Hz mono, {bitrate_kbps}"
        + (" loudnorm" if norm else ""))
    log(f"encoder: {exe}")
    ok = failed = skipped = 0
    try:
        for i, src in enumerate(files, 1):
            rel = os.path.relpath(src, folder_abs)
            dst = os.path.join(out_root, rel)
            if os.path.isfile(dst) and not overwrite:
                skipped += 1
                log(f"[{i}/{len(files)}] SKIP (exists) {rel}")
                continue
            good, msg = encode_one(src, dst, rate, bitrate_kbps, exe, norm)
            if good:
                ok += 1
                log(f"[{i}/{len(files)}] OK {rel} ({msg})")
            else:
                failed += 1
                log(f"[{i}/{len(files)}] FAIL {rel}: {msg}")
    finally:
        if cleanup:
            try:
                os.remove(cleanup)
            except OSError:
                pass
    log(f"Done: {ok} encoded, {failed} failed, {skipped} skipped")
    return ok, failed


def _log_print(msg):
    # Logging must never abort an encode: under Wine the GUI-subsystem
    # stdout handle can be invalid, and a closed pipe (reader gone)
    # raises OSError [Errno 22/32] on flush. Drop the line instead.
    try:
        print(msg, flush=True)
        return
    except BrokenPipeError:
        try:
            devnull = os.open(os.devnull, os.O_WRONLY)
            os.dup2(devnull, sys.stdout.fileno())
        except Exception:
            pass
        return
    except OSError:
        pass
    try:
        print(msg, file=sys.stderr, flush=True)
    except Exception:
        pass


def headless_main(argv):
    norm = False
    # The GUI reads our stdout through a pipe: without line buffering
    # Python block-buffers it and progress lines only appear in
    # batches (or at exit), so the log window looks frozen.
    try:
        sys.stdout.reconfigure(line_buffering=True)
    except Exception:
        pass
    # Current: --mp3-encode <folder> <outfolder> <rate> <bitrate> <overwrite>
    # Legacy:  --mp3-encode <folder> <rate> <bitrate> <overwrite>
    if len(argv) == 7:
        folder, out_root, rate, bitrate, overwrite, norm = (
            argv[1], argv[2], argv[3], argv[4], argv[5] == "1",
            argv[6] == "1")
    elif len(argv) == 6:
        folder, out_root, rate, bitrate, overwrite = (
            argv[1], argv[2], argv[3], argv[4], argv[5] == "1")
    elif len(argv) == 5:
        folder, rate, bitrate, overwrite = (
            argv[1], argv[2], argv[3], argv[4] == "1")
        out_root = os.path.join(os.path.abspath(folder), OUT_DIRNAME)
    else:
        _log_print("usage: --mp3-encode <folder> <outfolder> <rate> "
                   "<bitrate_kbps> <overwrite:0|1> [normalize:0|1]")
        return 2
    if not os.path.isdir(folder):
        _log_print(f"not a folder: {folder}")
        return 2
    if not out_root:
        out_root = os.path.join(os.path.abspath(folder), OUT_DIRNAME)
    ok, failed = encode_folder(folder, out_root, rate, bitrate,
                               overwrite,
                               _log_print, norm)
    return 1 if failed else 0

class App:
    def __init__(self, root, initial_paths):
        self.root = root
        self.root.title(APP_TITLE)
        self.root.geometry("680x460")
        self.proc = None
        self.log_q = queue_mod.Queue()
        self._setting_output = False
        self._output_touched = False
        self.folder_var = tk.StringVar(value="")
        self.output_var = tk.StringVar(value="")
        # Remember when the user edits the output folder by hand so a
        # later source-folder change does not clobber their choice;
        # programmatic default sets are guarded by _setting_output.
        self.output_var.trace_add("write", self._output_edited)
        self.rate_var = tk.StringVar(value=RATE_CHOICES[0][1])
        self.bitrate_var = tk.StringVar(value=BITRATE_CHOICES[0][1])
        self.overwrite_var = tk.BooleanVar(value=False)
        self.norm_var = tk.BooleanVar(value=False)

        top = ttk.Frame(root, padding=8)
        top.pack(fill="x")
        ttk.Label(top, text="Music folder:").pack(side="left")
        ttk.Entry(top, textvariable=self.folder_var).pack(
            side="left", fill="x", expand=True, padx=6)
        ttk.Button(top, text="Browse…", command=self.browse).pack(side="left")

        out_top = ttk.Frame(root, padding=(8, 0))
        out_top.pack(fill="x")
        ttk.Label(out_top, text="Output folder:").pack(side="left")
        ttk.Entry(out_top, textvariable=self.output_var).pack(
            side="left", fill="x", expand=True, padx=6)
        ttk.Button(out_top, text="Browse…",
                   command=self.browse_output).pack(side="left")

        opts = ttk.Frame(root, padding=(8, 0))
        opts.pack(fill="x")
        ttk.Label(opts, text="Sample rate:").pack(side="left")
        ttk.Combobox(opts, textvariable=self.rate_var, width=34,
                     values=[label for label, _ in RATE_CHOICES],
                     state="readonly").pack(side="left", padx=(4, 12))
        # Map display labels back to values through the choice lists.
        self.rate_box = opts.winfo_children()[-1]
        ttk.Label(opts, text="Bitrate:").pack(side="left")
        self.bitrate_box = ttk.Combobox(
            opts, textvariable=self.bitrate_var, width=26,
            values=[label for label, _ in BITRATE_CHOICES],
            state="readonly")
        self.bitrate_box.pack(side="left", padx=(4, 12))
        ttk.Checkbutton(opts, text="Overwrite existing",
                        variable=self.overwrite_var).pack(side="left")

        mid = ttk.Frame(root, padding=(8, 8))
        mid.pack(fill="both", expand=True)
        self.file_list = tk.Listbox(mid, height=8)
        self.file_list.pack(fill="both", expand=True)

        btns = ttk.Frame(root, padding=(8, 0))
        btns.pack(fill="x")
        self.encode_btn = ttk.Button(btns, text="Encode",
                                     command=self.start_encode)
        self.encode_btn.pack(side="left")
        self.cancel_btn = ttk.Button(btns, text="Cancel", command=self.cancel,
                                     state="disabled")
        self.cancel_btn.pack(side="left", padx=6)
        ttk.Checkbutton(btns, text="Normalize loudness",
                        variable=self.norm_var).pack(side="left", padx=6)
        self.log_box = tk.Text(root, height=10, wrap="word")
        self.log_box.pack(fill="both", expand=True, padx=8, pady=8)

        # Seed combobox display text with the defaults' labels.
        self.rate_box.set(RATE_CHOICES[0][0])
        self.bitrate_box.set(BITRATE_CHOICES[0][0])

        for p in initial_paths:
            if os.path.isdir(p):
                self._set_folder(p)
            elif os.path.isfile(p):
                self._set_folder(os.path.dirname(os.path.abspath(p)))
        self.root.after(100, self.drain_log)

    def _choice_value(self, options, current):
        for label, value in options:
            if current == label:
                return value
        return current

    def _output_edited(self, *_args):
        if not self._setting_output:
            self._output_touched = True

    def _set_folder(self, folder):
        self.folder_var.set(folder)
        if folder and not self._output_touched:
            self._setting_output = True
            try:
                self.output_var.set(
                    os.path.join(os.path.abspath(folder), OUT_DIRNAME))
            finally:
                self._setting_output = False
        self.refresh_list()

    def browse(self):
        folder = filedialog.askdirectory(title="Choose music folder")
        if folder:
            self._set_folder(folder)

    def browse_output(self):
        folder = filedialog.askdirectory(
            title="Choose output folder (created if needed)")
        if folder:
            self.output_var.set(folder)
            self.refresh_list()

    def refresh_list(self):
        self.file_list.delete(0, "end")
        folder = self.folder_var.get().strip()
        if folder and os.path.isdir(folder):
            out = self.output_var.get().strip()
            for f in find_mp3s(folder, out or None):
                self.file_list.insert("end", os.path.relpath(
                    f, os.path.abspath(folder)))

    def log(self, msg):
        self.log_q.put(msg)

    def drain_log(self):
        try:
            while True:
                msg = self.log_q.get_nowait()
                self.log_box.insert("end", msg + "\n")
                self.log_box.see("end")
        except queue_mod.Empty:
            pass
        except Exception:
            pass  # never let the pump chain die silently
        try:
            self.root.after(100, self.drain_log)
        except Exception:
            pass

    def start_encode(self):
        folder = self.folder_var.get().strip()
        if not folder or not os.path.isdir(folder):
            messagebox.showwarning(APP_TITLE, "Choose a music folder first.")
            return
        folder = os.path.abspath(folder)
        out_root = self.output_var.get().strip()
        if not out_root:
            out_root = os.path.join(folder, OUT_DIRNAME)
        out_root = os.path.abspath(out_root)
        if out_root == folder:
            messagebox.showwarning(
                APP_TITLE,
                "Output folder must differ from the music folder.")
            return
        # The combobox textvariable holds the display label once shown;
        # resolve label-or-value back to the encode value either way.
        def resolve(options, box_text, var_value):
            for label, value in options:
                if box_text == label or var_value == value:
                    return value
            return var_value
        rate = resolve(RATE_CHOICES, self.rate_box.get(), self.rate_var.get())
        bitrate = resolve(BITRATE_CHOICES, self.bitrate_box.get(),
                          self.bitrate_var.get())
        overwrite = "1" if self.overwrite_var.get() else "0"
        norm = "1" if self.norm_var.get() else "0"
        try:
            os.makedirs(out_root, exist_ok=True)
        except OSError as exc:
            messagebox.showwarning(
                APP_TITLE, f"Cannot create output folder: {exc}")
            return
        env = dict(os.environ)
        for var in ("TEMP", "TMP", "TMPDIR"):
            env[var] = out_root
        env["PYTHONUNBUFFERED"] = "1"
        args = [sys.executable, "--mp3-encode", folder, out_root,
                rate, bitrate, overwrite, norm]
        self.encode_btn.config(state="disabled")
        self.cancel_btn.config(state="normal")
        self.proc = subprocess.Popen(
            args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            text=True, bufsize=1, env=env, **_no_window_kwargs())
        threading.Thread(target=self._pump, daemon=True).start()
        threading.Thread(target=self._wait_proc, daemon=True).start()

    def _pump(self):
        proc = self.proc
        if proc is None or proc.stdout is None:
            return
        # readline loop (not for-line iteration, whose hidden buffer
        # can hold lines back): each child line reaches the log box
        # as soon as the child writes it.
        while True:
            line = proc.stdout.readline()
            if not line:
                break
            self.log(line.rstrip("\r\n"))

    def _wait_proc(self):
        rc = self.proc.wait()
        self.log(f"Encode finished (exit {rc}).")
        self.root.after(0, self._encode_done)

    def _encode_done(self):
        self.proc = None
        self.encode_btn.config(state="normal")
        self.cancel_btn.config(state="disabled")
        self.refresh_list()

    def cancel(self):
        if self.proc is not None:
            try:
                if os.name == "nt":
                    subprocess.run(["taskkill", "/T", "/F", "/PID",
                                    str(self.proc.pid)],
                                   stdout=subprocess.DEVNULL,
                                   stderr=subprocess.DEVNULL,
                                   **_no_window_kwargs())
                else:
                    self.proc.terminate()
            except OSError:
                pass


def main():
    if len(sys.argv) > 1 and sys.argv[1] == "--mp3-encode":
        sys.exit(headless_main(sys.argv[1:]))
    root = tk.Tk()
    App(root, sys.argv[1:])
    root.mainloop()


if __name__ == "__main__":
    main()
