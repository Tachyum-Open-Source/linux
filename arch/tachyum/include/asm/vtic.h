/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef _ASM_TACHYUM_VTIC_H
#define _ASM_TACHYUM_VTIC_H

enum tachyum_kvm_intr_type {
	TACHYUM_VLIC_NONE = 0,
	TACHYUM_VLIC_IRQ,
	TACHYUM_VLIC_VIRQ_START,
	TACHYUM_VLIC_VIRQ_END,
	TACHYUM_VLIC_VIPI,
};

struct kvm_vipi {
	atomic64_t pending;
	u64 enabled;
};

#define VIPI_TYPE_BIT(ipi_type)		(1UL << (ipi_type))

static inline void vipi_enable_vipi(struct kvm_vipi *vipi, u32 ipi_type)
{
	vipi->enabled |= VIPI_TYPE_BIT(ipi_type);
}

static inline void vipi_disable_vipi(struct kvm_vipi *vipi, u32 ipi_type)
{
	vipi->enabled &= ~VIPI_TYPE_BIT(ipi_type);
}

static inline u64 vipi_has_active_vipis(struct kvm_vipi *vipi)
{
	return atomic64_read(&vipi->pending) & vipi->enabled;
}

static inline void vipi_set_pending_vipi(struct kvm_vipi *vipi, u32 ipi_type)
{
	atomic64_or(VIPI_TYPE_BIT(ipi_type), &vipi->pending);
}

static inline void vipi_clr_pending_vipi(struct kvm_vipi *vipi, u32 ipi_type)
{
	atomic64_and(~VIPI_TYPE_BIT(ipi_type), &vipi->pending);
}

static inline void vipi_reset(struct kvm_vipi *vipi)
{
	atomic64_set(&vipi->pending, 0);
}

#define VTIC_VIRQ_RANGE			(64)
#define VTIC_VCPU_RANGE			(64)
#define VTIC_VIRQ_START			(0) /* skip none and spurious */
#define VTIC_VIRQ_END			(VTIC_VIRQ_START + VTIC_VIRQ_RANGE)
#define VTIC_IS_VALID_VIRQ(irq_id)	(((irq_id) >= VTIC_VIRQ_START) && ((irq_id) < VTIC_VIRQ_END))
#define VTIC_VIRQ_IDX(irq_id)		((irq_id) - VTIC_VIRQ_START)
#define VTIC_VIRQ_BIT(irq_id)		(1UL << VTIC_VIRQ_IDX(irq_id))
#define VTIC_VALID_VCPUID(vcpu_id)	(((vcpu_id) >= 0) && ((vcpu_id) < 64))

struct kvm_vtic {
	u64 passthr;
	u64 enabled;
	// u64 pending;
	atomic64_t pending;
	raw_spinlock_t slock;
	u64 virq_vcpu_aff[VTIC_VIRQ_RANGE];
	u64 vcpu_virq_aff[VTIC_VCPU_RANGE];
	u64 virq_count[64];
	u32 virq_ctrlreg[64];
};

int vtic_write(struct kvm_vtic *vtic, phys_addr_t addr, u32 value, u16 gid);
int vtic_read(struct kvm_vtic *vtic, phys_addr_t addr, u32 *value);
void vtic_sync_affinity(struct kvm_vtic *vtic);

bool vtic_vcpu_claim_and_clear_virq(struct kvm_vtic *vtic, u32 vcpu_id, u32 *irq_id);
u64 vtic_vcpu_active_virqs(struct kvm_vtic *vtic, u32 vcpu_id);

static inline void vtic_set_pending_virq(struct kvm_vtic *vtic, u32 irq_id)
{
	if (vtic->enabled & VTIC_VIRQ_BIT(irq_id)) {
		atomic64_or(VTIC_VIRQ_BIT(irq_id), &vtic->pending);
	}
}

static inline void vtic_clr_pending_virq(struct kvm_vtic *vtic, u32 irq_id)
{
	atomic64_and(~VTIC_VIRQ_BIT(irq_id), &vtic->pending);
}

#if defined(CONFIG_TACHYUM_TIC)
static inline u64 vtic_has_vcpu_active_virqs(struct kvm_vtic *vtic, u32 vcpu_id)
{
	return !!vtic_vcpu_active_virqs(vtic, vcpu_id);
}
#else
static inline u64 vtic_has_vcpu_active_virqs(struct kvm_vtic *vtic, u32 vcpu_id)
{
	return 0;
}
#endif

void vtic_init(struct kvm_vtic *vtic);

struct kvm_vlic {
	u64 processing;
};

static inline void vlic_set_processing(struct kvm_vlic *vlic, int type)
{
	vlic->processing = type;
}

static inline u64 vlic_is_processing(struct kvm_vlic *vlic, int type)
{
	return vlic->processing == type;
}

static inline void vlic_reset(struct kvm_vlic *vlic)
{

}

#endif
