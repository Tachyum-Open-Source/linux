#include <linux/module.h>
#include <linux/kdb.h>
#include <asm/pgtable.h>

extern int kdbgetularg(const char *, unsigned long *);

#define TO_LEVEL_ID(level) ({ BUG_ON((level) == 0); ((level) - 1); })

#define INDENT_PGD
#if ((CONFIG_PGTABLE_LEVELS) == 5)
static char* level_indent[CONFIG_PGTABLE_LEVELS] = {
	"        ",
	"      ",
	"    ",
	"  ",
	""
};
#elif ((CONFIG_PGTABLE_LEVELS) == 4)
static char* level_indent[CONFIG_PGTABLE_LEVELS] = {
	"      ",
	"    ",
	"  ",
	""
};
#elif ((CONFIG_PGTABLE_LEVELS) == 3)
static char* level_indent[CONFIG_PGTABLE_LEVELS] = {
	"    ",
	"  ",
	""
};
#endif

static char *convert_perm[] = {
	"---",
	"--x",
	"-w-",
	"-wx",
	"r--",
	"r-x",
	"rw-",
	"rwx"
};

#define PGTREE_STATS_STARTED	(1UL << 0)
struct pgtree_stats {
	u64 flags[CONFIG_PGTABLE_LEVELS];
	u64 total_nr[CONFIG_PGTABLE_LEVELS];
	u64 consecutive_nr[CONFIG_PGTABLE_LEVELS];
	u64 last_pfn[CONFIG_PGTABLE_LEVELS];
};

#define PGTREE_INFO_ENTRY	(1UL << 0)
#define PGTREE_INFO_STATS	(1UL << 1)
#define PGTREE_INFO_GARBAGE	(1UL << 1)

struct pgtree_info {
	u64 flags;
	struct pgtree_stats stats;
	u64 useraddr[CONFIG_PGTABLE_LEVELS];
};

static bool exceeds_level_limit(u64 level, u64 limit)
{
	return level <= limit;
}

static void kdb_pgdir_store_user(struct pgtree_info *info, u64 index, u64 level) {
	u64 level_id = TO_LEVEL_ID(level);
	info->useraddr[level_id] = (index << (9 * level_id)) << PAGE_SHIFT;
}

static void* kdb_pgdir_get_useraddr(struct pgtree_info *info, u64 level) {
	u64 useraddr = 0, level_id;

	for (level_id = TO_LEVEL_ID(level); level_id < CONFIG_PGTABLE_LEVELS; level_id++) {
		useraddr |= info->useraddr[level_id];
	}

	return (void*)useraddr;
}

static void kdb_pgdir_print_leaf(struct pgtree_info *info, u64 level, unsigned index, u64 val, void* kaddr, void* uaddr) {
	u64 level_id = TO_LEVEL_ID(level);
	u8 perm_idx = 0;

	if (val & TACHYUM_PTE_READ_MASK)
		perm_idx += 4;
	if (val & TACHYUM_PTE_WRITE_MASK)
		perm_idx += 2;
	if (val & TACHYUM_PTE_EXEC_MASK)
		perm_idx += 1;

	if (info->flags & PGTREE_INFO_ENTRY) {
		kdb_printf("%s:L%1d [%s]%4d:V0x%px:K0x%px:U0x%px\n",
			level_indent[level_id], (unsigned int)level, convert_perm[perm_idx], index, (void*)val, kaddr, uaddr);
	}
}

static void kdb_pgdir_print_table(struct pgtree_info *info, u64 level, unsigned index, u64 val, void* kaddr) {
	u64 level_id = TO_LEVEL_ID(level);
	if (info->flags & PGTREE_INFO_ENTRY) {
		kdb_printf("%s:T%1d%4d:V0x%px:K0x%px\n",
			level_indent[level_id], (unsigned int)level, index, (void*)val, kaddr);
	}
}

static void kdb_pgdir_print_garbage(struct pgtree_info *info, u64 level, unsigned index, u64 val) {
	u64 level_id = TO_LEVEL_ID(level);
	if ((info->flags & PGTREE_INFO_ENTRY) && val) {
		kdb_printf("%s:G%1d%4d:V0x%px\n",
			level_indent[level_id], (unsigned int)level, index, (void*)val);
	}
}

static void kdb_pgdir_stats(struct pgtree_info *info, u64 pfn, u64 level) {
	struct pgtree_stats *stats = &info->stats;
	u64 level_pfn;
	u64 level_id = TO_LEVEL_ID(level);

	/* 1_PFN (4K) for L1, 512_PFN (2M) for L2, ... */
	level_pfn = (1 << ( 9 * (level_id)));

	stats->total_nr[level_id]++;
	if (stats->last_pfn[level_id] + level_pfn == pfn) {
		stats->consecutive_nr[level_id]++;
		// first continuity, count starting page
		if (!(stats->flags[level_id] & PGTREE_STATS_STARTED)) {
			stats->consecutive_nr[level_id]++;
		}
		stats->flags[level_id] |= PGTREE_STATS_STARTED;
	} else {
		stats->flags[level_id] &= ~PGTREE_STATS_STARTED;
	}
	stats->last_pfn[level_id] = pfn;
}

static void pgtree_dump_stats(struct pgtree_info *info, u64 level, u64 lim_level) {
	struct pgtree_stats *stats = &info->stats;
	u64 level_id;
	u64 percentage;

	kdb_printf("stats level:total:consecutive:percentage\n");
	for (;!exceeds_level_limit(level, lim_level); level--) {
		level_id = TO_LEVEL_ID(level);
		percentage = !stats->total_nr[level_id] ? 0 :
					(100 * stats->consecutive_nr[level_id]) / stats->total_nr[level_id];

		kdb_printf("%lld:%lld:%lld:%lld%%\n",
				level, stats->total_nr[level_id], stats->consecutive_nr[level_id], percentage);
	}
}

static void dump_pte(pte_t *ptep, struct pgtree_info *info, u64 level, u64 lim_level) {
	void *tmp_kern, *tmp_user;
	u64 tmp_val;
	pte_t pte;
	int i;

	if (exceeds_level_limit(level, lim_level))
		return;

	for (i = 0; i < PTRS_PER_PTE; i++) {
		pte = ptep[i];
		tmp_val = pte_val(pte);
		if ((TACHYUM_PTE_VALID_MASK & tmp_val) && (TACHYUM_PTE_S_MASK & tmp_val)) {
			kdb_pgdir_store_user(info, i, level);
			tmp_kern = pfn_to_virt(pte_pfn(pte));
			tmp_user = kdb_pgdir_get_useraddr(info, level);
			kdb_pgdir_print_leaf(info, level, i, tmp_val, tmp_kern, tmp_user);
			kdb_pgdir_stats(info, pte_pfn(pte), level);
		} else {
			kdb_pgdir_print_garbage(info, level, i, tmp_val);
		}
	}
}

static void dump_pmd(pmd_t *pmdp, struct pgtree_info *info, u64 level, u64 lim_level) {
	void *tmp_kern, *tmp_user;
	u64 tmp_val;
	pmd_t pmd;
	int i;

	if (exceeds_level_limit(level, lim_level))
		return;

	for (i = 0; i < PTRS_PER_PMD; i++) {
		pmd = pmdp[i];
		tmp_val = pmd_val(pmd);
		if (TACHYUM_PTE_VALID_MASK & tmp_val) {
			kdb_pgdir_store_user(info, i, level);
			tmp_kern = pfn_to_virt(_pmd_pfn(pmd));
			if (TACHYUM_PTE_S_MASK & tmp_val) {
				tmp_user = kdb_pgdir_get_useraddr(info, level);
				kdb_pgdir_print_leaf(info, level, i, tmp_val, tmp_kern, tmp_user);
				kdb_pgdir_stats(info, _pmd_pfn(pmd), level);
			} else {
				kdb_pgdir_print_table(info, level, i, tmp_val, tmp_kern);
				//kdb_pgdir_stats(info, _pmd_pfn(pmd), level);
				dump_pte(pfn_to_virt(_pmd_pfn(pmd)), info, level - 1, lim_level);
			}
		} else {
			kdb_pgdir_print_garbage(info, level, i, tmp_val);
		}
	}
}

#if ((CONFIG_PGTABLE_LEVELS) > 3)
static void dump_pud(pud_t *pudp, struct pgtree_info *info, u64 level, u64 lim_level) {
	void *tmp_kern;
	u64 tmp_val;
	pud_t pud;
	int i;

	if (exceeds_level_limit(level, lim_level))
		return;

	for (i = 0; i < PTRS_PER_PUD; i++) {
		pud = pudp[i];
		tmp_val = pud_val(pud);
		if (TACHYUM_PTE_VALID_MASK & tmp_val) {
			kdb_pgdir_store_user(info, i, level);
			tmp_kern = pfn_to_virt(_pud_pfn(pud));
			if (!(TACHYUM_PTE_S_MASK & tmp_val)) {
				kdb_pgdir_print_table(info, level, i, tmp_val, tmp_kern);
				//kdb_pgdir_stats(info, _pud_pfn(pud), level);
				dump_pmd(pfn_to_virt(_pud_pfn(pud)), info, level - 1, lim_level);
			} else {
				kdb_pgdir_print_garbage(info, level, i, tmp_val);
			}

		} else {
			kdb_pgdir_print_garbage(info, level, i, tmp_val);
		}
	}
}
#endif

#if ((CONFIG_PGTABLE_LEVELS) > 4)
static void dump_p4d(p4d_t *p4dp, struct pgtree_info *info, u64 level, u64 lim_level) {
	void *tmp_kern;
	u64 tmp_val;
	p4d_t p4d;
	int i;

	if (exceeds_level_limit(level, lim_level))
		return;

	for (i = 0; i < PTRS_PER_P4D; i++) {
		p4d = p4dp[i];
		tmp_val = p4d_val(p4d);
		if (TACHYUM_PTE_VALID_MASK & tmp_val) {
			kdb_pgdir_store_user(info, i, level);
			tmp_kern = pfn_to_virt(_p4d_pfn(p4d));
			if (!(TACHYUM_PTE_S_MASK & tmp_val)) {
				kdb_pgdir_print_table(info, level, i, tmp_val, tmp_kern);
				//kdb_pgdir_stats(info, _p4d_pfn(p4d), level);
				dump_pud(pfn_to_virt(_p4d_pfn(p4d)), info, level - 1, lim_level);
			} else {
				kdb_pgdir_print_garbage(info, level, i, tmp_val);
			}
		} else {
			kdb_pgdir_print_garbage(info, level, i, tmp_val);
		}
	}
}
#endif

static void dump_pgd(pgd_t *pgdp, struct pgtree_info *info, u64 level, u64 lim_level) {
#if ((CONFIG_PGTABLE_LEVELS) == 5)
	void (*fn)(p4d_t *, struct pgtree_info *, u64, u64) = dump_p4d;
#elif ((CONFIG_PGTABLE_LEVELS) == 4)
	void (*fn)(pud_t *, struct pgtree_info *, u64, u64) = dump_pud;
#elif ((CONFIG_PGTABLE_LEVELS) == 3)
	void (*fn)(pmd_t *, struct pgtree_info *, u64, u64) = dump_pmd;
#endif
	void *tmp_kern;
	u64 tmp_val;
	pgd_t pgd;
	int i;

	if (exceeds_level_limit(level, lim_level))
		return;

	for (i = 0; i < PTRS_PER_PGDIR; i++) {
		pgd = pgdp[i];
		tmp_val = pgd_val(pgd);
		if (TACHYUM_PTE_VALID_MASK & tmp_val) {
			kdb_pgdir_store_user(info, i, level);
			tmp_kern = pfn_to_virt(_pgd_pfn(pgd));
			if (!(TACHYUM_PTE_S_MASK & tmp_val)) {
				kdb_pgdir_print_table(info, level, i, tmp_val, tmp_kern);
				//kdb_pgdir_stats(info, _pgd_pfn(pgd), level);
				fn(pfn_to_virt(_pgd_pfn(pgd)), info, level - 1, lim_level);
			} else {
				kdb_pgdir_print_garbage(info, level, i, tmp_val);
			}
		} else {
			kdb_pgdir_print_garbage(info, level, i, tmp_val);
		}
	}
}

#define ARG_INFO	(1)
#define ARG_PID		(2)
#define ARG_LEVELS_NR	(3)

static int kdb_pgtree_cmd(int argc, const char **argv)
{
	struct task_struct *p;
	unsigned long pid, level, lim_level;
	struct pgtree_info info = {0};

	level = lim_level = CONFIG_PGTABLE_LEVELS;

	/* quick help */
	if (argc == 1 && ( ((char *)argv[ARG_INFO])[0] == 'h' || ((char *)argv[ARG_INFO])[0] == '?')) {
		kdb_printf("Print pgtree of PID 1 on all levels \n");
		kdb_printf("  pgtree - 1 - \n");
		kdb_printf("Print pgtree of PID 1 on from pgdir to level 3 \n");
		kdb_printf("  pgtree - 1 3 \n");
		kdb_printf("Print only consensutive statistics \n");
		kdb_printf("  pgtree s 1 - \n");
		kdb_printf("\n\nOutput format:\n");
		kdb_printf("pgtree:[physical addr of pgdir]:[virtual addr of pgdir]:[number of levels]\n");
		kdb_printf(" [L|T|G][pte index in table]:[raw pte value at index]:[virtual addr of pte_pfn]\n\n");
		return 0;
	}

	if (argc != 3)
		return KDB_ARGCOUNT;

	if (((char *)argv[ARG_INFO])[0] == 's') {
		info.flags = PGTREE_INFO_STATS;
	} else {
		info.flags = PGTREE_INFO_STATS | PGTREE_INFO_ENTRY;
	}

	if (((char *)argv[ARG_PID])[0] == '-') {
		p = current;
	} else {
		if (kdbgetularg((char *)argv[ARG_PID], &pid))
				return KDB_BADINT;

		p = find_task_by_pid_ns(pid, &init_pid_ns);
		if (!p) {
			kdb_printf("No process with pid == %ld found\n", pid);
			return KDB_NOPERM;
		}
	}

	if (!p->mm) {
		kdb_printf("Process %ld is not a userspace process\n", pid);
		return KDB_NOPERM;
	}

	if (((char *)argv[ARG_LEVELS_NR])[0] != '-') {
		if (kdbgetularg((char *)argv[ARG_LEVELS_NR], &lim_level) ||
		    lim_level > CONFIG_PGTABLE_LEVELS || lim_level == 0)
			return KDB_BADINT;
	}

	lim_level = CONFIG_PGTABLE_LEVELS - lim_level;

	BUG_ON(p->comm == NULL);
	kdb_printf("Inspecting process (%d) : %s\n", p->pid, p->comm);
	kdb_printf("pgtree:0x%px:0x%px:%d\n\n", (void*)(virt_to_pfn(p->mm->pgd) << _PAGE_PFN_SHIFT), p->mm->pgd, CONFIG_PGTABLE_LEVELS);

	dump_pgd(p->mm->pgd, &info, level, lim_level);

	pgtree_dump_stats(&info, level, lim_level);


	return 0;
}

static kdbtab_t pgtree_cmd = {
	.name = "pgtree",
	.func = kdb_pgtree_cmd,
	.usage = "s|- <pid>|<-> <<nr_levels>>",
	.help = "Dump process PG table",
};

static int __init kdb_pgtree_cmd_init(void)
{
	kdb_register(&pgtree_cmd);
	return 0;
}

static void __exit kdb_pgtree_cmd_exit(void)
{
	kdb_unregister(&pgtree_cmd);
}

module_init(kdb_pgtree_cmd_init);
module_exit(kdb_pgtree_cmd_exit);

MODULE_AUTHOR("Tachyum");
MODULE_DESCRIPTION("Dump process page tree");
MODULE_LICENSE("GPL");
