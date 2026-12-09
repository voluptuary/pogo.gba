@ Modified in this repository: converted from ARM SDT assembly to
@ GNU as (see tools/sdt2gas.py and ../ADAPTATION.md).
	.extern Sound_reset_
	.extern timer1interrupt
	.extern updatesound
	.extern soundmode
	.extern PSG_R
	.extern PSG_W_OFF
	.extern PSG_W
	.extern Vbl_Sound_1
	.extern Vbl_Sound_2
