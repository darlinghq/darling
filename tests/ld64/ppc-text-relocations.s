# Copyright (C) 2026 Lubos Dolezel

	.text

	.macro HI
	.globl $0
$0:
	lis r3,hi16($1 + $2)
	.endm

	.macro HA
	.globl $0
$0:
	lis r3,ha16($1 + $2)
	.endm

	.macro LO
	.globl $0
$0:
	addi r3,r3,lo16($1 + $2)
	.endm

	.macro LO14
	.globl $0
$0:
	ld r3,lo16($1 + $2)(r3)
	.endm

	HI _case_hi_same_pos,_same_target,4
	HI _case_hi_same_neg,_same_target,-4
	HI _case_hi_same_carry32,_same_target,0x8004
	HI _case_hi_same_cross64,_same_target,0x10004
	HI _case_hi_data_pos,_data_target,4
	HI _case_hi_data_neg,_data_target,-4
	HI _case_hi_data_carry32,_data_target,0x8004
	HI _case_hi_data_cross64,_data_target,0x10004
	HI _case_hi_common_pos,_common_target,4
	HI _case_hi_common_neg,_common_target,-4
	HI _case_hi_common_carry32,_common_target,0x8004
	HI _case_hi_common_cross64,_common_target,0x10004
	HI _case_hi_absolute_pos,_absolute_target,4
	HI _case_hi_absolute_neg,_absolute_target,-4
	HI _case_hi_absolute_carry32,_absolute_target,0x8004
	HI _case_hi_absolute_cross64,_absolute_target,0x10004

	HA _case_ha_same_pos,_same_target,4
	HA _case_ha_same_neg,_same_target,-4
	HA _case_ha_same_carry32,_same_target,0x8004
	HA _case_ha_same_cross64,_same_target,0x10004
	HA _case_ha_data_pos,_data_target,4
	HA _case_ha_data_neg,_data_target,-4
	HA _case_ha_data_carry32,_data_target,0x8004
	HA _case_ha_data_cross64,_data_target,0x10004
	HA _case_ha_common_pos,_common_target,4
	HA _case_ha_common_neg,_common_target,-4
	HA _case_ha_common_carry32,_common_target,0x8004
	HA _case_ha_common_cross64,_common_target,0x10004
	HA _case_ha_absolute_pos,_absolute_target,4
	HA _case_ha_absolute_neg,_absolute_target,-4
	HA _case_ha_absolute_carry32,_absolute_target,0x8004
	HA _case_ha_absolute_cross64,_absolute_target,0x10004

	LO _case_lo_same_pos,_same_target,4
	LO _case_lo_same_neg,_same_target,-4
	LO _case_lo_same_carry32,_same_target,0x8004
	LO _case_lo_same_cross64,_same_target,0x10004
	LO _case_lo_data_pos,_data_target,4
	LO _case_lo_data_neg,_data_target,-4
	LO _case_lo_data_carry32,_data_target,0x8004
	LO _case_lo_data_cross64,_data_target,0x10004
	LO _case_lo_common_pos,_common_target,4
	LO _case_lo_common_neg,_common_target,-4
	LO _case_lo_common_carry32,_common_target,0x8004
	LO _case_lo_common_cross64,_common_target,0x10004
	LO _case_lo_absolute_pos,_absolute_target,4
	LO _case_lo_absolute_neg,_absolute_target,-4
	LO _case_lo_absolute_carry32,_absolute_target,0x8004
	LO _case_lo_absolute_cross64,_absolute_target,0x10004

	LO14 _case_lo14_same_pos,_same_target,4
	LO14 _case_lo14_same_neg,_same_target,-4
	LO14 _case_lo14_same_carry32,_same_target,0x8004
	LO14 _case_lo14_same_cross64,_same_target,0x10004
	LO14 _case_lo14_data_pos,_data_target,4
	LO14 _case_lo14_data_neg,_data_target,-4
	LO14 _case_lo14_data_carry32,_data_target,0x8004
	LO14 _case_lo14_data_cross64,_data_target,0x10004
	LO14 _case_lo14_common_pos,_common_target,4
	LO14 _case_lo14_common_neg,_common_target,-4
	LO14 _case_lo14_common_carry32,_common_target,0x8004
	LO14 _case_lo14_common_cross64,_common_target,0x10004
	LO14 _case_lo14_absolute_pos,_absolute_target,4
	LO14 _case_lo14_absolute_neg,_absolute_target,-4
	LO14 _case_lo14_absolute_carry32,_absolute_target,0x8004
	LO14 _case_lo14_absolute_cross64,_absolute_target,0x10004

	.globl _main_entry
_main_entry:
	b _same_target

	.globl _same_target
_same_target:
	blr
