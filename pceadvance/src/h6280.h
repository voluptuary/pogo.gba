@ Modified in this repository: converted from ARM SDT assembly to
@ GNU as (see tools/sdt2gas.py and ../ADAPTATION.md).
	.extern wram_globals0_base
	.extern pce_reset
	.extern checkirqdisable
	.extern cpustate
	.extern rommap
	.extern mapperstate
	.extern dontstop
