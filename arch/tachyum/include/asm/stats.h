#ifndef _ASM_TACHYUM_STATS_H
#define _ASM_TACHYUM_STATS_H

enum {
	PSTATID_LOCALITY_LOCAL = 0,
	PSTATID_LOCALITY_GLOBAL = 1,
	PSTATID_LOCALITY__NR = 2
};

enum {
	PSTATID_SCOPE_ENTIRE = 0,
	PSTATID_SCOPE_KERNEL = 1,
	PSTATID_SCOPE_USER = 2,
	PSTATID_SCOPE__NR = 3,
};

enum {
	PSTATID_RANGE_WHOLE = 0,
	PSTATID_RANGE_PURGE_SZ_0 = 1,
	PSTATID_RANGE_PURGE_SZ_1 = 2,
	PSTATID_RANGE_PURGE_SZ_2 = 3,
	PSTATID_RANGE__NR = 4,
};

void purgestat_show(struct seq_file *p, int prec);
void tlbstat_show(struct seq_file *p, int prec);
void pgdirstat_show(struct seq_file *p, int prec);

#endif
