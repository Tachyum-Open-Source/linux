/* SPDX-License-Identifier: LGPL-2.1 OR MIT */
/*
 * rseq-tachyum.h
 *
 * RSEQ_SIG is the signature required by the kernel before each abort
 * handler. It must match the value tachyum glibc registers (modern glibc
 * registers rseq for every thread by default, and the abort handlers in
 * these critical sections carry this signature), see glibc
 * sysdeps/unix/sysv/linux/tachyum/bits/rseq.h. It is the "trap 29"
 * instruction (encoding 0x00001d07): an uncommon instruction that raises a
 * trap if it is ever executed, which suits the RSEQ_SIG requirement.
 */
#include <endian.h>

#if defined(__BYTE_ORDER) ? (__BYTE_ORDER == __LITTLE_ENDIAN) : defined(__LITTLE_ENDIAN)
#define RSEQ_SIG	0x00001d07	/* trap 29 */
#else
#error "Currently, RSEQ only supports Little-Endian version"
#endif

/*
 * Tachyum has a single full memory fence ("fence"); "rb"/"wb" are its read
 * and write barriers. Unlike riscv there are no directional acquire/release
 * fences, so acquire and release both use the full fence (this matches the
 * kernel's arch/tachyum/include/asm/barrier.h). It is stronger than strictly
 * required, hence safe.
 */
#define TACHYUM_FENCE(f) \
	__asm__ __volatile__ (#f : : : "memory")
#define rseq_smp_mb()	TACHYUM_FENCE(fence)
#define rseq_smp_rmb()	TACHYUM_FENCE(rb)
#define rseq_smp_wmb()	TACHYUM_FENCE(wb)

/*
 * Temporary registers. GCC accepts only the "rN" spelling in clobber lists,
 * so use the register numbers of the caller-saved temporaries T0-T3
 * (see arch/tachyum/include/asm/abi_flat.h): T0=r2, T1=r3, T2=r4, T3=r5.
 */
#define RSEQ_ASM_TMP_REG_1	"r2"
#define RSEQ_ASM_TMP_REG_2	"r3"
#define RSEQ_ASM_TMP_REG_3	"r4"
#define RSEQ_ASM_TMP_REG_4	"r5"

#define rseq_smp_load_acquire(p)					\
__extension__ ({							\
	rseq_unqual_scalar_typeof(*(p)) ____p1 = RSEQ_READ_ONCE(*(p));	\
	TACHYUM_FENCE(fence);						\
	____p1;								\
})

#define rseq_smp_acquire__after_ctrl_dep()	rseq_smp_rmb()

#define rseq_smp_store_release(p, v)					\
do {									\
	TACHYUM_FENCE(fence);						\
	RSEQ_WRITE_ONCE(*(p), v);					\
} while (0)

/*
 * Instruction words are 4 bytes; the cs descriptor holds a 32-bit
 * version/flags pair and three 64-bit pointers (.word / .dword).
 */
#define __RSEQ_ASM_DEFINE_TABLE(label, version, flags, start_ip,	\
				post_commit_offset, abort_ip)		\
	".pushsection	__rseq_cs, \"aw\"\n"				\
	".balign	32\n"						\
	__rseq_str(label) ":\n"						\
	".word	" __rseq_str(version) ", " __rseq_str(flags) "\n"	\
	".dword	" __rseq_str(start_ip) ", "				\
			  __rseq_str(post_commit_offset) ", "		\
			  __rseq_str(abort_ip) "\n"			\
	".popsection\n\t"						\
	".pushsection __rseq_cs_ptr_array, \"aw\"\n"			\
	".dword " __rseq_str(label) "b\n"				\
	".popsection\n"

#define RSEQ_ASM_DEFINE_TABLE(label, start_ip, post_commit_ip, abort_ip) \
	__RSEQ_ASM_DEFINE_TABLE(label, 0x0, 0x0, start_ip,		 \
				((post_commit_ip) - (start_ip)), abort_ip)

/*
 * Exit points of a rseq critical section consist of all instructions outside
 * of the critical section where a critical section can either branch to or
 * reach through the normal course of its execution. The abort IP and the
 * post-commit IP are already part of the __rseq_cs section and should not be
 * explicitly defined as additional exit points. Knowing all exit points is
 * useful to assist debuggers stepping over the critical section.
 */
#define RSEQ_ASM_DEFINE_EXIT_POINT(start_ip, exit_ip)			\
	".pushsection __rseq_exit_point_array, \"aw\"\n"		\
	".dword " __rseq_str(start_ip) ", " __rseq_str(exit_ip) "\n"	\
	".popsection\n"

/*
 * Load the address of the cs descriptor (a label in the __rseq_cs section)
 * and store it into the rseq_cs pointer. Note tachyum stores take the memory
 * operand first ("stl [mem], reg"), the reverse of riscv.
 */
#define RSEQ_ASM_STORE_RSEQ_CS(label, cs_label, rseq_cs)		\
	RSEQ_INJECT_ASM(1)						\
	"la	" RSEQ_ASM_TMP_REG_1 ", :xpcrel36:" __rseq_str(cs_label) "\n" \
	"stl	%[" __rseq_str(rseq_cs) "], " RSEQ_ASM_TMP_REG_1 "\n"	\
	__rseq_str(label) ":\n"

/*
 * Branch/jump targets must be 8-byte aligned (".align 3"). The abort IP is a
 * branch target (from the cpu-id mismatch check and from the kernel's abort
 * redirect), so it must be 8-aligned while the RSEQ_SIG word sits in the 4
 * bytes immediately before it. A filler word before RSEQ_SIG provides that
 * layout; a jump over the whole block prevents the signature from being
 * executed. RSEQ_SIG is emitted as a raw .word so the placed bytes and the
 * value registered with the kernel stay textually identical.
 */
#define RSEQ_ASM_DEFINE_ABORT(label, abort_label)			\
	"jmp	222f\n"							\
	".align	3\n"							\
	".word	0\n"							\
	".word "	__rseq_str(RSEQ_SIG) "\n"			\
	__rseq_str(label) ":\n"						\
	"jmp	%l[" __rseq_str(abort_label) "]\n"			\
	".align	3\n"							\
	"222:\n"

#define RSEQ_ASM_OP_STORE(value, var)					\
	"stl	%[" __rseq_str(var) "], %[" __rseq_str(value) "]\n"

#define RSEQ_ASM_OP_CMPEQ(var, expect, label)				\
	"ldl	" RSEQ_ASM_TMP_REG_1 ", %[" __rseq_str(var) "]\n"	\
	"bne	" RSEQ_ASM_TMP_REG_1 ", %[" __rseq_str(expect) "], "	\
		  __rseq_str(label) "\n"

#define RSEQ_ASM_OP_CMPEQ32(var, expect, label)				\
	"ldw	" RSEQ_ASM_TMP_REG_1 ", %[" __rseq_str(var) "]\n"	\
	"bne	" RSEQ_ASM_TMP_REG_1 ", %[" __rseq_str(expect) "], "	\
		  __rseq_str(label) "\n"

#define RSEQ_ASM_OP_CMPNE(var, expect, label)				\
	"ldl	" RSEQ_ASM_TMP_REG_1 ", %[" __rseq_str(var) "]\n"	\
	"beq	" RSEQ_ASM_TMP_REG_1 ", %[" __rseq_str(expect) "], "	\
		  __rseq_str(label) "\n"

#define RSEQ_ASM_CMP_CPU_ID(cpu_id, current_cpu_id, label)		\
	RSEQ_INJECT_ASM(2)						\
	RSEQ_ASM_OP_CMPEQ32(current_cpu_id, cpu_id, label)

#define RSEQ_ASM_OP_R_LOAD(var)						\
	"ldl	" RSEQ_ASM_TMP_REG_1 ", %[" __rseq_str(var) "]\n"

#define RSEQ_ASM_OP_R_STORE(var)					\
	"stl	%[" __rseq_str(var) "], " RSEQ_ASM_TMP_REG_1 "\n"

#define RSEQ_ASM_OP_R_LOAD_OFF(offset)					\
	"add	" RSEQ_ASM_TMP_REG_1 ", %[" __rseq_str(offset) "], "	\
		 RSEQ_ASM_TMP_REG_1 "\n"				\
	"ldl	" RSEQ_ASM_TMP_REG_1 ", [" RSEQ_ASM_TMP_REG_1 "]\n"

#define RSEQ_ASM_OP_R_ADD(count)					\
	"add	" RSEQ_ASM_TMP_REG_1 ", " RSEQ_ASM_TMP_REG_1		\
		", %[" __rseq_str(count) "]\n"

#define RSEQ_ASM_OP_FINAL_STORE(value, var, post_commit_label)		\
	RSEQ_ASM_OP_STORE(value, var)					\
	__rseq_str(post_commit_label) ":\n"

#define RSEQ_ASM_OP_FINAL_STORE_RELEASE(value, var, post_commit_label)	\
	"fence\n"							\
	RSEQ_ASM_OP_STORE(value, var)					\
	__rseq_str(post_commit_label) ":\n"

#define RSEQ_ASM_OP_R_FINAL_STORE(var, post_commit_label)		\
	"stl	%[" __rseq_str(var) "], " RSEQ_ASM_TMP_REG_1 "\n"	\
	__rseq_str(post_commit_label) ":\n"

/*
 * Byte-by-byte copy loop. The 222/333 labels are branch targets and so are
 * 8-byte aligned; the loop falls through the aligned 333 label, which is safe
 * because .align pads code with nop.
 */
#define RSEQ_ASM_OP_R_BAD_MEMCPY(dst, src, len)				\
	"beq	%[" __rseq_str(len) "], 0, 333f\n"			\
	"mov	" RSEQ_ASM_TMP_REG_1 ", %[" __rseq_str(len) "]\n"	\
	"mov	" RSEQ_ASM_TMP_REG_2 ", %[" __rseq_str(src) "]\n"	\
	"mov	" RSEQ_ASM_TMP_REG_3 ", %[" __rseq_str(dst) "]\n"	\
	".align	3\n"							\
	"222:\n"							\
	"ldb	" RSEQ_ASM_TMP_REG_4 ", [" RSEQ_ASM_TMP_REG_2 "]\n"	\
	"stb	[" RSEQ_ASM_TMP_REG_3 "], " RSEQ_ASM_TMP_REG_4 "\n"	\
	"add	" RSEQ_ASM_TMP_REG_1 ", " RSEQ_ASM_TMP_REG_1 ", -1\n"	\
	"add	" RSEQ_ASM_TMP_REG_2 ", " RSEQ_ASM_TMP_REG_2 ", 1\n"	\
	"add	" RSEQ_ASM_TMP_REG_3 ", " RSEQ_ASM_TMP_REG_3 ", 1\n"	\
	"bne	" RSEQ_ASM_TMP_REG_1 ", 0, 222b\n"			\
	".align	3\n"							\
	"333:\n"

/* Per-cpu-id indexing. */

#define RSEQ_TEMPLATE_CPU_ID
#define RSEQ_TEMPLATE_MO_RELAXED
#include "rseq-tachyum-bits.h"
#undef RSEQ_TEMPLATE_MO_RELAXED

#define RSEQ_TEMPLATE_MO_RELEASE
#include "rseq-tachyum-bits.h"
#undef RSEQ_TEMPLATE_MO_RELEASE
#undef RSEQ_TEMPLATE_CPU_ID

/* Per-mm-cid indexing. */

#define RSEQ_TEMPLATE_MM_CID
#define RSEQ_TEMPLATE_MO_RELAXED
#include "rseq-tachyum-bits.h"
#undef RSEQ_TEMPLATE_MO_RELAXED

#define RSEQ_TEMPLATE_MO_RELEASE
#include "rseq-tachyum-bits.h"
#undef RSEQ_TEMPLATE_MO_RELEASE
#undef RSEQ_TEMPLATE_MM_CID

/* APIs which are not based on cpu ids. */

#define RSEQ_TEMPLATE_CPU_ID_NONE
#define RSEQ_TEMPLATE_MO_RELAXED
#include "rseq-tachyum-bits.h"
#undef RSEQ_TEMPLATE_MO_RELAXED
#undef RSEQ_TEMPLATE_CPU_ID_NONE
