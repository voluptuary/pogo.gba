# Vendored host tools (offline workspace)

Build-time tools pinned in this repository so the offline workspace is
self-contained. `../SHA256SUMS` covers every file here; the verification
in `scripts/setup-offline-workspace.py` checks them.

## pceas

PC Engine assembler from the pce-devel/huc project, commit
`54f5c736` ("Merge pull request #130 from jbrandwood/master"), built
from source (`src/mkit/as`, plain `make`) for x86_64 Linux. Used only
to assemble `pceadvance/test-rom/smoke.asm` into
`test-roms/pce-smoke.pce` (see `pceadvance/test-rom/make_smoke.py`,
which looks for this path first).

License: the HuC project predates explicit licensing and its LICENSE
file notes that most contributors neglected to specify redistribution
terms. Per this repository's rule for unstated licenses, treat the
tool as GPL-2.0. If a definitive upstream license is identified,
update this note and `THIRD_PARTY_NOTICES.md` accordingly.

SHA256: `7266f4ceb9181d533750bbc5d67b990bce536ca431addc4d4e29afe9ae8ffc2a`
