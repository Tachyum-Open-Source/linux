// SPDX-License-Identifier: GPL-2.0-only
/*
 * Tachyum KGDB support
 *
 * Copyright (C) 2023 Tachyum Inc.
 */

#include <linux/bug.h>
#include <linux/irq.h>
#include <linux/kdebug.h>
#include <linux/kgdb.h>
#include <linux/sched/task_stack.h>
#include <asm/insn.h>
#include <asm/patching.h>
#include <asm/fixmap.h>
#include <asm/gdb_xml.h>

struct dbg_reg_def_t dbg_reg_def[DBG_MAX_REG_NUM] = {
	{ "r0", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[0])},
	{ "r1", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[1])},
	{ "r2", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[2])},
	{ "r3", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[3])},
	{ "r4", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[4])},
	{ "r5", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[5])},
	{ "r6", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[6])},
	{ "r7", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[7])},
	{ "r8", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[8])},
	{ "r9", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[9])},
	{ "r10", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[10])},
	{ "r11", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[11])},
	{ "r12", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[12])},
	{ "r13", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[13])},
	{ "r14", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[14])},
	{ "r15", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[15])},
	{ "r16", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[16])},
	{ "r17", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[17])},
	{ "r18", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[18])},
	{ "r19", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[19])},
	{ "r20", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[20])},
	{ "r21", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[21])},
	{ "r22", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[22])},
	{ "r23", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[23])},
	{ "r24", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[24])},
	{ "r25", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[25])},
	{ "r26", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[26])},
	{ "r27", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[27])},
	{ "r28", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[28])},
	{ "r29", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[29])},
	{ "r30", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[30])},
	{ "r31", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, regs[31])},
#if 0
// For now, we will not handle vector and predicate regs by kgdb
// We can support it, if we see it is really needed
	{ "v0", TACHYUM_FP_REG_SIZE, -1 },
	{ "v1", TACHYUM_FP_REG_SIZE, -1 },
	{ "v2", TACHYUM_FP_REG_SIZE, -1 },
	{ "v3", TACHYUM_FP_REG_SIZE, -1 },
	{ "v4", TACHYUM_FP_REG_SIZE, -1 },
	{ "v5", TACHYUM_FP_REG_SIZE, -1 },
	{ "v6", TACHYUM_FP_REG_SIZE, -1 },
	{ "v7", TACHYUM_FP_REG_SIZE, -1 },
	{ "v8", TACHYUM_FP_REG_SIZE, -1 },
	{ "v9", TACHYUM_FP_REG_SIZE, -1 },
	{ "v10", TACHYUM_FP_REG_SIZE, -1 },
	{ "v11", TACHYUM_FP_REG_SIZE, -1 },
	{ "v12", TACHYUM_FP_REG_SIZE, -1 },
	{ "v13", TACHYUM_FP_REG_SIZE, -1 },
	{ "v14", TACHYUM_FP_REG_SIZE, -1 },
	{ "v15", TACHYUM_FP_REG_SIZE, -1 },
	{ "v16", TACHYUM_FP_REG_SIZE, -1 },
	{ "v17", TACHYUM_FP_REG_SIZE, -1 },
	{ "v18", TACHYUM_FP_REG_SIZE, -1 },
	{ "v19", TACHYUM_FP_REG_SIZE, -1 },
	{ "v20", TACHYUM_FP_REG_SIZE, -1 },
	{ "v21", TACHYUM_FP_REG_SIZE, -1 },
	{ "v22", TACHYUM_FP_REG_SIZE, -1 },
	{ "v23", TACHYUM_FP_REG_SIZE, -1 },
	{ "v24", TACHYUM_FP_REG_SIZE, -1 },
	{ "v25", TACHYUM_FP_REG_SIZE, -1 },
	{ "v26", TACHYUM_FP_REG_SIZE, -1 },
	{ "v27", TACHYUM_FP_REG_SIZE, -1 },
	{ "v28", TACHYUM_FP_REG_SIZE, -1 },
	{ "v29", TACHYUM_FP_REG_SIZE, -1 },
	{ "v30", TACHYUM_FP_REG_SIZE, -1 },
	{ "v31", TACHYUM_FP_REG_SIZE, -1 },

	{ "p0", TACHYUM_PREDICATE_REG_SIZE, -1 },
	{ "p1", TACHYUM_PREDICATE_REG_SIZE, -1 },
	{ "p2", TACHYUM_PREDICATE_REG_SIZE, -1 },
	{ "p3", TACHYUM_PREDICATE_REG_SIZE, -1 },
	{ "p4", TACHYUM_PREDICATE_REG_SIZE, -1 },
	{ "p5", TACHYUM_PREDICATE_REG_SIZE, -1 },
	{ "p6", TACHYUM_PREDICATE_REG_SIZE, -1 },
	{ "p7", TACHYUM_PREDICATE_REG_SIZE, -1 },
#endif

	{ "pc", TACHYUM_GP_REG_SIZE, offsetof(struct pt_regs, pc)},
	{ "kcsr", TACHYUM_SPECIAL_REG_SIZE, offsetof(struct pt_regs, kcsr) },
	{ "rsp", TACHYUM_SPECIAL_REG_SIZE, offsetof(struct pt_regs, rsp) },
	{ "kifa", TACHYUM_SPECIAL_REG_SIZE, offsetof(struct pt_regs, kifa) },
	{ "kisr", TACHYUM_SPECIAL_REG_SIZE, offsetof(struct pt_regs, kisr) },
};


char *dbg_get_reg(int regno, void *mem, struct pt_regs *regs)
{
	if (regno >= DBG_MAX_REG_NUM || regno < 0)
		return NULL;

	if (dbg_reg_def[regno].offset != -1)
		memcpy(mem, (void *)regs + dbg_reg_def[regno].offset,
			   dbg_reg_def[regno].size);
	else
		memset(mem, 0, dbg_reg_def[regno].size);
	return dbg_reg_def[regno].name;
}

int dbg_set_reg(int regno, void *mem, struct pt_regs *regs)
{
	if (regno >= DBG_MAX_REG_NUM || regno < 0)
		return -EINVAL;

	if (dbg_reg_def[regno].offset != -1)
		memcpy((void *)regs + dbg_reg_def[regno].offset, mem,
			   dbg_reg_def[regno].size);
	return 0;
}

static void kernel_enable_single_step(struct pt_regs *regs)
{
	regs->kcsr |= TACHYUM_xCSR_SS_MASK;
}

static void kernel_disable_single_step(struct pt_regs *regs)
{
	regs->kcsr &= ~TACHYUM_xCSR_SS_MASK;
}

static int kgdb_tachyum_notify(struct die_args *args, unsigned long cmd)
{
	bool is_bkpt;
	struct pt_regs *regs = args->regs;

	/* Ignoring userspace */
	if (user_mode(regs)) {
		return NOTIFY_DONE;
	}

	/* evector:1 -> KDB_REASON_BREAK, evector:0 -> KDB_REASON_SSTEP */
	is_bkpt = TACHYUM_xISR_VECTOR_EXTR(regs->kisr) == TACHYUM_V_BREAK;
	if (kgdb_handle_exception(is_bkpt, args->signr, cmd, regs))
		return NOTIFY_DONE;
	return NOTIFY_STOP;
}

static int
kgdb_notify(struct notifier_block *self, unsigned long cmd, void *ptr)
{
	unsigned long flags;
	int ret;
	local_irq_save(flags);
	ret = kgdb_tachyum_notify(ptr, cmd);
	local_irq_restore(flags);
	return ret;
}

static struct notifier_block kgdb_notifier = {
	.notifier_call	= kgdb_notify,
};


/*
 * kgdb_arch_init - Perform any architecture specific initialization.
 */
int kgdb_arch_init(void)
{
	int res = register_die_notifier(&kgdb_notifier);
	return res;
}

/*
 * kgdb_arch_exit - Perform any architecture specific uninitalization.
 */
void kgdb_arch_exit(void)
{
	unregister_die_notifier(&kgdb_notifier);
}

void sleeping_thread_to_gdb_regs(unsigned long *gdb_regs, struct task_struct *task)
{
	/* Initialize to zero */
	memset((char *)gdb_regs, 0, NUMREGBYTES);

	gdb_regs[TACHYUM_SP] = task->thread.sp;
	gdb_regs[TACHYUM_RA] = task->thread.ra;
	gdb_regs[TACHYUM_FP] = task->thread.sreg[TACHYUM_SREG_FP];
	/* Callee-saved regs */
	gdb_regs[TACHYUM_S0] = task->thread.sreg[TACHYUM_SREG_S0];
	gdb_regs[TACHYUM_S1] = task->thread.sreg[TACHYUM_SREG_S1];
	gdb_regs[TACHYUM_S2] = task->thread.sreg[TACHYUM_SREG_S2];
	gdb_regs[TACHYUM_S3] = task->thread.sreg[TACHYUM_SREG_S3];
	gdb_regs[TACHYUM_S4] = task->thread.sreg[TACHYUM_SREG_S4];
	gdb_regs[TACHYUM_S5] = task->thread.sreg[TACHYUM_SREG_S5];
	gdb_regs[TACHYUM_S6] = task->thread.sreg[TACHYUM_SREG_S6];
	gdb_regs[TACHYUM_S7] = task->thread.sreg[TACHYUM_SREG_S7];
	gdb_regs[TACHYUM_S8] = task->thread.sreg[TACHYUM_SREG_S8];
	gdb_regs[TACHYUM_S9] = task->thread.sreg[TACHYUM_SREG_S9];
	gdb_regs[TACHYUM_S10] = task->thread.sreg[TACHYUM_SREG_S10];
	gdb_regs[TACHYUM_S11] = task->thread.sreg[TACHYUM_SREG_S11];
	gdb_regs[TACHYUM_S12] = task->thread.sreg[TACHYUM_SREG_S12];
	gdb_regs[TACHYUM_S13] = task->thread.sreg[TACHYUM_SREG_S13];
	gdb_regs[TACHYUM_S14] = task->thread.sreg[TACHYUM_SREG_S14];

	/* PC */
	gdb_regs[DBG_REG_PC_OFFSET] = task->thread.ra;
}

void kgdb_arch_handle_qxfer_pkt(char *remcom_in_buffer,
				char *remcom_out_buffer)
{
	if (!strncmp(remcom_in_buffer, gdb_xfer_read_target,
		     sizeof(gdb_xfer_read_target)))
		strcpy(remcom_out_buffer, tachyum_gdb_stub_target_desc);
	else if (!strncmp(remcom_in_buffer, gdb_xfer_read_core_xml,
			  sizeof(gdb_xfer_read_core_xml)))
		strcpy(remcom_out_buffer, tachyum_gdb_stub_core_xml);
	else if (!strncmp(remcom_in_buffer, gdb_xfer_read_fpu_xml,
			  sizeof(gdb_xfer_read_fpu_xml)))
		strcpy(remcom_out_buffer, tachyum_gdb_stub_fpu_xml);
	else if (!strncmp(remcom_in_buffer, gdb_xfer_read_spr_xml,
			  sizeof(gdb_xfer_read_spr_xml)))
		strcpy(remcom_out_buffer, tachyum_gdb_stub_spr_xml);
}

static void kgdb_arch_update_addr(struct pt_regs *regs,
				char *remcom_in_buffer)
{
	unsigned long addr;
	char *ptr;

	ptr = &remcom_in_buffer[1];
	if (kgdb_hex2long(&ptr, &addr)) {
		kgdb_arch_set_pc(regs, addr);
	}
	else if (atomic_read(&kgdb_setting_breakpoint)) {
		kgdb_arch_set_pc(regs, regs->pc + 4);
	}
}

/**
 *	kgdb_arch_handle_exception - Handle architecture specific GDB packets.
 */
int kgdb_arch_handle_exception(int exception_vector, int signo,
				   int err_code, char *remcom_in_buffer,
				   char *remcom_out_buffer,
				   struct pt_regs *linux_regs)
{
	int err;

	switch (remcom_in_buffer[0]) {
	case 'D':
	case 'k':
		/*
		 * Packet D (Detach), k (kill). No special handling
		 * is required here. Handle same as c packet.
		 */
	case 'c':
		/*
		 * Packet c (Continue) to continue executing.
		 * Set pc to required address.
		 * Try to read optional parameter and set pc.
		 * If we took a breakpoint, we need to move
		 * to the next instruction.
		 */
		kgdb_arch_update_addr(linux_regs, remcom_in_buffer);
		atomic_set(&kgdb_cpu_doing_single_step, -1);
		kgdb_single_step =  0;

		/*
		 * Make sure 'single step' is turn off, because the flag
		 * is not clear after 's' command
		 */
		kernel_disable_single_step(linux_regs);
		err = 0;
		break;

	case 's':
		/*
		 * Update step address value with address passed
		 * with step packet.
		 * If no step address is passed, resume from the address
		 * pointed by PC. Do not update PC
		 */
		kgdb_arch_update_addr(linux_regs, remcom_in_buffer);
		atomic_set(&kgdb_cpu_doing_single_step, raw_smp_processor_id());
		kgdb_single_step =  1;

		/*
		 * Enable single step handling
		 */
		kernel_enable_single_step(linux_regs);
		err = 0;
		break;

	default:
		err = -1;
	}
	return err;
}

void kgdb_arch_set_pc(struct pt_regs *regs, unsigned long pc)
{
	regs->pc = pc;
}

const struct kgdb_arch arch_kgdb_ops = {
	/* Breakpoint instruction: ebreak 0x00000002
	   Order: Little endian */
	.gdb_bpt_instr = { 0x02, 0x00, 0x00, 0x00 },
};

int kgdb_arch_set_breakpoint(struct kgdb_bkpt *bpt)
{
	int err;

	/* Special handling is not needed */
	err = copy_from_kernel_nofault(bpt->saved_instr,
			(char *)bpt->bpt_addr, BREAK_INSTR_SIZE);
	if (err)
		return err;
	err = tachyum_insn_write((void*)bpt->bpt_addr,
			arch_kgdb_ops.gdb_bpt_instr, BREAK_INSTR_SIZE);
	return err;
}

int kgdb_arch_remove_breakpoint(struct kgdb_bkpt *bpt)
{
	return tachyum_insn_write((void*)bpt->bpt_addr,
			bpt->saved_instr, BREAK_INSTR_SIZE);
}
