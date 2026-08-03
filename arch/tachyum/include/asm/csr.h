/*
 * Copyright (C) 2018 Tachyum, Inc.
 *
 *   This program is free software; you can redistribute it and/or
 *   modify it under the terms of the GNU General Public License
 *   as published by the Free Software Foundation, version 2.
 *
 *   This program is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *   GNU General Public License for more details.
 */

#ifndef _ASM_TACHYUM_CSR_H
#define _ASM_TACHYUM_CSR_H

#include <linux/const.h>
#include <asm/asm.h>

#include <asm/cpu_registers.h>

#define TACHYUM_xISR_RWX_MASK     (TACHYUM_xISR_R_MASK | TACHYUM_xISR_W_MASK | TACHYUM_xISR_X_MASK)

#define TACHYUM_IRQL_DEFAULT      (0xFDul)

#if (CONFIG_TACHYUM_BASE_PAGE == 4)
#    define xMMU_PA                 (TACHYUM_xMMU_PA_MASK)
#    define xUMMU_PA                (TACHYUM_xUMMU_PA_MASK)
#    define TACHYUM_PTE_PFN_SHIFT   12
#elif (CONFIG_TACHYUM_BASE_PAGE == 64)
#    define xMMU_PA                 (TACHYUM_xMMU_PA_MASK & (TACHYUM_xMMU_PA_MASK << 4))
#    define xUMMU_PA                (TACHYUM_xUMMU_PA_MASK & (TACHYUM_xUMMU_PA_MASK << 4))
#    define TACHYUM_PTE_PFN_SHIFT   16
#endif

/* KMMU and KUMMU mode settings based on menuconfig selection */
#if (CONFIG_TACHYUM_BASE_PAGE == 4)
#    define xGCR_MMU_SETTINGS           (TACHYUM_xGCR_PS_DEPS(TACHYUM_PS_4K) | (TACHYUM_xGCR_ME_MASK))
#  if (CONFIG_PGTABLE_LEVELS == 5) || ((CONFIG_PGTABLE_LEVELS == 4) && defined(CONFIG_PGTABLE_L23_MERGE))
#    define xMMU_MMU_PWL5_SETTINGS      (TACHYUM_xMMU_PWL_DEPS(0))
#    define xMMU_MMU_PWL4_SETTINGS      (TACHYUM_xMMU_PWL_DEPS(1))
#    define xMMU_MMU_PWL3_SETTINGS      (TACHYUM_xMMU_PWL_DEPS(2))
#    define xMMU_MMU_SETTINGS           (xMMU_MMU_PWL5_SETTINGS)
#  elif (CONFIG_PGTABLE_LEVELS == 4)
#    define xMMU_MMU_SETTINGS           (TACHYUM_xMMU_PWL_DEPS(1))
#  else
#    error "Unsupported PWL for 4K pages"
#  endif
#elif (CONFIG_TACHYUM_BASE_PAGE == 64)
#    define xGCR_MMU_SETTINGS           (TACHYUM_xGCR_PS_DEPS(TACHYUM_PS_64K) | (TACHYUM_xGCR_ME_MASK))
#  if (CONFIG_PGTABLE_LEVELS == 4)
#    define xMMU_MMU_PWL4_SETTINGS      (TACHYUM_xMMU_PWL_DEPS(0))
#    define xMMU_MMU_PWL3_SETTINGS      (TACHYUM_xMMU_PWL_DEPS(1))
#    define xMMU_MMU_SETTINGS           (xMMU_MMU_PWL4_SETTINGS)
#  elif (CONFIG_PGTABLE_LEVELS == 3)
#    define xMMU_MMU_SETTINGS           (TACHYUM_xMMU_PWL_DEPS(1))
#  else
#    error "Unsupported PWL for 64K pages"
#  endif
#else
#    error "Unsupported TACHYUM_BASE_PAGE / CONFIG_PGTABLE_LEVELS configuration"
#endif

#define TACHYUM_NOT_IMPLEMENTED   (0)
#define TACHYUM_DISABLED          (0)

#ifndef __ASSEMBLY__

/* Tachyum exception table */
extern const char tachyum_ivt[];

#define csr_ei(val)						\
({								\
	unsigned long __v = (unsigned long)(val);		\
	__asm__ __volatile__ ("ei %0" :: "r"(__v) : "memory");	\
})

#define csr_di()						\
({								\
	register unsigned long __v;				\
	__asm__ __volatile__ ("di %0"				\
			      : "=r" (__v) :			\
			      : "memory");			\
	__v;							\
})

#define csr_read(csr)						\
({								\
	register unsigned long __v;				\
	__asm__ __volatile__ ("mfs %0, " #csr			\
			      : "=r" (__v) :			\
			      : "memory");			\
	__v;							\
})

#define csr_write(csr, val)					\
({								\
	unsigned long __v = (unsigned long)(val);		\
	__asm__ __volatile__ ("mtsb " #csr ", %0"		\
			      : : "r" (__v)			\
			      : "memory");			\
})

#define csr_read_set(csr, val)						\
({									\
	unsigned long t_irq;						\
	unsigned long t_val;						\
	unsigned long mask = (unsigned long)(val);			\
	__asm__ __volatile__						\
		( "di   %[t_irq]\n\t"					\
		  "mfs  %[t_val], " #csr "\n\t"				\
		  "or   %[t_val], %[t_val], %[mask]\n\t"		\
		  "mtsb " #csr ", %[t_val]\n\t"				\
		  "ei   %[t_irq]\n\t"					\
		  : [t_irq] "=&r" (t_irq), [t_val] "=&r" (t_val)	\
		  : [mask] "rI" (mask)					\
		  : "memory");						\
	t_val;								\
})

#define csr_set(csr, val)						\
({									\
	csr_read_set(csr, val);						\
})

#define csr_read_clear(csr, val)					\
({									\
	unsigned long t_irq;						\
	unsigned long t_val;						\
	unsigned long mask = ~(unsigned long)(val);			\
	__asm__ __volatile__						\
		( "di   %[t_irq]\n\t"					\
		  "mfs  %[t_val], " #csr "\n\t"				\
		  "and  %[t_val], %[t_val], %[mask]\n\t"		\
		  "mtsb " #csr ", %[t_val]\n\t"				\
		  "ei   %[t_irq]\n\t"					\
		  : [t_irq] "=&r" (t_irq), [t_val] "=&r" (t_val)	\
		  : [mask] "rI" (mask)					\
		  : "memory");						\
	t_val;								\
})

#define csr_clear(csr, val)						\
({									\
	csr_read_clear(csr, val);					\
})

#define csr_kum_enable()						\
({									\
	unsigned long t_irq;						\
	unsigned long t_val;						\
	__asm__ __volatile__						\
		( "di   %[t_irq]\n\t"					\
		  "mfs  %[t_val], csr\n\t"				\
		  "or   %[t_val], %[t_val], %[mask]\n\t"		\
		  "mtsb csr, %[t_val]\n\t"				\
		  "ei   %[t_irq]\n\t"					\
		  : [t_irq] "=&r" (t_irq), [t_val] "=&r" (t_val)	\
		  : [mask] "I" (TACHYUM_xCSR_KUM_MASK)			\
		  : "memory");						\
})

#define csr_kum_disable()						\
({									\
	unsigned long t_irq;						\
	unsigned long t_val;						\
	__asm__ __volatile__						\
		( "di   %[t_irq]\n\t"					\
		  "mfs  %[t_val], csr\n\t"				\
		  "and  %[t_val], %[t_val], %[mask]\n\t"		\
		  "mtsb csr, %[t_val]\n\t"				\
		  "ei   %[t_irq]\n\t"					\
		  : [t_irq] "=&r" (t_irq), [t_val] "=&r" (t_val)	\
		  : [mask] "I" (~TACHYUM_xCSR_KUM_MASK)			\
		  : "memory");						\
})

#endif /* __ASSEMBLY__ */

#endif /* _ASM_TACHYUM_CSR_H */
