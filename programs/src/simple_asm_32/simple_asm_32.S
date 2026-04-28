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
	addi         t0, zero, 1
	addi         t1, zero, 0
	addi         t2, zero, 2
	addi         t3, zero, -1
	addi         t4, zero, -1
	la           x11, __ram
loop:
	srli         t3, t3, 2
	srai         t4, t4, 1
	add          t1, t1, t0
	add          t1, t1, t0
	add          t1, t1, t0
	add          t1, t1, t0
	add          t1, t1, t0
	slt          x30, x28, x29
	sltu         x31, x28, x29
	addi         x12, x12, 13
	sw           x12, 0(x11)
	lw           x10, 0(x11)                                                                                                                                                                                           #
	addi         t2, t2, -1
	bnez         t2, loop

	mret
	.size        _start, .-_start
.ident "GCC:
	(g5115c7e44) 15.2.0"
	.section     .note.GNU-stack,"",@progbits
