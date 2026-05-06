	.option      nopic
	.attribute   arch, "rv32i2p1_m2p0_a2p1_f2p2_d2p2_c2p0_v1p0_zicsr2p0_zifencei2p0_zmmul1p0_zaamo1p0_zalrsc1p0_zca1p0_zcd1p0_zcf1p0_zve32f1p0_zve32x1p0_zve64d1p0_zve64f1p0_zve64x1p0_zvl128b1p0_zvl32b1p0_zvl64b1p0"
	.attribute   unaligned_access, 0
	.attribute   stack_align, 16
	.text
	.align       1
	.globl       _start
	.type        _start, @function
	.option      norvc
_start:
	addi         x1, zero, 2000
outer:
	addi         x2, zero, 2000
	slli         x2, x2, 4
loop:
	addi         x10, x10, 1
	addi         x10, x10, 1
	srli         x3, x3, 2
	srai         x4, x4, 1
	slt          x5, x3, x4
	sltu         x6, x3, x4
	addi         x7, x7, 13
	sw           x7, 0(x8)
	lw           x9, 0(x8)                                                                                                                                                                                             #
	addi         x2, x2, -1
	bnez         x2, loop
	addi         x1, x1, -1
	bnez         x1, outer
	mret
	.size        _start, .-_start
.ident "GCC:
	(g5115c7e44) 15.2.0"
	.section     .note.GNU-stack,"",@progbits
