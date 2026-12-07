# EZ exFAT launch abort — root cause and kernel fix

Found while verifying the gbavid plugin (2026-12-07): on the six-profile
exFAT image, all three EZ kernels aborted every plugin launch with the
kernel popup "Make save error" (`Process_savefile` error 5), while the
same launches succeeded on fat32 images. The PocketNES control capture
shows the identical popup, so this was never gbavid-specific.

## Root cause (not the SD model)

The EZ SD harness model was exonerated first: with reply tracing added
temporarily, every SD command in the failing launch window succeeded and
returned sectors byte-identical to the image file, and the kernel's own
FatFs (ff15) compiled on the host returns `FR_NO_FILE` for the same
operations on the same image.

Instrumenting a scratch-built DE kernel narrowed the failure to
`SavefileWrite` → `FileTxn_Begin` in `file_transaction.h`:

1. `Process_savefile` chdirs to `/SYSTEM/SAVER` and calls
   `SavefileWrite("sample.esv", …)` with a *relative* target.
2. `FileTxn_ResolveTarget` resolves it via `f_getcwd`.
3. FatFs cannot report the cwd on exFAT — `f_getcwd` returns `/`
   unconditionally (`ff.c`: “Cannot do getcwd on exFAT and returns root
   path”). The resolved target becomes `/sample.esv`, which fails
   `FileTxn_IsAllowedTarget`, so `FileTxn_Begin` fails before any SD
   traffic and the launch aborts with error 5.

On FAT32 `f_getcwd` returns the real `/SYSTEM/SAVER`, so launches work.
This affects every plugin/game launch that creates a save on exFAT with
the bundled v8.4.3 kernels — including on hardware with those builds.

## Fix (upstreamed: DSSMM PR #32, merged `d410af6`)

Submitted to DSSMM as branch `fix/ez-exfat-filetxn` (commit `096f0c0`),
merged into `dssmm` on 2026-12-07:
<https://github.com/voluptuary/dssmm/pull/32>. Re-verified on current
upstream HEAD before merging: all three kernels rebuild with the fix
(DE 2042280 B `dc682270…`, Omega 2066888 B `73c0872c…`, Blue 2063048 B
`ec54ff59…`, all under the 2 MiB limit), and the rebuilt DE kernel plays
gbavid on the exFAT image in the harness. The pinned prebuilt kernels in
`vendor/offline/kernels/` are unchanged (still abort exFAT launches)
until the offline bundle is refreshed from a post-fix DSSMM release;
the git-ignored local mirrors carry the same fix for harness builds.

In `FileTxn_ResolveTarget` (relative-path branch), when the
getcwd-resolved path is not an allowed FileTxn target, retry with the
`/SYSTEM/SAVER/` prefix (relative FileTxn targets are save files there
by construction):

```c
		if(written <= 0 || (uint32_t)written >= capacity)
			return 0;
		if(!FileTxn_IsAllowedTarget(resolved))
		{
			/* FatFs cannot report the cwd on exFAT (f_getcwd returns "/"),
			 * so a save basename resolved above lands at the root.
			 * Relative FileTxn targets are save files in /SYSTEM/SAVER. */
			written = snprintf(resolved, capacity, "/SYSTEM/SAVER/%s", path);
			if(written <= 0 || (uint32_t)written >= capacity)
				return 0;
		}
```

Applied identically to the three git-ignored local mirrors in this
workspace (they are not tracked by pogo.gba; the fix belongs in the
DSSMM repository):

- `harnesses/third_party/dssmm/ezfomegade/source/file_transaction.h`
- `harnesses/third_party/dssmm/ezfomega/source/file_transaction.h`
- `harnesses/third_party/dssmm/ezfblue/targets/blue/source/file_transaction.h`

The pinned prebuilt kernels in `vendor/offline/kernels/` are unchanged
and still abort exFAT launches; select source-built kernels via
`EZ_DE_KERNEL_GBA` / `EZ_OMEGA_KERNEL_GBA` / `EZ_BLUE_KERNEL_GBA` to use
the fix.

## Verification (mGBA harness, 2026-12-07)

Rebuilt kernels (devkitARM, in place in the mirrors):

- DE `ezfomegade.gba` SHA-256 `a5a6f674…` (2030680 B)
- Omega `ezfomega.gba` SHA-256 `2ac3834f…` (2054896 B)
- Blue `ezbluekernel-development.gba` SHA-256 `1399c48b…` (2051664 B)

With those kernels selected, `scripts/verify-six-profile-image.sh`
(`PLUGIN_NAME=agv`, gbavid test image) passes and **all six captures
show playing video** on the pristine 4 GiB exFAT image, including the
three EZ lanes that previously stopped at the popup. Each rebuilt EZ
kernel was also run individually on an exFAT image (video playing,
`failures=0`).

Physical EZ hardware behavior with rebuilt kernels remains
`UNVERIFIED`.
