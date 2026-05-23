	.option      nopic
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
	.section     .note.GNU-stack,"",@progbits
