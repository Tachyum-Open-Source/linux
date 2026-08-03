// SPDX-License-Identifier: GPL-2.0

#include <asm/page.h>
#include <linux/pgtable.h>
#include <asm/tlbflush.h>
#include <linux/mm.h>
#include <linux/smp.h>
#include <linux/sched.h>
#include <linux/seq_file.h>

#ifdef CONFIG_TACHYUM_IPI_TLBFLUSH
# ifdef IPI_TLBFLUSH_WAIT
atomic64_t tachyum_global_tlb_count_lock = ATOMIC64_INIT(0);
atomic64_t tachyum_kernel_tlb_count_lock = ATOMIC64_INIT(0);
atomic64_t tachyum_user_tlb_count_lock = ATOMIC64_INIT(0);
#endif

u64 tachyum_kernel_tlb_start_addr;
u64 tachyum_kernel_tlb_end_addr;
u64 tachyum_kernel_tlb_stride;
u64 tachyum_user_tlb_start_addr;
u64 tachyum_user_tlb_end_addr;
u64 tachyum_user_tlb_asid;
u64 tachyum_user_tlb_stride;
#endif
