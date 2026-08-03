// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2021 Tachyum
 *
 */

#include <linux/bitops.h>
#include <linux/errno.h>
#include <linux/err.h>
#include <linux/kvm_host.h>
#include <asm/csr.h>
#include <asm/purge.h>
#include <linux/io.h>

void tachyum_kvm_trap_me(void)
{
	pr_err("Unexpected KVM state");
}

#define GUEST_GPR(vcpu, regno)	((vcpu)->arch.guest_context.regs[(regno)])

/**
 * Handle MMIO loads after user space emulation or in-kernel IO emulation
 */
int kvm_tachyum_vcpu_uspace_return(struct kvm_vcpu *vcpu, struct kvm_run *run)
{
	u64 regno = vcpu->arch.dst_regno;

	if (!run->mmio.is_write) {
		if (run->exit_reason == KVM_EXIT_MMIO) {
			switch (run->mmio.len) {
			case 1:
			case 2:
			case 4:
			case 8:
				memcpy(&GUEST_GPR(vcpu, regno), run->mmio.data, run->mmio.len);
			break;
			}
		} else if (run->exit_reason == KVM_EXIT_TACHYUM_CSR) {
			GUEST_GPR(vcpu, regno) = run->tachyum_mxs.val;
		}
	}

	return 0;
}

extern void fix_guest_memory2(struct kvm *kvm, u64 fault_addr, kvm_pfn_t hfn, pgprot_t gprot, bool should_create, bool writeable);

int fix_guest_memory(struct kvm_vcpu *vcpu, u64 fault_addr, u64 isr, bool should_create)
{
	struct kvm_memory_slot *memslot;
	bool writeable = false;
	kvm_pfn_t hfn;
	gfn_t gfn;
	u64 hva;
	int result = 0;
	u64 prot = 0;
	bool is_store = !!(isr & TACHYUM_xISR_W_MASK);

	if (isr & TACHYUM_xISR_R_MASK)
		prot |= _PAGE_READ | _PAGE_PRESENT;
	if (isr & TACHYUM_xISR_W_MASK)
		prot |= _PAGE_WRITE | _PAGE_READ | _PAGE_PRESENT;
	if (isr & TACHYUM_xISR_X_MASK)
		prot |= _PAGE_EXEC | _PAGE_READ | _PAGE_PRESENT;

	//TODO: need to review
	prot |= _PAGE_EXEC | _PAGE_WRITE | _PAGE_READ | _PAGE_PRESENT | _PAGE_LEAF;

	gfn = fault_addr >> PAGE_SHIFT;
	memslot = gfn_to_memslot(vcpu->kvm, gfn);
	if (memslot != NULL) {
		mutex_lock(&vcpu->kvm->slots_lock);
		hva = gfn_to_hva_memslot_prot(memslot, gfn, &writeable);
		if (kvm_is_error_hva(hva))
			tachyum_kvm_trap_me();
		if (is_store && !writeable)
			tachyum_kvm_trap_me();
		hfn = gfn_to_pfn_prot(vcpu->kvm, gfn, is_store, &writeable); //memfault
		if (is_error_noslot_pfn(hfn)) {
			/*
			 * Nothing to map, and no reference was taken -- an
			 * error pfn must never reach the stage-2 tables, where
			 * it would be installed as a bogus translation and
			 * later "released" on teardown.
			 */
			tachyum_kvm_trap_me();
			mutex_unlock(&vcpu->kvm->slots_lock);
			return 0;
		}
		fix_guest_memory2(vcpu->kvm, fault_addr, hfn, __pgprot(prot), should_create, writeable);
		purge_guest_local_single(vcpu->kvm->arch.gid,
					 fault_addr & PAGE_MASK, PURGE_SZ_0);
		result = 1;
		mutex_unlock(&vcpu->kvm->slots_lock);
	}

	return result;
}

extern int tic_virt_read(struct kvm_vtic *vtic, u64 ofs, u32 *value);
extern int tic_virt_write(struct kvm_vtic *vtic, u64 ofs, u32 value, u16 gid);

#if defined(CONFIG_TACHYUM_TIC)
#define IN_TIC_RANGE(addr) (((addr) >= 0x800070000000UL) && ((addr) < 0x800080000000UL))
#else
#define IN_TIC_RANGE(addr) (0)
#endif

int fixme_tic(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run)
{
	int result = -1;
	u32 val = 0;
	u64 hisr = trap->hisr;
	u8 fdt = TACHYUM_xISR_FDT_EXTR(hisr);
	u8 fds = TACHYUM_xISR_FDS_EXTR(hisr);
	u8 fdr = TACHYUM_xISR_FDR_EXTR(hisr);

	/* Not expected type of instruction or not 32 bit access */
	if (fdt != TACHYUM_FDT_SCALAR_INT || fds != 2) {
		pr_err("TIC unrecognized 0x%llx : 0x%llx\n", trap->hip, trap->hifa);
		return -1;
	}

	if (trap->hisr & TACHYUM_xISR_W_MASK) {
		val = GUEST_GPR(vcpu, fdr);
		result = vtic_write(&vcpu->kvm->arch.vtic, trap->hifa, val, vcpu->kvm->arch.gid);
#if 0
// deliver TIC change to KVM client
		if (!result) {
			memcpy(run->mmio.data, &val, 4);
			vcpu->mmio_needed	= 1;
			run->mmio.is_write	= true;
			run->mmio.phys_addr	= trap->hifa;
			run->mmio.len		= 4;
			run->exit_reason	= KVM_EXIT_MMIO;
		}
#endif
	} else if (trap->hisr & TACHYUM_xISR_R_MASK) {
		result = vtic_read(&vcpu->kvm->arch.vtic, trap->hifa, &val);
		if (result)
			GUEST_GPR(vcpu, fdr) = val;
#if 0
// deliver TIC change to KVM client
		else {
			vcpu->arch.dst_regno	= fdr;
			vcpu->mmio_needed	= 1;
			run->mmio.is_write	= false;
			run->mmio.phys_addr	= trap->hifa;
			run->mmio.len		= 4;
			run->exit_reason	= KVM_EXIT_MMIO;
		}
#endif
	} else {
		pr_err("TIC unrecognized 0x%llx : 0x%llx\n", trap->hip, trap->hifa);
		return -1;
	}

	vcpu->arch.guest_context.pc += trap->hisr & TACHYUM_xISR_XIMM_MASK ? 8 : 4;
	return result;
}

static const u8 fds_to_fdsb[] = {1, 2, 4, 8, 16};

int fixme_others(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run)
{
	u64 hisr = trap->hisr;
	u8 fdt = TACHYUM_xISR_FDT_EXTR(hisr);
	u8 fdsb, fds = TACHYUM_xISR_FDS_EXTR(hisr);
	u8 fdr = TACHYUM_xISR_FDR_EXTR(hisr);

	/* out of range */
	if (fds >= ARRAY_SIZE(fds_to_fdsb)) {
		pr_err("invalid fds %d\n", fds);
		return -1;
	}
	fdsb = fds_to_fdsb[fds];

	/* fault type */
	if (trap->hisr & TACHYUM_xISR_R_MASK) {
		switch (fdt) {
		case TACHYUM_FDT_SCALAR_INT:
			vcpu->arch.dst_regno	= fdr;
			vcpu->mmio_needed	= 1;
			run->mmio.is_write	= false;
			run->mmio.phys_addr	= trap->hifa;
			run->mmio.len		= fdsb;
			run->exit_reason	= KVM_EXIT_MMIO;
		break;
		default:
			pr_err("unsupported mmio load 0x%llx\n", trap->hisr);
			tachyum_kvm_trap_me();
		break;
		}
	} else if (trap->hisr & TACHYUM_xISR_W_MASK) {
		switch (fdt) {
		case TACHYUM_FDT_SCALAR_INT:
			memcpy(run->mmio.data, &GUEST_GPR(vcpu, fdr), fdsb);
			vcpu->mmio_needed	= 1;
			run->mmio.is_write	= true;
			run->mmio.phys_addr	= trap->hifa;
			run->mmio.len		= fdsb;
			run->exit_reason	= KVM_EXIT_MMIO;
		break;
		case TACHYUM_FDT_IMMEDIATE:
			memset(run->mmio.data, 0, fdsb);
			run->mmio.data[0]	= fdr;
			vcpu->mmio_needed	= 1;
			run->mmio.is_write	= true;
			run->mmio.phys_addr	= trap->hifa;
			run->mmio.len		= fdsb;
			run->exit_reason	= KVM_EXIT_MMIO;
		break;
		default:
			pr_err("unsupported mmio load 0x%llx\n", trap->hisr);
			tachyum_kvm_trap_me();
		break;
		}
	}

	vcpu->arch.guest_context.pc += trap->hisr & TACHYUM_xISR_XIMM_MASK ? 8 : 4;

	return 0;
}

int fixme_mmio(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run)
{
	int result = 0;

	if (IN_TIC_RANGE(trap->hifa))
		result = fixme_tic(vcpu, trap, run);
	else
		result = fixme_others(vcpu, trap, run);

	return result;
}

int tachyum_hyp_page_fault(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run, bool should_create)
{
	int result = 0, idx;

	idx = srcu_read_lock(&vcpu->kvm->srcu);
	result = fix_guest_memory(vcpu, trap->hifa, trap->hisr, should_create);
	srcu_read_unlock(&vcpu->kvm->srcu, idx);

	/* TODO: specific return value for non existing memslot */
	if (result == 0)
		result = fixme_mmio(vcpu, trap, run);

	return result;
}

#define _TFAULT_FIX	(1 << 0)
#define _TFAULT_HYPV	(1 << 1)
#define _TFAULT_PC	(1 << 2)

enum TFAULT_TYPE {
	TFAULT_TERMINATE,
	TFAULT_HYPVFIX		= _TFAULT_HYPV | _TFAULT_FIX,
	TFAULT_HYPVFIX_PC	= _TFAULT_HYPV | _TFAULT_FIX | _TFAULT_PC,
	TFAULT_USERFIX		= _TFAULT_FIX,
	TFAULT_USERFIX_PC	= _TFAULT_FIX | _TFAULT_PC,
};


struct tachyum_trapped_insn {
	u16 insn_id;
	enum TFAULT_TYPE (*insn_fn)(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run);
};

struct tachyum_trapped_spr {
	u16 spr_enc;
	enum TFAULT_TYPE (*mfs_fn)(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run);
	enum TFAULT_TYPE (*mts_fn)(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run);
};

enum TFAULT_TYPE fault_mts_kuart(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run)
{
	u64 regno = TACHYUM_xISR_FDR_EXTR(trap->hisr);
	u64 sprno = TACHYUM_xISR_SPR_EXTR(trap->hisr);

	vcpu->arch.dst_regno	= regno;
	vcpu->mmio_needed	= 0;
	run->tachyum_mxs.op	= KVM_TACHYUM_MTS;
	run->tachyum_mxs.spr	= sprno;
	run->tachyum_mxs.val	= GUEST_GPR(vcpu, regno);
	run->exit_reason	= KVM_EXIT_TACHYUM_CSR;

	return TFAULT_USERFIX_PC;
}

enum TFAULT_TYPE fault_mfs_kuart(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run)
{
	u64 regno = TACHYUM_xISR_FDR_EXTR(trap->hisr);
	u64 sprno = TACHYUM_xISR_SPR_EXTR(trap->hisr);

	vcpu->arch.dst_regno	= regno;
	vcpu->mmio_needed	= 0;
	run->tachyum_mxs.op	= KVM_TACHYUM_MFS;
	run->tachyum_mxs.spr	= sprno;
	run->exit_reason	= KVM_EXIT_TACHYUM_CSR;

	return TFAULT_USERFIX_PC;
}

enum TFAULT_TYPE fault_mts_kreset(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run)
{
	u64 regno = TACHYUM_xISR_FDR_EXTR(trap->hisr);
	u64 sprno = TACHYUM_xISR_SPR_EXTR(trap->hisr);
	unsigned long i;
	struct kvm_vcpu *tmp;

	if (GUEST_GPR(vcpu, regno) == TACHYUM_KRESET_POWER_OFF) {
		kvm_for_each_vcpu(i, tmp, vcpu->kvm)
			tmp->arch.power_off = true;
		kvm_make_all_cpus_request(vcpu->kvm, KVM_REQ_SLEEP);

		memset(&vcpu->run->system_event, 0, sizeof(vcpu->run->system_event));
		vcpu->run->system_event.type = KVM_SYSTEM_EVENT_SHUTDOWN;
		vcpu->run->exit_reason = KVM_EXIT_SYSTEM_EVENT;
		return TFAULT_USERFIX;
	}

	vcpu->mmio_needed	= 0;
	run->tachyum_mxs.op	= KVM_TACHYUM_MTS;
	run->tachyum_mxs.spr	= sprno;
	run->exit_reason	= KVM_EXIT_TACHYUM_CSR;
	return TFAULT_USERFIX_PC;
}

void kirq_virtual(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run);
void kirq_virtual(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run)
{
	u32 irq = 0;
	u64 regno = TACHYUM_xISR_FDR_EXTR(trap->hisr);

	if (vtic_vcpu_claim_and_clear_virq(&vcpu->kvm->arch.vtic, vcpu->vcpu_id, &irq)) {
		GUEST_GPR(vcpu, regno) = irq;
		vlic_set_processing(&vcpu->arch.vlic, TACHYUM_VLIC_VIRQ_END);
	} else {
		GUEST_GPR(vcpu, regno) = 0;
		vlic_set_processing(&vcpu->arch.vlic, TACHYUM_VLIC_NONE);
	}
}

/* Read on guest behalf */
enum TFAULT_TYPE fault_mfs_kirq(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run)
{
#if defined(CONFIG_TACHYUM_TIC)
	u64 regno = TACHYUM_xISR_FDR_EXTR(trap->hisr);
	u64 interrupt_no = 0;

	if (vlic_is_processing(&vcpu->arch.vlic, TACHYUM_VLIC_NONE)) {
		interrupt_no = 0;
		GUEST_GPR(vcpu, regno) = interrupt_no;
		if (interrupt_no == TACHYUM_IRQ_NONE) {
			vlic_set_processing(&vcpu->arch.vlic, TACHYUM_VLIC_NONE);
		} else {
			tachyum_kvm_trap_me(); // no interrupts for now
			vlic_set_processing(&vcpu->arch.vlic, TACHYUM_VLIC_IRQ);
		}
	} else if (vlic_is_processing(&vcpu->arch.vlic, TACHYUM_VLIC_VIRQ_START))
		kirq_virtual(vcpu, trap, run);
	else
#endif
		tachyum_kvm_trap_me();

	return TFAULT_HYPVFIX_PC;
}

/* Write on guest behalf */
enum TFAULT_TYPE fault_mts_kiend(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run)
{
	unsigned long irq_flags;
	u64 regno = TACHYUM_xISR_FDR_EXTR(trap->hisr);
	u64 value = GUEST_GPR(vcpu, regno);
	u64 vector = TACHYUM_xISR_VECTOR_EXTR(value);

	if (vector == TACHYUM_V_EXTINT) {
		if (vlic_is_processing(&vcpu->arch.vlic, TACHYUM_VLIC_VIRQ_END))
			vlic_set_processing(&vcpu->arch.vlic, TACHYUM_VLIC_NONE);
		else if (vlic_is_processing(&vcpu->arch.vlic, TACHYUM_VLIC_IRQ)) {
			/* EOI irq on behalf of guest */
			vlic_set_processing(&vcpu->arch.vlic, TACHYUM_VLIC_NONE);
			local_irq_save(irq_flags);
			kvm_csr_write(hgid, vcpu->kvm->arch.gid);
			kvm_csr_write(kiend, GUEST_GPR(vcpu, regno));
			kvm_csr_write(hgid, 0);
			local_irq_restore(irq_flags);
		} else
			tachyum_kvm_trap_me();
	} else if (vector == TACHYUM_V_IPI0) {
		if (vlic_is_processing(&vcpu->arch.vlic, TACHYUM_VLIC_VIPI))
			vlic_set_processing(&vcpu->arch.vlic, TACHYUM_VLIC_NONE);
		else
			tachyum_kvm_trap_me();
	} else if (vector == TACHYUM_V_TIMER) {
		if (vlic_is_processing(&vcpu->arch.vlic, TACHYUM_VLIC_NONE)) {
			local_irq_save(irq_flags);
			kvm_csr_write(hgid, vcpu->kvm->arch.gid);
			kvm_csr_write(kiend, GUEST_GPR(vcpu, regno));
			kvm_csr_write(hgid, 0);
			local_irq_restore(irq_flags);
		} else
			tachyum_kvm_trap_me();
	} else
		tachyum_kvm_trap_me();

	return TFAULT_HYPVFIX_PC;
}

enum TFAULT_TYPE fault_ipi(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run)
{
	struct kvm_vcpu *recipient_vcpu;
	int nrcpus;
	u64 recipient = TACHYUM_xISR_SPR_EXTR(trap->hisr);
	u64 type = TACHYUM_xISR_FDR_EXTR(trap->hisr);

	recipient = GUEST_GPR(vcpu, recipient);
	type = GUEST_GPR(vcpu, type);

	nrcpus = atomic_read(&vcpu->kvm->online_vcpus);
	if (recipient < nrcpus) {
		recipient_vcpu = kvm_get_vcpu(vcpu->kvm, recipient);
		vipi_set_pending_vipi(&recipient_vcpu->arch.vipi, type);
	}

	return TFAULT_HYPVFIX_PC;
}

bool tachyum_kvm_has_active_timer(struct kvm_vcpu *vcpu)
{
	unsigned long irq_flags;
	u64 ktimec, ktimer, ktime;

	/* keep consistency */
	local_irq_save(irq_flags);
	ktimec = kvm_csr_read(ktimec);
	ktimer = kvm_csr_read(ktimer);
	ktime = kvm_csr_read(ktime);
	local_irq_restore(irq_flags);

	return !!((ktimec & TACHYUM_xTIMEC_EN_MASK) && (ktime > ktimer));
}

static inline bool tachyum_kvm_can_release_wfi(struct kvm_vcpu *vcpu)
{
#if defined(CONFIG_TACHYUM_TIC)
	u64 result = vtic_vcpu_active_virqs(&vcpu->kvm->arch.vtic, vcpu->vcpu_id) |
		     vipi_has_active_vipis(&vcpu->arch.vipi) |
		     tachyum_kvm_has_active_timer(vcpu);
	return !!result;
#else
	return false;
#endif
}

enum TFAULT_TYPE fault_wfi(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run)
{
	vcpu->arch.in_wfi = true;
	if (tachyum_kvm_can_release_wfi(vcpu))
		return TFAULT_HYPVFIX_PC;
	else
		return TFAULT_HYPVFIX_PC; //TODO: schedule next guest
}

enum TFAULT_TYPE fault_mts_kipicr(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run)
{
	u64 regno = TACHYUM_xISR_FDR_EXTR(trap->hisr);
	u64 value = GUEST_GPR(vcpu, regno);

	if (value & TACHYUM_xIPICR_EN0_MASK)
		vipi_enable_vipi(&vcpu->arch.vipi, 0);
	else
		vipi_disable_vipi(&vcpu->arch.vipi, 0);

	if (value & TACHYUM_xIPICR_EN1_MASK)
		vipi_enable_vipi(&vcpu->arch.vipi, 1);
	else
		vipi_disable_vipi(&vcpu->arch.vipi, 1);

	if (value & TACHYUM_xIPICR_EN2_MASK)
		vipi_enable_vipi(&vcpu->arch.vipi, 2);
	else
		vipi_disable_vipi(&vcpu->arch.vipi, 2);

	if (value & TACHYUM_xIPICR_EN3_MASK)
		vipi_enable_vipi(&vcpu->arch.vipi, 3);
	else
		vipi_disable_vipi(&vcpu->arch.vipi, 3);

	return TFAULT_HYPVFIX_PC;
}

enum TFAULT_TYPE fault_forbidden(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run)
{
	// operation on register is not permitted, need to terminate VM
	pr_err("forbidden insn 0x%llx at 0x%llx", TACHYUM_xISR_SPR_EXTR(trap->hisr), trap->hip);
	return TFAULT_TERMINATE;
}

enum TFAULT_TYPE fault_dummy_mts(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run)
{
	return TFAULT_HYPVFIX_PC;
}

enum TFAULT_TYPE fault_dummy_mfs(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run)
{
	return TFAULT_HYPVFIX_PC;
}


/* Values are taken from, tachyum-spr.h - group, row, collumn */
#define TACHYUM_CSR_ENCODING(group, rn, pl)	(((group) & 0x1F) | (((rn) & 0x7) << 5) | (((pl) & 3) << 8))
#define TACHYUM_CSR_KRESET	TACHYUM_CSR_ENCODING(14, 5, 2)
#define TACHYUM_CSR_KUART0	TACHYUM_CSR_ENCODING(31, 0, 2)
#define TACHYUM_CSR_KUART0P	TACHYUM_CSR_ENCODING(31, 1, 2)
#define TACHYUM_CSR_KUART1	TACHYUM_CSR_ENCODING(31, 2, 2)
#define TACHYUM_CSR_KUART1P	TACHYUM_CSR_ENCODING(31, 3, 2)
#define TACHYUM_CSR_KIRQ	TACHYUM_CSR_ENCODING(15, 0, 2)
#define TACHYUM_CSR_KIEND	TACHYUM_CSR_ENCODING(15, 2, 2)
#define TACHYUM_CSR_KIPICR	TACHYUM_CSR_ENCODING(16, 7, 2)
#define TACHYUM_CSR_KICMCR	TACHYUM_CSR_ENCODING(16, 2, 2)
#define TACHYUM_CSR_KIE0CR	TACHYUM_CSR_ENCODING(16, 5, 2)
#define TACHYUM_CSR_KIE1CR	TACHYUM_CSR_ENCODING(16, 6, 2)
#define TACHYUM_CSR_KMAR	TACHYUM_CSR_ENCODING(12, 4, 2)

// NOTE: Need to review which registers really need to be trapped to hypervisor
static struct tachyum_trapped_spr tachyum_trapped_spr[] = {
/* 00 */	{ TACHYUM_CSR_KRESET, fault_forbidden, fault_mts_kreset },
/* 01 */	{ TACHYUM_CSR_KUART0, fault_mfs_kuart, fault_mts_kuart },
/* 02 */	{ TACHYUM_CSR_KIRQ, fault_mfs_kirq, fault_forbidden },
/* 03 */	{ TACHYUM_CSR_KIEND, fault_forbidden, fault_mts_kiend },
/* 04 */	{ TACHYUM_CSR_KIPICR, fault_forbidden, fault_mts_kipicr },
/* 05 */	{ TACHYUM_CSR_KICMCR, fault_dummy_mfs, fault_dummy_mts },
/* 06 */	{ TACHYUM_CSR_KIE0CR, fault_dummy_mfs, fault_dummy_mts },
/* 07 */	{ TACHYUM_CSR_KIE1CR, fault_dummy_mfs, fault_dummy_mts },
/* 08 */	{ TACHYUM_CSR_KMAR, fault_dummy_mfs, fault_dummy_mts },
};

int tachyum_virt_fault(struct kvm_vcpu *vcpu, struct kvm_cpu_trap *trap, struct kvm_run *run)
{
	u32 i = 0;
	u32 insn = 0;
	int result;
	bool found = false;
	u64 spr_enc = 0;

	switch (TACHYUM_xISR_ORDER_EXTR(trap->hisr)) {
		case TACHYUM_F_VIRT_WFI:
			found = true;
			result = fault_wfi(vcpu, trap, run);
		break;
		case TACHYUM_F_VIRT_IPI:
			found = true;
			result = fault_ipi(vcpu, trap, run);
		break;
	}

	if (!found && TACHYUM_xISR_FDT_EXTR(trap->hisr) == TACHYUM_FDT_SPR) {
		spr_enc = TACHYUM_xISR_SPR_EXTR(trap->hisr);
		for (i = 0; i < ARRAY_SIZE(tachyum_trapped_spr); i++) {
			if (tachyum_trapped_spr[i].spr_enc == spr_enc) {
				found = true;
				if (TACHYUM_xISR_W_MASK & trap->hisr)
					result = tachyum_trapped_spr[i].mts_fn(vcpu, trap, run);
				else
					result = tachyum_trapped_spr[i].mfs_fn(vcpu, trap, run);
				break;
			}
		}
	}

	if (found) {
		if (result & _TFAULT_PC)
			vcpu->arch.guest_context.pc += trap->hisr & TACHYUM_xISR_XIMM_MASK ? 8 : 4;
		if (result == TFAULT_TERMINATE)
			return -1;
		return !!(result & _TFAULT_HYPV);
	}

	tachyum_kvm_trap_me();
	pr_err("V_VIRT: unrecognized insn 0x%x\n", insn);
	return -1;
}

extern void tachyum_do_IRQ(struct pt_regs *regs, u64 isr);
int kvm_tachyum_vcpu_exit_no_preempt(struct kvm_vcpu *vcpu, struct kvm_run *run,
			struct kvm_cpu_trap *trap)
{
	struct pt_regs tmp_pt_regs = {0};

	switch (trap->hisr & 0xFF) {
	case TACHYUM_V_EXTINT:
	case TACHYUM_V_TIMER:
		tmp_pt_regs.kifa = trap->hifa;
		tmp_pt_regs.kcsr = kvm_csr_read(hcsr);
		tmp_pt_regs.kisr = trap->hisr;
		tachyum_do_IRQ(&tmp_pt_regs, trap->hisr);
		break;
	}

	return 0;
}

/*
 * Return > 0 to return to guest, < 0 on error, 0 (and set exit_reason) on
 * proper exit to userspace.
 */
int kvm_tachyum_vcpu_exit(struct kvm_vcpu *vcpu, struct kvm_run *run,
			struct kvm_cpu_trap *trap)
{
	int ret;

	/* Handle guest traps */
	ret = -EFAULT;
	run->exit_reason = KVM_EXIT_UNKNOWN;
	switch (trap->hisr & 0xFF) {

	case TACHYUM_V_RIGHTS:
		ret = tachyum_hyp_page_fault(vcpu, trap, run, false);
		break;

	case TACHYUM_V_PAGE:
		ret = tachyum_hyp_page_fault(vcpu, trap, run, true);
		break;

	case TACHYUM_V_IPI0:
	case TACHYUM_V_IPI1:
	case TACHYUM_V_IPI2:
	case TACHYUM_V_IPI3:
	case TACHYUM_V_EXTINT:
	case TACHYUM_V_TIMER:
		ret = 1;
		break;

	case TACHYUM_V_VIRT:
		ret = tachyum_virt_fault(vcpu, trap, run);
		break;

	default:
		tachyum_kvm_trap_me();
		kvm_err("Unhandled hypervisor trap: 0x%llx", trap->hisr);
		break;
	};

	/* Print details in-case of error */
	if (ret < 0) {
		pr_err("exit error %d : 0x%llx : 0x%llx : 0x%llx\n", ret, trap->hifa, trap->hip, trap->hisr);
		tachyum_kvm_trap_me();
	}

	return ret;
}
