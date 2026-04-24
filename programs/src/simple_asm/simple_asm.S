	.file	"simple.c"
	.option nopic
	# .attribute arch, "rv32i2p1_m2p0_a2p1_f2p2_d2p2_c2p0_zicsr2p0_zifencei2p0_zmmul1p0_zaamo1p0_zalrsc1p0_zca1p0_zcd1p0"
	.attribute unaligned_access, 0
	.attribute stack_align, 16
	.text
	.align	1
	.global _start
  .type   _start, @function
_start:
	addi t0, zero, 1
	addi t1, zero, 1
	and t2, t0, t1
	mret
	.size	_start, .-_start
	.ident	"GCC: (g5115c7e44) 15.2.0"
	.section	.note.GNU-stack,"",@progbits
