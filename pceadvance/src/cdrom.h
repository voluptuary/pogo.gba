@ Modified in this repository: converted from ARM SDT assembly to
@ GNU as (see tools/sdt2gas.py and ../ADAPTATION.md).
	.extern CD_reset_
	.extern CDROM_R
	.extern CDROM_W
	.extern updatecdrom
	.extern cdirqreq
