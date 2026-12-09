@ Modified in this repository: converted from ARM SDT assembly to
@ GNU as (see tools/sdt2gas.py and ../ADAPTATION.md).
	.extern thumbcall_r1
	.extern IO_reset_
	.extern IO_R
	.extern IO_W
	.extern psg_write_ptr
 @ 	IMPORT joypad_write_ptr
	.extern suspend
	.extern refreshPCEjoypads
	.extern serialinterrupt
	.extern vbaprint
