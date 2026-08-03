// SPDX-License-Identifier: GPL-2.0-only
/*
 * arch/tachyum/kernel/tachyum_proc.c
 *
 * Copyright (C) 2023 Tachyum, Inc.
 *
 * Extensible proc interface for tachyum counter and such
 */

#include <linux/types.h>
#include <linux/panic.h>
#include <asm/cpu_registers.h>
#include <asm/abi_flat.h>
#include <asm/ptrace.h>
#ifdef CONFIG_TACHYUM_VECTORS_STATS
#include <asm/asm-prototypes.h>
#endif
#include <linux/proc_fs.h>
#include <linux/seq_file.h>

#ifdef CONFIG_PROC_FS

static inline u64 get_ticks(void)
{
	return csr_read(ktime);
}

static inline u64 get_insns(void)
{
	return csr_read(kinst);
}

static inline u64 get_asid(void)
{
	return csr_read(kasid);
}

#ifdef CONFIG_TACHYUM_VECTORS_STATS
struct tachyum_stats_vector_record {
    u64 last_ticks;
    u64 last_insns;
    u64 avg_ticks;
    u64 avg_insns;
    u64 avg_count;
    u64 from_lvl[2];
    u64 usched_lvl[2];
};

enum tachyum_stats_idx {
    TACHYUM_STATS_V_TIMER,
    TACHYUM_STATS_V_KHCALL,
    TACHYUM_STATS_V_UNKNOWN,
    TACHYUM_STATS_V__LAST = TACHYUM_STATS_V_UNKNOWN,
};

static enum tachyum_stats_idx tachyum_stats_vector_to_enum(u8 vector)
{
    if (vector == TACHYUM_V_TIMER)
        return TACHYUM_STATS_V_TIMER;
    if (vector == TACHYUM_V_KHCALL)
        return TACHYUM_STATS_V_KHCALL;
    return TACHYUM_STATS_V_UNKNOWN;
}

struct tachyum_stats_vector_record tachyum_stats_vectors[TACHYUM_STATS_V__LAST] = {0};

static u64 stats_last_asid = 0;

asmlinkage __visible void tachyum_stats_ivt_enter(struct pt_regs *regs)
{
	u64 insns, ticks, delta_insns, delta_ticks;
	u8 vector_nr = TACHYUM_xISR_VECTOR_EXTR(regs->kisr);
	bool from_user = TACHYUM_xCSR_CPL_EXTR(regs->kcsr) == TACHYUM_USER_LVL;
	struct tachyum_stats_vector_record *stats;
	enum tachyum_stats_idx stats_nr;
	u64 last_asid;

	/* Filter-out not interresting vectors */
	stats_nr = tachyum_stats_vector_to_enum(vector_nr);
	if (stats_nr == TACHYUM_STATS_V_UNKNOWN)
		return;

	stats = &tachyum_stats_vectors[stats_nr];
	stats->from_lvl[from_user]++;

	ticks = get_ticks();
	insns = get_insns();

	/* Cumulative average */
	if (stats->last_ticks) {
		delta_ticks = ticks - stats->last_ticks;
		delta_insns = insns - stats->last_insns;
		if (unlikely(stats->avg_ticks == 0)) {
			stats->avg_ticks = delta_ticks;
			stats->avg_insns = delta_insns;
		}
		stats->avg_ticks = ((stats->avg_ticks * stats->avg_count) + delta_ticks) / (stats->avg_count + 1);
		stats->avg_insns = ((stats->avg_insns * stats->avg_count) + delta_insns) / (stats->avg_count + 1);
		stats->avg_count++;
	}
	stats->last_insns = insns;
	stats->last_ticks = ticks;

	last_asid = get_asid();
	stats_last_asid = last_asid;
}

asmlinkage __visible void tachyum_stats_ivt_exit(struct pt_regs *regs)
{
	u8 vector_nr = TACHYUM_xISR_VECTOR_EXTR(regs->kisr);
	bool from_user = TACHYUM_xCSR_CPL_EXTR(regs->kcsr) == TACHYUM_USER_LVL;
	struct tachyum_stats_vector_record *stats;
	enum tachyum_stats_idx stats_nr;
	u64 last_asid;

	/* Filter-out not interresting vectors */
	stats_nr = tachyum_stats_vector_to_enum(vector_nr);
	if (stats_nr == TACHYUM_STATS_V_UNKNOWN)
		return;

	stats = &tachyum_stats_vectors[stats_nr];
	last_asid = get_asid();

	/* Re-scheduled user task */
	if (last_asid != stats_last_asid)
		stats->usched_lvl[from_user]++;
	stats_last_asid = last_asid;
}

static int tachyum_stats_vectors_show(struct seq_file *m, void *v)
{
	seq_printf(m, "V_TIMER: kern: %lld, u_sched: %lld \n",
		tachyum_stats_vectors[TACHYUM_STATS_V_TIMER].from_lvl[0],
		tachyum_stats_vectors[TACHYUM_STATS_V_TIMER].usched_lvl[0]);
	seq_printf(m, "V_TIMER: user: %lld, u_sched: %lld \n",
		tachyum_stats_vectors[TACHYUM_STATS_V_TIMER].from_lvl[1],
		tachyum_stats_vectors[TACHYUM_STATS_V_TIMER].usched_lvl[1]);
	seq_printf(m, "V_TIMER: avg_ticks: %lld, avg_insns: %lld \n",
		tachyum_stats_vectors[TACHYUM_STATS_V_TIMER].avg_ticks,
		tachyum_stats_vectors[TACHYUM_STATS_V_TIMER].avg_insns);

	seq_printf(m, "V_KHCALL: kern: %lld, u_sched: %lld \n",
		tachyum_stats_vectors[TACHYUM_STATS_V_KHCALL].from_lvl[0],
		tachyum_stats_vectors[TACHYUM_STATS_V_KHCALL].usched_lvl[0]);
	seq_printf(m, "V_KHCALL: user: %lld, u_sched: %lld \n",
		tachyum_stats_vectors[TACHYUM_STATS_V_KHCALL].from_lvl[1],
		tachyum_stats_vectors[TACHYUM_STATS_V_KHCALL].usched_lvl[1]);
	seq_printf(m, "V_KHCALL: avg_ticks: %lld, avg_insns: %lld \n",
		tachyum_stats_vectors[TACHYUM_STATS_V_KHCALL].avg_ticks,
		tachyum_stats_vectors[TACHYUM_STATS_V_KHCALL].avg_insns);

	return 0;
}

static int tachyum_stats_vectors_open(struct inode *ino, struct file *f)
{
	return single_open(f, tachyum_stats_vectors_show, NULL);
}

static const struct proc_ops tachyum_stats_vector_ops = {
	.proc_open	= tachyum_stats_vectors_open,
	.proc_read	= seq_read,
	.proc_lseek	= seq_lseek,
	.proc_release	= single_release,
};
#endif /* CONFIG_TACHYUM_VECTORS_STATS */

static u64 tachyum_ipc_last_insns = 0;
static u64 tachyum_ipc_last_cycles = 0;

static int tachyum_stats_ipc_show(struct seq_file *m, void *v)
{
	u64 ipc_current_insns;
	u64 ipc_current_cycles;
	u64 ipc_delta_insns, ipc_delta_cycles;

	ipc_current_cycles = get_ticks();
	ipc_current_insns = get_insns();

	ipc_delta_insns = ipc_current_insns - tachyum_ipc_last_insns;
	ipc_delta_cycles = ipc_current_cycles - tachyum_ipc_last_cycles;

	seq_printf(m, "IPC_MONITOR: insns: %lld cycles: %lld, delta_i: %lld, delta_c: %lld, ipc:%lld.%03lld\n",
		ipc_current_insns, ipc_current_cycles,
		ipc_delta_insns, ipc_delta_cycles,
		ipc_delta_insns/ipc_delta_cycles,
		ipc_delta_insns*1000/ipc_delta_cycles%1000);

	tachyum_ipc_last_insns = ipc_current_insns;
	tachyum_ipc_last_cycles = ipc_current_cycles;

	return 0;
}

static int tachyum_stats_ipc_open(struct inode *ino, struct file *f)
{
	return single_open(f, tachyum_stats_ipc_show, NULL);
}

static const struct proc_ops tachyum_stats_ipc_ops = {
	.proc_open	= tachyum_stats_ipc_open,
	.proc_read	= seq_read,
	.proc_lseek	= seq_lseek,
	.proc_release	= single_release,
};
#endif /* !CONFIG_PROC_FS */

static int __init tachyum_stats_init(void)
{
#ifdef CONFIG_PROC_FS
	struct proc_dir_entry *res;
	static struct proc_dir_entry *proc_base_dir;

	proc_base_dir = proc_mkdir("tachyum", NULL);

	res = proc_create("tachyum_ipc", S_IWUSR | S_IRUGO,
			proc_base_dir, &tachyum_stats_ipc_ops);
	if (!res)
		return -ENOMEM;

#ifdef CONFIG_TACHYUM_VECTORS_STATS
	res = proc_create("vectors_stats", S_IWUSR | S_IRUGO,
			proc_base_dir, &tachyum_stats_vector_ops);
	if (!res)
		return -ENOMEM;
#endif /* CONFIG_TACHYUM_VECTORS_STATS */
#endif /* !CONFIG_PROC_FS */
	return 0;
}

fs_initcall(tachyum_stats_init);
