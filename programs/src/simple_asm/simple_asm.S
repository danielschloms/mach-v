	.option    nopic
	.attribute unaligned_access, 0
	.attribute stack_align, 16
	.text
	.align     1
	.globl     main
	.type      main, @function
	.option    norvc
main:
	la         t0, __ram
	addi       t1, zero, 2
	csrr       a3, mvendorid
# outer:
# 	addi       t2, zero, 2
# 	slli       t2, t2, 4
# loop:
# 	addi       t3, t3, 1
# 	addi       t3, t3, 1
# 	srli       t4, t4, 2
# 	srai       t5, t5, 1
# 	slt        t6, t4, t5
# 	sltu       a0, t4, t5
# 	addi       a1, a1, 13
# 	sw         a1, 0(t0)
# 	lw         a2, 0(t0)
# 	addi       t2, t2, -1
# 	bnez       t2, loop
# 	addi       t1, t1, -1
# 	bnez       t1, outer
	ret
	.size      main, .-main
	.section   .note.GNU-stack,"",@progbits
