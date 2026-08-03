/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum, Inc.
 */

#ifndef _ASM_TACHYUM_PGTABLE_BITS_H
#define _ASM_TACHYUM_PGTABLE_BITS_H

#include <asm/csr.h>
#include <linux/bitfield.h>

/* Memory attributes */
#define _PAGE_MEMATTR_INVALID       (0)
#define _PAGE_MEMATTR_WRITE_BACK    (1)
#define _PAGE_MEMATTR_WRITE_THROUGH (2)
#define _PAGE_MEMATTR_UNCACHEABLE   (3)
#define _PAGE_MEMATTR_DEVICE        (4)

/* Tachyum macros */
#define _PAGE_LEAF          TACHYUM_PTE_S_MASK            /* PTE is pointer to leaf at any: L3, L2, L1 */
#define _PAGE_PRESENT       TACHYUM_PTE_VALID_MASK        /* Valid */
#define _PAGE_READ          TACHYUM_PTE_READ_MASK         /* Readable */
#define _PAGE_WRITE         TACHYUM_PTE_WRITE_MASK        /* Writable */
#define _PAGE_EXEC          TACHYUM_PTE_EXEC_MASK         /* Executable */
#define _PAGE_ACCESSED      TACHYUM_PTE_ACCESSED_MASK     /* Set by hardware on any access */
#define _PAGE_DIRTY         TACHYUM_PTE_MODIFIED_MASK     /* Set by hardware on any access / modify bit */
#define _PAGE_SPECIAL       TACHYUM_PTE_SW1_MASK          /* SW defined page */
#define _PAGE_SWP_EXCLUSIVE TACHYUM_PTE_READ_MASK         /* Swap marker when valid=0, bit 1 */

/* Implicit S=0 creates a small page table */
#define _PAGE_TABLE         (_PAGE_PRESENT)
#define _PAGE_ATTR_MEMORY   (TACHYUM_PTE_MAI_DEPS(_PAGE_MEMATTR_WRITE_BACK))
#define _PAGE_ATTR_IO       (TACHYUM_PTE_MAI_DEPS(_PAGE_MEMATTR_DEVICE))
#define _PAGE_ATTR_WC       (TACHYUM_PTE_MAI_DEPS(_PAGE_MEMATTR_UNCACHEABLE))

/* Memory-attribute (MAI) field mask, cleared before depositing a new attr */
#define _PAGE_ATTR_MASK     (TACHYUM_PTE_MAI_MASK)

#if defined(CONFIG_PGTABLE_L23_MERGE)
// XXX this is only valid in 4K mode
#define _PAGE_TABLE_PUD (_PAGE_PRESENT | TACHYUM_PTE_S_MASK)
#endif

/* Use Linux abstraction over HW PA field */
#define _PAGE_PFN_SHIFT TACHYUM_PTE_PFN_SHIFT
#define PFN_PTE_SHIFT TACHYUM_PTE_PFN_SHIFT

/*
 * Set of bits to preserve across pte_modify().  The memory attribute (MAI)
 * field has to be cleared as well: every prot handed to pte_modify() already
 * carries its own MAI, so keeping the old one would OR two attributes together
 * and yield a wrong or reserved encoding (e.g. DEVICE=4 | WRITE_BACK=1 == 5).
 */
#define _PAGE_CHG_MASK  (~(unsigned long)(_PAGE_PRESENT | _PAGE_READ | _PAGE_WRITE | \
					  _PAGE_EXEC | _PAGE_ATTR_MASK))

#endif /* _ASM_TACHYUM_PGTABLE_BITS_H */
