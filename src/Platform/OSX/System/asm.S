#if defined(__x86_64__)

.globl _setmcontext
_setmcontext:
	movq	16(%rdi), %rsi
	movq	24(%rdi), %rdx
	movq	32(%rdi), %rcx
	movq	40(%rdi), %r8
	movq	48(%rdi), %r9
	movq	56(%rdi), %rax
	movq	64(%rdi), %rbx
	movq	72(%rdi), %rbp
	movq	80(%rdi), %r10
	movq	88(%rdi), %r11
	movq	96(%rdi), %r12
	movq	104(%rdi), %r13
	movq	112(%rdi), %r14
	movq	120(%rdi), %r15
	movq	184(%rdi), %rsp
	pushq	160(%rdi)	/* new %eip */
	movq	8(%rdi), %rdi
	ret

.globl _getmcontext
_getmcontext:
	movq	%rdi, 8(%rdi)
	movq	%rsi, 16(%rdi)
	movq	%rdx, 24(%rdi)
	movq	%rcx, 32(%rdi)
	movq	%r8, 40(%rdi)
	movq	%r9, 48(%rdi)
	movq	$1, 56(%rdi)	/* %rax */
	movq	%rbx, 64(%rdi)
	movq	%rbp, 72(%rdi)
	movq	%r10, 80(%rdi)
	movq	%r11, 88(%rdi)
	movq	%r12, 96(%rdi)
	movq	%r13, 104(%rdi)
	movq	%r14, 112(%rdi)
	movq	%r15, 120(%rdi)

	movq	(%rsp), %rcx	/* %rip */
	movq	%rcx, 160(%rdi)
	leaq	8(%rsp), %rcx	/* %rsp */
	movq	%rcx, 184(%rdi)

	movq	32(%rdi), %rcx	/* restore %rcx */
	movq	$0, %rax
	ret

#elif defined(__aarch64__)

/*
 * ARM64 (Apple Silicon / AAPCS64). Layout of struct mcontext: see Context.h.
 * getmcontext saves callee-saved state and returns 0; when resumed via
 * setmcontext, getmcontext returns 1. Platform register x18 is never touched.
 */
	.text
	.p2align 2
.globl _getmcontext
_getmcontext:
	mov	x9, #1
	str	x9, [x0, #0]		/* x0 on resume = return value 1 */
	stp	x19, x20, [x0, #8]
	stp	x21, x22, [x0, #24]
	stp	x23, x24, [x0, #40]
	stp	x25, x26, [x0, #56]
	stp	x27, x28, [x0, #72]
	stp	x29, x30, [x0, #88]	/* fp, lr */
	mov	x9, sp
	str	x9, [x0, #104]		/* sp */
	str	x30, [x0, #112]		/* resume address = return address */
	stp	d8, d9, [x0, #120]
	stp	d10, d11, [x0, #136]
	stp	d12, d13, [x0, #152]
	stp	d14, d15, [x0, #168]
	mov	x0, #0
	ret

	.p2align 2
.globl _setmcontext
_setmcontext:
	ldp	x19, x20, [x0, #8]
	ldp	x21, x22, [x0, #24]
	ldp	x23, x24, [x0, #40]
	ldp	x25, x26, [x0, #56]
	ldp	x27, x28, [x0, #72]
	ldp	x29, x30, [x0, #88]	/* fp, lr */
	ldr	x9, [x0, #104]
	mov	sp, x9
	ldp	d8, d9, [x0, #120]
	ldp	d10, d11, [x0, #136]
	ldp	d12, d13, [x0, #152]
	ldp	d14, d15, [x0, #168]
	ldr	x9, [x0, #112]		/* resume address */
	ldr	x0, [x0, #0]		/* start argument, or 1 for resumed context */
	br	x9

#else
#error "Unsupported architecture for the OSX context switch"
#endif
