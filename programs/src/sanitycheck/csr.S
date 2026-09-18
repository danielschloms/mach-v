	.option    nopic
	.attribute unaligned_access, 0
	.attribute stack_align, 16
	.text
	.align     1
	.globl     main
	.type      main, @function
	.option    norvc
main:
	csrr       a0, mvendorid
	ret
	.size      main, .-main
	.section   .note.GNU-stack,"",@progbits
