@ Modified in this repository: converted from ARM SDT assembly to
@ GNU as (see tools/sdt2gas.py and ../ADAPTATION.md).
	.extern void
	.extern empty_R
	.extern empty_W
	.extern empty_IO_W
	.extern ram_R
	.extern ram_W
	.extern sram_R
	.extern sram_W
	.extern sram_W2
	.extern cdram_W
	.extern scdram_W
	.extern rom_R0
	.extern rom_W
	.extern bytecopy_
	.extern memset_
	.extern memorr_
