@ Modified in this repository: converted from ARM SDT assembly to
@ GNU as (see tools/sdt2gas.py and ../ADAPTATION.md).
	.extern _03
	.extern _13
	.extern _23
	.extern vdc_init
	.extern VDC_reset_
	.extern VCE_R
	.extern VCE_W
	.extern VDC_R
	.extern VDC_W
	.extern debug_
	.extern map_palette
	.extern newframe
	.extern endframe
	.extern flipsizeTable
	.extern vdcstate
	.extern scrollbuff
	.extern bgrbuff
	.extern newX
	.extern VDC_CR_L_W
	.extern VdcHdr_L_W
	.extern SF2Mapper

