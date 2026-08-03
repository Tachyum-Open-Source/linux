/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum
 *
 */

#ifndef __TACHYUM_KVM_HOST_H__
#define __TACHYUM_KVM_HOST_H__

#include <linux/types.h>
#include <linux/kvm.h>
#include <linux/kvm_types.h>
#include <asm/kvm_vcpu_timer.h>
#include <asm/vtic.h>

#define KVM_MAX_VCPUS			(1U << 6)

#define KVM_HALT_POLL_NS_DEFAULT	500000

#define KVM_VCPU_MAX_FEATURES		0

#define KVM_REQ_SLEEP \
	KVM_ARCH_REQ_FLAGS(0, KVM_REQUEST_WAIT | KVM_REQUEST_NO_WAKEUP)
#define KVM_REQ_VCPU_RESET		KVM_ARCH_REQ(1)
#define KVM_REQ_UPDATE_HKMMU		KVM_ARCH_REQ(2)

struct kvm_vm_stat {
	struct kvm_vm_stat_generic generic;
	ulong remote_tlb_flush;
};

struct kvm_vcpu_stat {
	struct kvm_vcpu_stat_generic generic;
	u64 hvc_exit_stat;
	u64 wfe_exit_stat;
	u64 wfi_exit_stat;
	u64 mmio_exit_user;
	u64 mmio_exit_kernel;
	u64 signal_exits;
	u64 exits;
};

struct kvm_arch_memory_slot {
};

struct kvm_vmid {
	/*
	 * Writes to vmid_version and vmid happen with vmid_lock held
	 * whereas reads happen without any lock held.
	 */
	unsigned long vmid_version;
	unsigned long vmid;
};

struct kvm_arch {
	u32 gid;
	/* stage2 page table */
	pgd_t *pgd;
	phys_addr_t pgd_phys;
	u64 populated;
	struct kvm_vtic vtic;
};

struct kvm_mmio_decode {
	unsigned long insn;
	int insn_len;
	int len;
	int shift;
	int return_handled;
};

#define KVM_MMU_PAGE_CACHE_NR_OBJS	32

struct kvm_mmu_page_cache {
	int nobjs;
	void *objects[KVM_MMU_PAGE_CACHE_NR_OBJS];
};

struct kvm_cpu_trap {
	u64 hip;
	u64 hifa;
	u64 hisr;
	u64 hcsr;
};

struct kvm_cpu_guest_context {
	uint64_t regs[32];
	unsigned long rsp;
	unsigned long pc;
} __attribute__ ((aligned(16)));

struct kvm_cpu_host_context {
	uint64_t regs[18];
	unsigned long rsp;
	unsigned long htp;
} __attribute__ ((aligned(16)));

struct kvm_vcpu_csr {
	u64 ktp;
	u64 ktmp0;
	/* csr */
	u64 kcsr;
	u64 kdcsr;
	u64 kxcsr;
	u64 kxdcsr;
	/* exception related regs */
	u64 kip;
	u64 kifa;
	u64 kisr;
	u64 kivt;
	/* pending interrupts */
	u64 kirqp0;
	u64 kirqp1;
	u64 kirqp2;
	u64 kirqp3;
	/* timer */
	u64 ktimec;
	u64 ktimeofs;
	u64 htimeofs;
	u64 htime;
	u64 ktimer;
	u64 kirqlm;
	u64 kirql;
	/* mmu */
	u64 kasid;
	u64 kmmu;
	u64 kummu;
	u64 kgcr;
	u64 csr;
} __attribute__ ((aligned(16)));

struct kvm_vcpu_arch {
	/* VCPU ran atleast once */
	bool ran_atleast_once;

	/* Floating point registers */
	struct user_fpsimd_state guest_fregs;
	struct tachyum_predicate_regs guest_pregs;

	/* CPU context of Host */
	struct kvm_cpu_host_context host_context;

	/* CPU context of Guest VCPU */
	struct kvm_cpu_guest_context guest_context;

	/* CPU CSR context of Guest VCPU */
	struct kvm_vcpu_csr guest_csr;

	/* CPU CSR context of Guest VCPU */
	struct kvm_vcpu_csr host_csr;

	/* CPU context upon Guest VCPU reset */
	struct kvm_cpu_guest_context guest_reset_context;

	/* CPU CSR context upon Guest VCPU reset */
	struct kvm_vcpu_csr guest_reset_csr;

	/* Destination register to patch */
	u64 dst_regno;

	struct kvm_vipi vipi;
	struct kvm_vlic vlic;
	bool in_wfi;

	phys_addr_t uart_base;
	size_t uart_size;
	void __iomem *uart_iomem;

	/*
	 * VCPU interrupts
	 *
	 * We have a lockless approach for tracking pending VCPU interrupts
	 * implemented using atomic bitops. The irqs_pending bitmap represent
	 * pending interrupts whereas irqs_pending_mask represent bits changed
	 * in irqs_pending. Our approach is modeled around multiple producer
	 * and single consumer problem where the consumer is the VCPU itself.
	 */
	unsigned long irqs_pending;
	unsigned long irqs_pending_mask;

	/* VCPU Timer */
	struct kvm_vcpu_timer timer;

	/* MMIO instruction details */
	struct kvm_mmio_decode mmio_decode;

	/* Cache pages needed to program page tables with spinlock held */
	struct kvm_mmu_page_cache mmu_page_cache;

	/* VCPU power-off state */
	bool power_off;

	/* Don't run the VCPU (blocked) */
	bool pause;

	/* SRCU lock index for in-kernel run loop */
	int srcu_idx;
};

static inline void kvm_arch_hardware_unsetup(void) {}
static inline void kvm_arch_sync_events(struct kvm *kvm) {}
static inline void kvm_arch_vcpu_uninit(struct kvm_vcpu *vcpu) {}
static inline void kvm_arch_sched_in(struct kvm_vcpu *vcpu, int cpu) {}
static inline void kvm_arch_vcpu_block_finish(struct kvm_vcpu *vcpu) {}

#define KVM_ARCH_WANT_MMU_NOTIFIER

int kvm_unmap_hva_range(struct kvm *kvm, unsigned long start,
			unsigned long end, unsigned int flags);
int kvm_set_spte_hva(struct kvm *kvm, unsigned long hva, pte_t pte);
int kvm_age_hva(struct kvm *kvm, unsigned long start, unsigned long end);
int kvm_test_age_hva(struct kvm *kvm, unsigned long hva);

/* vcpu_exit.c */
int kvm_tachyum_vcpu_uspace_return(struct kvm_vcpu *vcpu, struct kvm_run *run);
int kvm_tachyum_vcpu_exit_no_preempt(struct kvm_vcpu *vcpu, struct kvm_run *run,
			struct kvm_cpu_trap *trap);
int kvm_tachyum_vcpu_exit(struct kvm_vcpu *vcpu, struct kvm_run *run,
			struct kvm_cpu_trap *trap);

/* vcpu_switch.S */
void kvm_tachyum_switch_to(struct kvm_vcpu_arch *vcpu_arch);

/* vcpu.c */
void kvm_tachyum_vcpu_flush_interrupts(struct kvm_vcpu *vcpu);
void kvm_tachyum_vcpu_sync_interrupts(struct kvm_vcpu *vcpu);

void kvm_tachyum_check_vcpu_requests(struct kvm_vcpu *vcpu);
void kvm_tachyum_reset_vcpu(struct kvm_vcpu *vcpu);

/* vcpu_regs.c */
int kvm_tachyum_vcpu_get_reg(struct kvm_vcpu *vcpu,
		const struct kvm_one_reg *reg);
int kvm_tachyum_vcpu_set_reg(struct kvm_vcpu *vcpu,
		const struct kvm_one_reg *reg);

int kvm_tachyum_stage2_alloc_pgd(struct kvm *kvm);
void kvm_tachyum_stage2_free_pgd(struct kvm *kvm);

/* Read without redirection */
#define kvm_csr_read(csr)					\
({								\
	register unsigned long __v;				\
	__asm__ __volatile__ ("mfskb %0, " #csr			\
			      : "=r" (__v) :			\
			      : "memory");			\
	__v;							\
})

/* Write without redirection */
#define kvm_csr_write(csr, val)					\
({								\
	unsigned long __v = (unsigned long)(val);		\
	__asm__ __volatile__ ("mtskb " #csr ", %0"		\
			      : : "r" (__v)			\
			      : "memory");			\
})

#endif /* __TACHYUM_KVM_HOST_H__ */
