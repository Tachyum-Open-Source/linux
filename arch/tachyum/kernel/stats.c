#include <asm/page.h>
#include <linux/pgtable.h>
#include <asm/tlbflush.h>
#include <linux/mm.h>
#include <linux/smp.h>
#include <linux/sched.h>
#include <linux/seq_file.h>
#include <asm/stats.h>

char *names_locality[PSTATID_LOCALITY__NR] = {
	[PSTATID_LOCALITY_LOCAL] = " local ",
	[PSTATID_LOCALITY_GLOBAL] = " global "
};

char *names_scope[PSTATID_SCOPE__NR] = {
	[PSTATID_SCOPE_ENTIRE] = "entire ",
	[PSTATID_SCOPE_KERNEL] = "kernel ",
	[PSTATID_SCOPE_USER] = "user ",
};

char *names_range[PSTATID_RANGE__NR] = {
	[PSTATID_RANGE_WHOLE] = "whole",
	[PSTATID_RANGE_PURGE_SZ_0] = "PURGE_SZ_0 (" PURGE_SZ_0_STR ")",
	[PSTATID_RANGE_PURGE_SZ_1] = "PURGE_SZ_1 (" PURGE_SZ_1_STR ")",
	[PSTATID_RANGE_PURGE_SZ_2] = "PURGE_SZ_2 (" PURGE_SZ_2_STR ")",
};

#define PRINT_FULL_PTE_STATS (0)

void pgdirstat_show(struct seq_file *p, int prec)
{
	int j, lvl, lvl_id;

	seq_printf(p, "%*s: ", prec, "con");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).cont_pages_cluster);
	seq_printf(p, " Number of 2M-64k clusters \n");

#ifdef CONFIG_TACHYUM_PTE_STATS
	for (lvl_id = 0; lvl_id < 3; lvl_id++) {
		lvl = lvl_id + 1;

#if PRINT_FULL_PTE_STATS
		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].other2other);
		seq_printf(p, " Number of [other2other] at L%d\n", lvl);

		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].other2leaf);
		seq_printf(p, " Number of [other2leaf] at L%d\n", lvl);

		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].other2clear);
		seq_printf(p, " Number of [other2clear] at L%d\n", lvl);

		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].other2swap);
		seq_printf(p, " Number of [other2swap] at L%d\n", lvl);

		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].other2table);
		seq_printf(p, " Number of [other2table] at L%d\n", lvl);
#endif

#if PRINT_FULL_PTE_STATS
		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].leaf2other);
		seq_printf(p, " Number of [leaf2other] at L%d\n", lvl);
#endif

		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].leaf2leaf);
		seq_printf(p, " Number of (Updated leaves) at L%d\n", lvl);

		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].leaf2clear);
		seq_printf(p, " Number of (Removed leaves) at L%d\n", lvl);

		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].leaf2swap);
		seq_printf(p, " Number of (Swap out leaves) at L%d\n", lvl);

		if (lvl_id || PRINT_FULL_PTE_STATS) {
			seq_printf(p, "%*s: ", prec, "PWL");
			for_each_online_cpu(j)
				seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].leaf2table);
			seq_printf(p, " Number of (Demoted leaves) at L%d\n", lvl);
		}

#if PRINT_FULL_PTE_STATS
		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].clear2other);
		seq_printf(p, " Number of [clear2other] at L%d\n", lvl);
#endif

		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].clear2leaf);
		seq_printf(p, " Number of (Created leaves) at L%d\n", lvl);

#if PRINT_FULL_PTE_STATS
		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].clear2clear);
		seq_printf(p, " Number of [clear2clear] at L%d\n", lvl);

		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].clear2swap);
		seq_printf(p, " Number of [clear2swap] at L%d\n", lvl);
#endif

		if (lvl_id || PRINT_FULL_PTE_STATS) {
			seq_printf(p, "%*s: ", prec, "PWL");
			for_each_online_cpu(j)
				seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].clear2table);
			seq_printf(p, " Number of (Created tables) at L%d\n", lvl);
		}


#if PRINT_FULL_PTE_STATS
		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].swap2other);
		seq_printf(p, " Number of [swap2other] at L%d\n", lvl);
#endif

		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].swap2leaf);
		seq_printf(p, " Number of (Swap in leaves) at L%d\n", lvl);

		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].swap2clear);
		seq_printf(p, " Number of (Removed swap leaves) at L%d\n", lvl);

#if PRINT_FULL_PTE_STATS
		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].swap2swap);
		seq_printf(p, " Number of [swap2swap] at L%d\n", lvl);

		seq_printf(p, "%*s: ", prec, "PWL");
		for_each_online_cpu(j)
			seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].swap2table);
		seq_printf(p, " Number of [swap2table] at L%d\n", lvl);
#endif

		if (lvl_id || PRINT_FULL_PTE_STATS) {
#if PRINT_FULL_PTE_STATS
			seq_printf(p, "%*s: ", prec, "PWL");
			for_each_online_cpu(j)
				seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].table2other);
			seq_printf(p, " Number of [table2other] at L%d\n", lvl);
#endif

			seq_printf(p, "%*s: ", prec, "PWL");
			for_each_online_cpu(j)
				seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].table2leaf);
			seq_printf(p, " Number of (Promoted leaves) at L%d\n", lvl);

			seq_printf(p, "%*s: ", prec, "PWL");
			for_each_online_cpu(j)
				seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].table2clear);
			seq_printf(p, " Number of (Removed tables) at L%d\n", lvl);

#if PRINT_FULL_PTE_STATS
			seq_printf(p, "%*s: ", prec, "PWL");
			for_each_online_cpu(j)
				seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].table2swap);
			seq_printf(p, " Number of [table2swap] at L%d\n", lvl);
#endif

			seq_printf(p, "%*s: ", prec, "PWL");
			for_each_online_cpu(j)
				seq_printf(p, "%10u ", per_cpu(irq_stat, j).pw_level[lvl_id].table2table);
			seq_printf(p, " Number of (Updated tables) at L%d\n", lvl);
		}
	}
#endif /* CONFIG_TACHYUM_PTE_STATS */


#ifdef CONFIG_TACHYUM_CLEAR_COPY_STATS
	seq_printf(p, "%*s: ", prec, "API");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).clr_page);
	seq_printf(p, " Number of 'clear_page' calls\n");

	seq_printf(p, "%*s: ", prec, "API");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).cpy_page);
	seq_printf(p, " Number of 'copy_page' calls\n");

	seq_printf(p, "%*s: ", prec, "API");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).clr_user_page);
	seq_printf(p, " Number of 'clear_user_page' calls\n");

	seq_printf(p, "%*s: ", prec, "API");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).cpy_user_page);
	seq_printf(p, " Number of 'copy_user_page' calls\n");
#endif

}

void purgestat_show(struct seq_file *p, int prec)
{
	int j, locality_id, scope_id, range_id;

	for (locality_id = 0; locality_id < PSTATID_LOCALITY__NR; locality_id++)
		for (scope_id = 0; scope_id < PSTATID_SCOPE__NR; scope_id++)
			for (range_id = 0; range_id < PSTATID_RANGE__NR; range_id++) {
				if ((scope_id == PSTATID_SCOPE_ENTIRE) && (range_id != PSTATID_RANGE_WHOLE))
					continue;
				seq_printf(p, "%*s: ", prec, "pur");
				for_each_online_cpu(j)
					seq_printf(p, "%10u", per_cpu(irq_stat, j).purge[locality_id][scope_id][range_id].insn_cnt);
				seq_printf(p, names_locality[locality_id]);
				seq_printf(p, names_scope[scope_id]);
				seq_printf(p, names_range[range_id]);
				seq_printf(p, " insn cnt");
				seq_printf(p, "\n");

				seq_printf(p, "%*s: ", prec, "pur");
				for_each_online_cpu(j)
					seq_printf(p, "%10u", per_cpu(irq_stat, j).purge[locality_id][scope_id][range_id].purgesz_cnt);
				seq_printf(p, names_locality[locality_id]);
				seq_printf(p, names_scope[scope_id]);
				seq_printf(p, names_range[range_id]);
				seq_printf(p, " purgesz cnt");
				seq_printf(p, "\n");
			}
}

void tlbstat_show(struct seq_file *p, int prec)
{
	int j;

	seq_printf(p, "%*s: ", prec, "TLB");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).flush_tlb_all);
	seq_printf(p, " flush_tlb_all\n");

	seq_printf(p, "%*s: ", prec, "TLB");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).flush_tlb_mm);
	seq_printf(p, " flush_tlb_mm\n");

	seq_printf(p, "%*s: ", prec, "TLB");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).flush_tlb_range);
	seq_printf(p, " flush_tlb_range\n");

	seq_printf(p, "%*s: ", prec, "TLB");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).flush_tlb_page);
	seq_printf(p, " flush_tlb_page\n");

	seq_printf(p, "%*s: ", prec, "TLB");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).flush_tlb_kernel_range);
	seq_printf(p, " flush_tlb_kernel_range\n");

	seq_printf(p, "%*s: ", prec, "TLB");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).flush_pmd_tlb_range);
	seq_printf(p, " flush_pmd_tlb_range\n");

#if PAGE_SIZE == SZ_4K
	seq_printf(p, "%*s: ", prec, "TLB");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).flush_pud_tlb_range);
	seq_printf(p, " flush_pud_tlb_range\n");
#endif

	seq_printf(p, "%*s: ", prec, "TLB");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).local_flush_tlb_page);
	seq_printf(p, " local_flush_tlb_page\n");

	seq_printf(p, "%*s: ", prec, "TLB");
	for_each_online_cpu(j)
		seq_printf(p, "%10u ", per_cpu(irq_stat, j).local_flush_tlb_all);
	seq_printf(p, " local_flush_tlb_all\n");
}
