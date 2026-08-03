// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2013 Linaro Limited
 * Author: AKASHI Takahiro <takahiro.akashi@linaro.org>
 * Copyright (C) 2017 Andes Technology Corporation
 * Copyright (C) 2023 Tachyum, Inc
 */

#include <linux/ftrace.h>
#include <linux/uaccess.h>
#include <linux/memory.h>
#include <asm/patching.h>
#include <asm/relocs.h>

#ifdef CONFIG_DYNAMIC_FTRACE
static inline void* rec_to_fentry_start(struct dyn_ftrace *rec)
{
	return (void*)((u64)rec->ip - FENTRY_BLOCK_SIZE);
}

static inline u64 rec_to_fentry_jsr_addr(struct dyn_ftrace *rec)
{
	return (u64)rec->ip - FENTRY_BLOCK_SIZE + FENTRY_BLOCK_JSR_OFFSET;
}

void ftrace_arch_code_modify_prepare(void) __acquires(&text_mutex)
{
	mutex_lock(&text_mutex);
}

void ftrace_arch_code_modify_post_process(void) __releases(&text_mutex)
{
	mutex_unlock(&text_mutex);
}

int ftrace_make_call(struct dyn_ftrace *rec, unsigned long addr)
{
	unsigned long callee = addr;
	unsigned long caller;
	unsigned int call[4] = { TACHYUM_INSN_NOP, TACHYUM_INSN_NOP, TACHYUM_INSN_NOP, TACHYUM_INSN_NOP };

	caller = rec_to_fentry_jsr_addr(rec);
	call[0] = TACHYUM_INSN_MOV_T0_RA;
	call[1] = TACHYUM_INSN_JSR |
			  RELOC_JSR_ABS(tachyum_relocs_abs_addr(callee, RELOC_JSR_B_ALIGN)) |
			  RELOC_JSR_PAGE(tachyum_relocs_delta_pg(callee, caller, RELOC_JSR_B_ALIGN));

	if (tachyum_insn_write(rec_to_fentry_start(rec), (char*)call, sizeof(call)))
		return -EPERM;

	return 0;
}

int ftrace_make_nop(struct module *mod, struct dyn_ftrace *rec,
		    unsigned long addr)
{
	unsigned int nops[4] = { TACHYUM_INSN_NOP, TACHYUM_INSN_NOP, TACHYUM_INSN_NOP, TACHYUM_INSN_NOP };

	if (tachyum_insn_write(rec_to_fentry_start(rec), (char*)nops, sizeof(nops)))
		return -EPERM;

	return 0;
}

/*
 * This is called early on, and isn't wrapped by
 * ftrace_arch_code_modify_{prepare,post_process}() and therefor doesn't hold
 * text_mutex, which triggers a lockdep failure.  SMP isn't running so we could
 * just directly poke the text, but it's simpler to just take the lock
 * ourselves.
 */
int ftrace_init_nop(struct module *mod, struct dyn_ftrace *rec)
{
	int out;

	ftrace_arch_code_modify_prepare();
	out = ftrace_make_nop(mod, rec, MCOUNT_ADDR);
	ftrace_arch_code_modify_post_process();

	return out;
}

/* Update 'ftrace_call' placeholder in 'ftrace_caller' */
int ftrace_update_ftrace_func(ftrace_func_t func)
{
	uintptr_t callee = (uintptr_t)func;
	uintptr_t caller;
	unsigned int call[1];
	int ret;

	caller = (uintptr_t)&ftrace_call;
	call[0] = (TACHYUM_INSN_JSR |
		RELOC_JSR_ABS(tachyum_relocs_abs_addr(callee, RELOC_JSR_B_ALIGN)) |
		RELOC_JSR_PAGE(tachyum_relocs_delta_pg(callee, caller, RELOC_JSR_B_ALIGN)));
	ret = tachyum_insn_write((void*)caller, (char*)call, sizeof(call));
	if (ret)
		return ret;

	caller = (uintptr_t)&ftrace_regs_call;
	call[0] = (TACHYUM_INSN_JSR |
		RELOC_JSR_ABS(tachyum_relocs_abs_addr(callee, RELOC_JSR_B_ALIGN)) |
		RELOC_JSR_PAGE(tachyum_relocs_delta_pg(callee, caller, RELOC_JSR_B_ALIGN)));
	return tachyum_insn_write((void*)caller, (char*)call, sizeof(call));
}
#endif

#ifdef CONFIG_DYNAMIC_FTRACE_WITH_REGS
int ftrace_modify_call(struct dyn_ftrace *rec, unsigned long old_addr,
		       unsigned long addr)
{
	unsigned int call[2];
	unsigned int replaced[2];
	unsigned long callee;
	unsigned long caller;

	caller = rec_to_fentry_jsr_addr(rec);

	/* Expected instructions */
	callee = old_addr;
	call[0] = TACHYUM_INSN_MOV_T0_RA;
	call[1] = TACHYUM_INSN_JSR |
		RELOC_JSR_ABS(tachyum_relocs_abs_addr(callee, RELOC_JSR_B_ALIGN)) |
		RELOC_JSR_PAGE(tachyum_relocs_delta_pg(callee, caller, RELOC_JSR_B_ALIGN));

	/*
	 * Read the text we want to modify;
	 * return must be -EFAULT on read error
	 */
	if (copy_from_kernel_nofault((char*)replaced, rec_to_fentry_start(rec), sizeof(replaced)))
		return -EFAULT;

	/*
	 * Make sure it is what we expect it to be;
	 * return must be -EINVAL on failed comparison
	 */
	if (memcmp(call, replaced, sizeof(replaced))) {
		pr_err("%p: expected (%08x %08x) but get (%08x %08x)",
		       rec_to_fentry_start(rec), call[0], call[1], replaced[0],
		       replaced[1]);
		return -EINVAL;
	}

	/* New instruction */
	callee = addr;
	call[0] = TACHYUM_INSN_MOV_T0_RA;
	call[1] = TACHYUM_INSN_JSR |
		RELOC_JSR_ABS(tachyum_relocs_abs_addr(callee, RELOC_JSR_B_ALIGN)) |
		RELOC_JSR_PAGE(tachyum_relocs_delta_pg(callee, caller, RELOC_JSR_B_ALIGN));

	if (tachyum_insn_write(rec_to_fentry_start(rec), (char*)call, sizeof(call)))
		return -EPERM;

	return 0;
}
#endif

#ifdef CONFIG_FUNCTION_GRAPH_TRACER
/*
 * Most of this function is copied from arm64.
 */
void prepare_ftrace_return(unsigned long *parent, unsigned long self_addr,
			   unsigned long frame_pointer)
{
	unsigned long return_hooker = (unsigned long)&return_to_handler;
	unsigned long old;

	if (unlikely(atomic_read(&current->tracing_graph_pause)))
		return;

	/*
	 * We don't suffer access faults, so no extra fault-recovery assembly
	 * is needed here.
	 */
	old = *parent;

	if (!function_graph_enter(old, self_addr, frame_pointer, parent))
		*parent = return_hooker;
}

#ifdef CONFIG_DYNAMIC_FTRACE
extern void ftrace_graph_call(void);
extern void ftrace_graph_regs_call(void);
int ftrace_enable_ftrace_graph_caller(void)
{
	uintptr_t callee = (uintptr_t)prepare_ftrace_return;
	uintptr_t caller;
	unsigned int call[1];
	int ret;

	caller = (uintptr_t)&ftrace_graph_call;
	call[0] = (TACHYUM_INSN_JSR |
		RELOC_JSR_ABS(tachyum_relocs_abs_addr(callee, RELOC_JSR_B_ALIGN)) |
		RELOC_JSR_PAGE(tachyum_relocs_delta_pg(callee, caller, RELOC_JSR_B_ALIGN)));
	ret = tachyum_insn_write((void*)caller, (char*)call, sizeof(call));
	if (ret)
		return ret;

	caller = (uintptr_t)&ftrace_graph_regs_call;
	call[0] = (TACHYUM_INSN_JSR |
		RELOC_JSR_ABS(tachyum_relocs_abs_addr(callee, RELOC_JSR_B_ALIGN)) |
		RELOC_JSR_PAGE(tachyum_relocs_delta_pg(callee, caller, RELOC_JSR_B_ALIGN)));
	return tachyum_insn_write((void*)caller, (char*)call, sizeof(call));
}

int ftrace_disable_ftrace_graph_caller(void)
{
	uintptr_t caller = (uintptr_t)&ftrace_graph_call;
	unsigned int call[1] = {TACHYUM_INSN_NOP};

	return tachyum_insn_write((void*)caller, (char*)call, sizeof(call));
}
#endif /* CONFIG_DYNAMIC_FTRACE */
#endif /* CONFIG_FUNCTION_GRAPH_TRACER */
