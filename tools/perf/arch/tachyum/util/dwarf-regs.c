// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2023 Tachyum
 * Mapping of DWARF debug register numbers into register names.
 */

#include <stddef.h>
#include <errno.h> /* for EINVAL */
#include <string.h> /* for strcmp */
#include <dwarf-regs.h>

struct pt_regs_dwarfnum {
	const char *name;
	unsigned int dwarfnum;
};

#define REG_DWARFNUM_NAME(r, num) {.name = r, .dwarfnum = num}
#define REG_DWARFNUM_END {.name = NULL, .dwarfnum = 0}

struct pt_regs_dwarfnum tachyum_dwarf_regs_table[] = {
	REG_DWARFNUM_NAME("%r0", 0),
	REG_DWARFNUM_NAME("%r1", 1),
	REG_DWARFNUM_NAME("%r2", 2),
	REG_DWARFNUM_NAME("%r3", 3),
	REG_DWARFNUM_NAME("%r4", 4),
	REG_DWARFNUM_NAME("%r5", 5),
	REG_DWARFNUM_NAME("%r6", 6),
	REG_DWARFNUM_NAME("%r7", 7),
	REG_DWARFNUM_NAME("%r8", 8),
	REG_DWARFNUM_NAME("%r9", 9),
	REG_DWARFNUM_NAME("%r10", 10),
	REG_DWARFNUM_NAME("%r11", 11),
	REG_DWARFNUM_NAME("%r12", 12),
	REG_DWARFNUM_NAME("%r13", 13),
	REG_DWARFNUM_NAME("%r14", 14),
	REG_DWARFNUM_NAME("%r15", 15),
	REG_DWARFNUM_NAME("%r16", 16),
	REG_DWARFNUM_NAME("%r17", 17),
	REG_DWARFNUM_NAME("%r18", 18),
	REG_DWARFNUM_NAME("%r19", 19),
	REG_DWARFNUM_NAME("%r20", 20),
	REG_DWARFNUM_NAME("%r21", 21),
	REG_DWARFNUM_NAME("%r22", 22),
	REG_DWARFNUM_NAME("%r23", 23),
	REG_DWARFNUM_NAME("%r24", 24),
	REG_DWARFNUM_NAME("%r25", 25),
	REG_DWARFNUM_NAME("%r26", 26),
	REG_DWARFNUM_NAME("%r27", 27),
	REG_DWARFNUM_NAME("%r28", 28),
	REG_DWARFNUM_NAME("%r29", 29),
	REG_DWARFNUM_NAME("%r30", 30),
	REG_DWARFNUM_NAME("%r31", 31),
	REG_DWARFNUM_END,
};

#define TACHYUM_MAX_REGS ((sizeof(tachyum_dwarf_regs_table) / \
		 sizeof(tachyum_dwarf_regs_table[0])) - 1)

const char *get_arch_regstr(unsigned int n)
{
	return (n < TACHYUM_MAX_REGS) ? tachyum_dwarf_regs_table[n].name : NULL;
}

int regs_query_register_offset(const char *name)
{
	const struct pt_regs_dwarfnum *roff;

	for (roff = tachyum_dwarf_regs_table; roff->name; roff++)
		if (!strcmp(roff->name, name))
			return roff->dwarfnum;
	return -EINVAL;
}
