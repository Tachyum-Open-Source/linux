// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2021 Tachyum, Inc. */

#define pr_fmt(fmt) "tic: " fmt
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/irq.h>
#include <linux/irqchip.h>
#include <linux/irqdomain.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_irq.h>
#include <linux/platform_device.h>
#include <linux/spinlock.h>
#include <linux/bitfield.h>
#include <linux/cpuhotplug.h>
#include <asm/smp.h>
#include <asm/vtic.h>

#define TIC_CPU_BASE (0x00000)
#define TIC_IRQ_BASE (0x10000)

struct tic_priv {
	/* Mask of logical cpus in the domain */
	struct cpumask mask;
	struct irq_domain *irq_domain;
	phys_addr_t  start;
	phys_addr_t  end;
	void __iomem *iomem;
	void __iomem *irq_base;
	u16 cpus_nr;
};

struct tic_handler {
	u32 tic_cpu;
	struct tic_priv *tic_priv;
};

static DEFINE_PER_CPU(struct tic_handler, tic_handlers);

static inline u64 tic_claim_irq(void)
{
	return csr_read(kirq);
}

/* Handling external interrupts */
static void tic_handle_irq(struct pt_regs *regs)
{
	struct tic_handler *tic_handler = this_cpu_ptr(&tic_handlers);
	u64 hwirq;
	unsigned int irq;

	while ((hwirq = tic_claim_irq())) {
		if (hwirq == TACHYUM_IRQ_SPURIOUS) {
			continue;
		} else {
			irq = irq_find_mapping(tic_handler->tic_priv->irq_domain, hwirq);
			if (unlikely(irq == 0))
				pr_err("can't find mapping for hwirq %llu : %u \n", hwirq, smp_processor_id());
			else
				generic_handle_irq(irq);
		}
	}
}

#define TIC_CTRL_EN             _AC(0x80000000, UL)
#define TIC_CTRL_IRQL           _AC(0x0000FF00, UL)
#define TIC_CTRL_GID            _AC(0x000000FF, UL)
#define TIC_CTRL_TYPE           _AC(0x40000000, UL)
#define TIC_HWCPU_WIDTH         (20)

#define TIC_HWIRQ_WIDTH         (128)
#define TIC_HWIRQ_ENABLE_OFS    (72)
#define TIC_HWIRQ_IRQL_OFS      (72)
#define TIC_HWIRQ_TYPE_OFS      (72)
#define TIC_HWIRQ_AFF_OFS       (0)
#define TIC_CPUS_PER_CELL       (32)
#define TIC_MAX_CPUS            (512)

static inline u32 tic_read_ctrlreg(struct tic_priv *tic_priv, u32 hwirq)
{
	u64 ofs = TIC_HWIRQ_ENABLE_OFS + hwirq * TIC_HWIRQ_WIDTH;
	return readl(tic_priv->irq_base + ofs);
}

static inline void tic_write_ctrlreg(struct tic_priv *tic_priv, u32 hwirq, u32 reg)
{
	u64 ofs = TIC_HWIRQ_ENABLE_OFS + hwirq * TIC_HWIRQ_WIDTH;
	writel(reg, tic_priv->irq_base + ofs);
}

static inline u32 tic_ctrlreg_enable(u32 reg, bool en)
{
	return (reg & ~(TIC_CTRL_EN)) | FIELD_PREP(TIC_CTRL_EN, en);
}

static inline u32 tic_ctrlreg_irql(u32 reg, u8 irql)
{
	return (reg & ~(TIC_CTRL_IRQL)) | FIELD_PREP(TIC_CTRL_IRQL, irql);
}

#if 0
/* Currently unused */
static void tic_hwirq_type(struct tic_priv *tic_priv, u32 hwirq, u8 value)
{
	u64 ofs = TIC_HWIRQ_TYPE_OFS + hwirq * TIC_HWIRQ_WIDTH;
	u32 tmp = readl(tic_priv->irq_base + ofs);
	tmp = (tmp & ~(TIC_CTRL_TYPE)) | FIELD_PREP(TIC_CTRL_TYPE, value);
	writel(tmp, tic_priv->irq_base + ofs);
}
#endif

/* TODO: Preserve hw affinity bit in irqdesc to perfom just single write */
static inline void tic_hwirq_affinity_clear_all(struct tic_priv *tic_priv, u32 hwirq)
{
	u64 ofs = TIC_HWIRQ_AFF_OFS + hwirq * TIC_HWIRQ_WIDTH;
	u8 cell_max = (tic_priv->cpus_nr + TIC_CPUS_PER_CELL - 1) / TIC_CPUS_PER_CELL;
	u8 cell_id;

	/* Clear all possible CPUs cells */
	for (cell_id = 0; cell_id < cell_max; cell_id++) {
		writel(0UL, tic_priv->irq_base + ofs + cell_id * sizeof(u32));
	}
}

static inline void tic_hwirq_affinity(struct tic_priv *tic_priv, u32 hwirq, u32 tic_cpu)
{
	u64 ofs = TIC_HWIRQ_AFF_OFS + hwirq * TIC_HWIRQ_WIDTH;
	u32 cell_id, affinity;
	/* Set single bit in affinity mask for 'tic_cpu' */
	affinity = (1UL << (tic_cpu % TIC_CPUS_PER_CELL));
	cell_id = (tic_cpu / TIC_CPUS_PER_CELL);
	writel(affinity, tic_priv->irq_base + ofs + cell_id * sizeof(u32));
}

static inline void tic_set_cpu_affinity(struct tic_priv *tic_priv, u32 hwirq, u32 cpu)
{
	struct tic_handler *handler = per_cpu_ptr(&tic_handlers, cpu);
	tic_hwirq_affinity_clear_all(tic_priv, hwirq);
	tic_hwirq_affinity(tic_priv, hwirq, handler->tic_cpu);
}

static void tic_irq_eoi(struct irq_data *d)
{
	csr_write(kiend, get_irq_regs()->kisr);
}

static void tic_irq_mask(struct irq_data *d)
{
	u32 ctrl_reg;
	/* Disable IRQ */
	ctrl_reg = tic_read_ctrlreg(d->chip_data, d->hwirq);
	ctrl_reg = tic_ctrlreg_enable(ctrl_reg, false);
	tic_write_ctrlreg(d->chip_data, d->hwirq, ctrl_reg);
	/* Clear all affinity cells to prevent delivery of pending interrupts */
	tic_hwirq_affinity_clear_all(d->chip_data, d->hwirq);
}

static void tic_irq_unmask(struct irq_data *d)
{
	u32 ctrl_reg, cpu;
	struct cpumask act_mask;
	struct tic_priv *tic_priv = irq_data_get_irq_chip_data(d);

	cpumask_and(&act_mask, &tic_priv->mask, cpu_online_mask);
	cpu = cpumask_any_and(irq_data_get_affinity_mask(d), &act_mask);
	/*
	 * No online CPU in this IRQ's affinity ∩ TIC mask.  cpumask_any_and()
	 * returns nr_cpu_ids in that case; using it would index tic_handlers
	 * out of bounds (see tic_set_affinity(), which rejects the same way).
	 * Leave the IRQ masked; it is re-unmasked once a valid CPU is online.
	 */
	if (cpu >= nr_cpu_ids)
		return;
	/* Set IRQ affinity before enabling the IRQ */
	tic_set_cpu_affinity(tic_priv, d->hwirq, cpu);
	/* Enable IRQ and set priority */
	ctrl_reg = tic_read_ctrlreg(d->chip_data, d->hwirq);
	ctrl_reg = tic_ctrlreg_irql(ctrl_reg, TACHYUM_IRQL_DEFAULT);
	ctrl_reg = tic_ctrlreg_enable(ctrl_reg, true);
	tic_write_ctrlreg(d->chip_data, d->hwirq, ctrl_reg);
}

#ifdef CONFIG_SMP
static int tic_set_affinity(struct irq_data *d, const struct cpumask *mask_val, bool force)
{
	u32 cpu;
	struct cpumask act_mask;
	struct tic_priv *tic_priv = irq_data_get_irq_chip_data(d);

	cpumask_and(&act_mask, &tic_priv->mask, mask_val);
	if (force)
		cpu = cpumask_first(&act_mask);
	else
		cpu = cpumask_any_and(&act_mask, cpu_online_mask);
	if (cpu >= nr_cpu_ids)
		return -EINVAL;

	tic_set_cpu_affinity(tic_priv, d->hwirq, cpu);
	irq_data_update_effective_affinity(d, cpumask_of(cpu));

	return IRQ_SET_MASK_OK_DONE;
}
#endif

#if 0
/* Currently unused */
static int tic_irq_set_type(struct irq_data *d, unsigned int flow_type)
{
	switch (flow_type & IRQ_TYPE_SENSE_MASK)
	{
		case IRQ_TYPE_EDGE_FALLING:
		case IRQ_TYPE_EDGE_RISING:	tic_hwirq_type(d->chip_data, d->hwirq, 0); break;
		case IRQ_TYPE_LEVEL_LOW:	tic_hwirq_type(d->chip_data, d->hwirq, 2); break;
		case IRQ_TYPE_LEVEL_HIGH:	tic_hwirq_type(d->chip_data, d->hwirq, 3); break;
		default:
			pr_err("TIC unsupported IRQ type 0x%x \n", flow_type);
	}

	return 0;
}
#endif

/* TODO: additional fields */
static struct irq_chip tic_chip = {
	.name		= "Tachyum TIC",
	.irq_mask	= tic_irq_mask,
	.irq_unmask	= tic_irq_unmask,
	.irq_eoi	= tic_irq_eoi,
#if 0
	.irq_set_type	= tic_irq_set_type,
#endif
#ifdef CONFIG_SMP
	.irq_set_affinity = tic_set_affinity,
#endif
};

static int tic_irqdomain_map(struct irq_domain *d, unsigned int irq, irq_hw_number_t hwirq)
{
	struct tic_priv *tic_priv = d->host_data;
	irq_domain_set_info(d, irq, hwirq, &tic_chip, tic_priv, handle_fasteoi_irq, NULL, NULL);
	irq_set_noprobe(irq);
	irq_set_affinity(irq, &tic_priv->mask);
	return 0;
}

static const struct irq_domain_ops tic_irqdomain_ops = {
	.map		= tic_irqdomain_map,
	.xlate		= irq_domain_xlate_onecell,
};

static int tic_dying_cpu(unsigned int cpu)
{
	return 0;
}

static int tic_starting_cpu(unsigned int cpu)
{
	return 0;
}

static u64 tic_cpuhp_done = 0;

static int __init tic_init(struct device_node *node, struct device_node *parent)
{
	struct tic_handler *handler;
	struct device_node *np;
	int error = -EINVAL;
	u32 cpu_of = 0;
	u32 irqs_per_tic = 0;
	struct tic_priv *tic_priv;
	struct resource res;

	tic_priv = kzalloc(sizeof(struct tic_priv), GFP_KERNEL);
	if (!tic_priv)
		return -ENOMEM;

	/* Ioremap TIC memory range */
	tic_priv->iomem = of_iomap(node, 0);
	tic_priv->irq_base = tic_priv->iomem + TIC_IRQ_BASE;
	if (WARN_ON(!tic_priv->iomem)) {
		error = -EIO;
		goto out_free;
	}

	/* Preserve start, end of physical address */
	if (of_address_to_resource(node, 0, &res)) {
		error = -EIO;
		goto out_free;
	}
	tic_priv->start = res.start;
	tic_priv->end = res.end;

	/* Max number of IRQs implemented in current TIC */
	of_property_read_u32(node, "tachyum,ndev", &irqs_per_tic);
	if (WARN_ON(!irqs_per_tic))
		goto out_iounmap;

	/* Ioremap address space */
	tic_priv->irq_domain = irq_domain_add_linear(node, irqs_per_tic, &tic_irqdomain_ops, tic_priv);
	if (WARN_ON(!tic_priv->irq_domain))
		goto out_iounmap;

	irq_domain_update_bus_token(tic_priv->irq_domain, DOMAIN_BUS_WIRED);

	for (cpu_of = 0; ((np = of_parse_phandle(node, "cpus", cpu_of)) != NULL) && (cpu_of < TIC_MAX_CPUS); cpu_of++) {
		int hwid = tachyum_find_cpu_id_by_phandle(np);
		int cpu_id = hwid < 0 ? -1 : tachyum_cpuid_from_hwid(hwid);

		of_node_put(np);

		/*
		 * tic_handlers is per-cpu and tic_priv->mask is a logical-CPU
		 * cpumask (it is ANDed with cpu_online_mask / affinity masks),
		 * so index them by the Linux logical CPU id, not the device-tree
		 * hardware id.  Skip entries a malformed DT can't resolve.
		 */
		if (cpu_id < 0) {
			pr_warn("TIC: no logical CPU for hwid %d, skipping\n", hwid);
			continue;
		}
		handler = per_cpu_ptr(&tic_handlers, cpu_id);
		handler->tic_priv = tic_priv;
		handler->tic_cpu = cpu_of;
		cpumask_set_cpu(cpu_id, &handler->tic_priv->mask);
	}
	tic_priv->cpus_nr = cpu_of;

	/* No CPU is assigned to TIC */
	if (WARN_ON(!tic_priv->cpus_nr))
		goto out_iounmap;

	/* FDT has more CPUs than address space can handle */
	WARN_ON(tic_priv->cpus_nr >= TIC_MAX_CPUS);

	set_handle_irq(tic_handle_irq);

	if (!tic_cpuhp_done) {
		cpuhp_setup_state(CPUHP_AP_IRQ_TACHYUM_TIC_STARTING, "irqchip/tachyum/tic:starting",
			tic_starting_cpu, tic_dying_cpu);
		tic_cpuhp_done = 1;
	}

	return 0;

out_iounmap:
	if (tic_priv->irq_domain)
		 irq_domain_remove(tic_priv->irq_domain);
	iounmap(tic_priv->iomem);
out_free:
	kfree(tic_priv);
	return error;
}

IRQCHIP_DECLARE(tachyum_tic, "tachyum,tic", tic_init);

#if defined(CONFIG_KVM)

static inline int vtic_is_phirq(struct kvm_vtic *vtic, u32 irq_id)
{
	if (!VTIC_IS_VALID_VIRQ(irq_id))
		return 0;
	return vtic->passthr & VTIC_VIRQ_BIT(irq_id);
}

static inline void vtic_enable_virq(struct kvm_vtic *vtic, u32 irq_id)
{
	vtic->enabled |= VTIC_VIRQ_BIT(irq_id);
}

static inline void vtic_disable_virq(struct kvm_vtic *vtic, u32 irq_id)
{
	vtic->enabled &= ~VTIC_VIRQ_BIT(irq_id);
}

static inline u64 _vtic_vcpu_active_virqs(struct kvm_vtic *vtic, u32 vcpu_id)
{
	return atomic64_read(&vtic->pending) & vtic->enabled & vtic->vcpu_virq_aff[vcpu_id];
}

u64 vtic_vcpu_active_virqs(struct kvm_vtic *vtic, u32 vcpu_id)
{
	u64 active;

	if (!VTIC_VALID_VCPUID(vcpu_id))
		return 0;

	active = _vtic_vcpu_active_virqs(vtic, vcpu_id);

	return active;
}

bool vtic_vcpu_claim_and_clear_virq(struct kvm_vtic *vtic, u32 vcpu_id, u32 *irq_id)
{
	const u64 vcpu_mask = 1UL << vcpu_id;
	s64 irq = 64;
	u64 active;
	bool result = false;

	active = _vtic_vcpu_active_virqs(vtic, vcpu_id);

	while (active) {
		irq = 63 - __builtin_clzll(active);
		active &= ~(1UL << irq);
		if (vtic->virq_vcpu_aff[irq] & vcpu_mask) {
			vtic_clr_pending_virq(vtic, irq + VTIC_VIRQ_START);
			*irq_id = irq + VTIC_VIRQ_START;
			result = true;
			break;
		}
	}

	return result;
}

static inline void vtic_set_vcpu_virq_aff(struct kvm_vtic *vtic, u32 cpu_ofs, u32 cpu_add, u64 irq_mask, u32 value)
{
	/* bit at 'cpu_add' position is set in u32 value */
	if ((value >> (cpu_add & 0x1f)) & 1)
		vtic->vcpu_virq_aff[cpu_ofs + cpu_add] |= irq_mask;
	else
		vtic->vcpu_virq_aff[cpu_ofs + cpu_add] &= ~irq_mask;
}

static void vtic_set_affinity(struct kvm_vtic *vtic, u32 irq_id, u32 cell_id, u32 value)
{
	u64 affinity, irqmask;
	u32 cpu_ofs;
	u32 irqidx = VTIC_VIRQ_IDX(irq_id);

	if (!VTIC_IS_VALID_VIRQ(irq_id))
		return;

	if (cell_id > 1)
		return;

	/* Update IRQ affinity for each CPU */
	irqmask = (1UL << irqidx);
	cpu_ofs = (cell_id << 5);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 0, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 1, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 2, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 3, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 4, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 5, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 6, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 7, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 8, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 9, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 10, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 11, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 12, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 13, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 14, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 15, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 16, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 17, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 18, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 19, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 20, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 21, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 22, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 23, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 24, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 25, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 26, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 27, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 28, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 29, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 30, irqmask, value);
	vtic_set_vcpu_virq_aff(vtic, cpu_ofs, 31, irqmask, value);

	/* Update CPU affinity for IRQ */
	if (!cell_id) {
		affinity = vtic->virq_vcpu_aff[irqidx];
		affinity = (((u64)value)) | (affinity & (0xFFFFFFFFUL << 32));
		vtic->virq_vcpu_aff[irqidx] = affinity;
	} else {
		affinity = vtic->virq_vcpu_aff[irqidx];
		affinity = (((u64)value) << 32) | (affinity & (0xFFFFFFFFUL));
		vtic->virq_vcpu_aff[irqidx] = affinity;
	}
}

void vtic_init(struct kvm_vtic *vtic)
{
	atomic64_set(&vtic->pending, 0);
	raw_spin_lock_init(&vtic->slock);
}

int vtic_mmio_to_tic(phys_addr_t addr, u32 *irq_id, u32 *reg_id, u64 *iomem_ofs)
{
	struct tic_handler *tic_handler = this_cpu_ptr(&tic_handlers);
	struct tic_priv *tic_priv = tic_handler->tic_priv;
	u64 offset;

	if (addr < tic_priv->start || addr > tic_priv->end)
		return -1;

	/* Convert 'address' to offset in TIC instance iomem address space */
	offset = (addr - tic_priv->start);
	*iomem_ofs = offset;

	/* Convert 'address' to register type */
	offset = (offset - (tic_priv->irq_base - tic_priv->iomem));
	*irq_id = offset >> 7;
	*reg_id = offset & 0x7f;

	return 0;
}

int vtic_read(struct kvm_vtic *vtic, phys_addr_t addr, u32 *value)
{
	struct tic_handler *tic_handler = this_cpu_ptr(&tic_handlers);
	struct tic_priv *tic_priv = tic_handler->tic_priv;
	unsigned long irq_flags;
	u32 irq_id, reg_id;
	u64 iomem_ofs;

	if (vtic_mmio_to_tic(addr, &irq_id, &reg_id, &iomem_ofs))
		return -1;

	raw_spin_lock_irqsave(&vtic->slock, irq_flags);

	if (vtic_is_phirq(vtic, irq_id)) {
		*value = readl(tic_priv->iomem + iomem_ofs);
	} else {
		if (reg_id == TIC_HWIRQ_ENABLE_OFS) {
			*value = vtic->virq_ctrlreg[irq_id];
		} else {
			BUG_ON(1);
		}
	}

	raw_spin_unlock_irqrestore(&vtic->slock, irq_flags);

	return 1;
}

int vtic_write(struct kvm_vtic *vtic, phys_addr_t addr, u32 value, u16 gid)
{
	struct tic_handler *tic_handler = this_cpu_ptr(&tic_handlers);
	struct tic_priv *tic_priv = tic_handler->tic_priv;
	unsigned long irq_flags;
	u32 irq_id, reg_id;
	u64 iomem_ofs;

	if (vtic_mmio_to_tic(addr, &irq_id, &reg_id, &iomem_ofs))
		return -1;

	raw_spin_lock_irqsave(&vtic->slock, irq_flags);

	if (vtic_is_phirq(vtic, irq_id)) {
		switch (reg_id) {
			case TIC_HWIRQ_IRQL_OFS:
				/* Inject GID to TIC control register */
				value = (value & ~(0xFF)) | FIELD_PREP(0xFF, gid);
			break;
			case TIC_HWIRQ_AFF_OFS:
				/* Inject current COREID to affinity mask */
				value = (1 << tic_handler->tic_cpu);
			break;
		}
		writel(value, tic_priv->iomem + iomem_ofs);
	} else {
		if (reg_id == TIC_HWIRQ_ENABLE_OFS) {
			vtic->virq_ctrlreg[irq_id] = value;
			if ((value >> 31) & 1)
				vtic_enable_virq(vtic, irq_id);
			else
				vtic_disable_virq(vtic, irq_id);
		} else if ((reg_id >= TIC_HWIRQ_AFF_OFS) && (reg_id <= TIC_HWIRQ_AFF_OFS + 4)) {
				vtic_set_affinity(vtic, irq_id, reg_id - TIC_HWIRQ_AFF_OFS, value);
		} else {
			BUG_ON(1);
		}
	}

	raw_spin_unlock_irqrestore(&vtic->slock, irq_flags);

	return 1;
}

#endif
