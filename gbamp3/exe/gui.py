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
  GBAmp3-Reencoder.exe --mp3-encode <folder> <rate> <bitrate_kbps> <overwrite:0|1>
                                        -> hidden headless batch mode used
                                           by the GUI (same child-process
                                           pattern as gbavid/exe/gui.py)

What it does: finds every .mp3 under the chosen folder (recursively,
skipping the output folder itself), re-encodes each to mono at the
selected sample rate/bitrate with FFmpeg, and writes the copies into
<folder>/GBAmp3/ preserving relative paths and ID3 metadata. Partial
files are staged inside the output folder and renamed on success;
nothing is written next to the sources or to the system temp folder
except inside that output folder (and the success result there).

Defaults (22050 Hz mono, 64 kbps) target the GBAmp3 plugin's
performance envelope on ARM7TDMI (see ../README.md).
"""

import os
import queue as queue_mod
import subprocess
import sys
import threading

try:
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk
except ImportError:  # headless encode mode does not need Tk
    tk = ttk = filedialog = messagebox = None

APP_TITLE = "GBAmp3 Re-encoder — mono / 22050 Hz MP3 copies for GBAmp3"
APP_VERSION = "1.0.0"

RATE_CHOICES = [
    ("22050 Hz (recommended for GBAmp3)", "22050"),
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


def find_mp3s(root):
    """All .mp3 files under root (recursive), skipping the output folder."""
    root = os.path.abspath(root)
    out_root = os.path.join(root, OUT_DIRNAME)
    found = []
    for dirpath, dirnames, filenames in os.walk(root):
        # Do not descend into the output folder itself.
        dirnames[:] = [d for d in dirnames
                       if os.path.join(dirpath, d) != out_root]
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


def encode_one(src, dst, rate, bitrate_kbps):
    """Encode src -> dst via a .tmp.mp3 staging file in the output dir.

    Returns (ok, message). The staging file lives next to the final
    output and is removed on failure / renamed on success.
    """
    tmp = dst + ".tmp.mp3"
    parent = os.path.dirname(dst)
    if parent:
        os.makedirs(parent, exist_ok=True)
    cmd = [
        ffmpeg_exe(), "-y", "-v", "error",
        "-i", src,
        "-vn", "-ac", "1", "-ar", str(rate),
        "-codec:a", "libmp3lame", "-b:a", str(bitrate_kbps),
        "-id3v2_version", "3",
        tmp,
    ]
    try:
        proc = subprocess.run(cmd, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, text=True)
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


def encode_folder(folder, rate, bitrate_kbps, overwrite, log):
    """Batch encode; log(msg) receives progress lines. Returns (ok, failed)."""
    files = find_mp3s(folder)
    if not files:
        log(f"No .mp3 files found under {folder}")
        return 0, 0
    out_root = os.path.join(os.path.abspath(folder), OUT_DIRNAME)
    log(f"{len(files)} file(s) -> {out_root} @ {rate} Hz mono, {bitrate_kbps}")
    ok = failed = skipped = 0
    for i, src in enumerate(files, 1):
        rel = os.path.relpath(src, os.path.abspath(folder))
        dst = os.path.join(out_root, rel)
        if os.path.isfile(dst) and not overwrite:
            skipped += 1
            log(f"[{i}/{len(files)}] SKIP (exists) {rel}")
            continue
        good, msg = encode_one(src, dst, rate, bitrate_kbps)
        if good:
            ok += 1
            log(f"[{i}/{len(files)}] OK {rel} ({msg})")
        else:
            failed += 1
            log(f"[{i}/{len(files)}] FAIL {rel}: {msg}")
    log(f"Done: {ok} encoded, {failed} failed, {skipped} skipped")
    return ok, failed


def headless_main(argv):
    if len(argv) != 5:
        print("usage: --mp3-encode <folder> <rate> <bitrate_kbps> <overwrite:0|1>")
        return 2
    folder, rate, bitrate, overwrite = argv[1], argv[2], argv[3], argv[4] == "1"
    if not os.path.isdir(folder):
        print(f"not a folder: {folder}")
        return 2
    ok, failed = encode_folder(folder, rate, bitrate, overwrite, print)
    return 1 if failed else 0


class App:
    def __init__(self, root, initial_paths):
        self.root = root
        self.root.title(APP_TITLE)
        self.root.geometry("680x460")
        self.proc = None
        self.log_q = queue_mod.Queue()
        self.folder_var = tk.StringVar(value="")
        self.rate_var = tk.StringVar(value=RATE_CHOICES[0][1])
        self.bitrate_var = tk.StringVar(value=BITRATE_CHOICES[0][1])
        self.overwrite_var = tk.BooleanVar(value=False)

        top = ttk.Frame(root, padding=8)
        top.pack(fill="x")
        ttk.Label(top, text="Music folder:").pack(side="left")
        ttk.Entry(top, textvariable=self.folder_var).pack(
            side="left", fill="x", expand=True, padx=6)
        ttk.Button(top, text="Browse…", command=self.browse).pack(side="left")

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
        self.encode_btn = ttk.Button(btns, text="Encode to GBAmp3 folder",
                                     command=self.start_encode)
        self.encode_btn.pack(side="left")
        self.cancel_btn = ttk.Button(btns, text="Cancel", command=self.cancel,
                                     state="disabled")
        self.cancel_btn.pack(side="left", padx=6)
        ttk.Label(btns,
                  text="Copies go to <folder>/GBAmp3 (mono, metadata kept)"
                  ).pack(side="left", padx=10)

        self.log_box = tk.Text(root, height=10, wrap="word")
        self.log_box.pack(fill="both", expand=True, padx=8, pady=8)

        # Seed combobox display text with the defaults' labels.
        self.rate_box.set(RATE_CHOICES[0][0])
        self.bitrate_box.set(BITRATE_CHOICES[0][0])

        for p in initial_paths:
            if os.path.isdir(p):
                self.folder_var.set(p)
                self.refresh_list()
            elif os.path.isfile(p):
                folder = os.path.dirname(os.path.abspath(p))
                self.folder_var.set(folder)
                self.refresh_list()
        self.root.after(100, self.drain_log)

    def _choice_value(self, options, current):
        for label, value in options:
            if current == label:
                return value
        return current

    def browse(self):
        folder = filedialog.askdirectory(title="Choose music folder")
        if folder:
            self.folder_var.set(folder)
            self.refresh_list()

    def refresh_list(self):
        self.file_list.delete(0, "end")
        folder = self.folder_var.get().strip()
        if folder and os.path.isdir(folder):
            for f in find_mp3s(folder):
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
        self.root.after(100, self.drain_log)

    def start_encode(self):
        folder = self.folder_var.get().strip()
        if not folder or not os.path.isdir(folder):
            messagebox.showwarning(APP_TITLE, "Choose a music folder first.")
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
        args = [sys.executable, "--mp3-encode", folder, rate, bitrate, overwrite]
        if getattr(sys, "frozen", False):
            args = [sys.executable, "--mp3-encode", folder, rate, bitrate, overwrite]
        self.encode_btn.config(state="disabled")
        self.cancel_btn.config(state="normal")
        self.proc = subprocess.Popen(
            args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            text=True, bufsize=1)
        threading.Thread(target=self._pump, daemon=True).start()
        threading.Thread(target=self._wait_proc, daemon=True).start()

    def _pump(self):
        proc = self.proc
        if proc is None or proc.stdout is None:
            return
        for line in proc.stdout:
            self.log(line.rstrip("\n"))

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
                                   stderr=subprocess.DEVNULL)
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
