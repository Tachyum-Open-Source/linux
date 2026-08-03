// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2021 Tachyum
 *
 */

#include <linux/errno.h>
#include <linux/err.h>
#include <linux/module.h>
#include <linux/kvm_host.h>
#include <asm/csr.h>

long kvm_arch_dev_ioctl(struct file *filp,
			unsigned int ioctl, unsigned long arg)
{
	return -EINVAL;
}

int kvm_arch_check_processor_compat(void *opaque)
{
	return 0;
}

int kvm_arch_hardware_setup(void *opaque)
{
	return 0;
}

int kvm_arch_hardware_enable(void)
{
	return 0;
}

void kvm_arch_hardware_disable(void)
{
}

bool kvm_arch_has_irq_bypass(void)
{
	return false;
}

int kvm_arch_init(void *opaque)
{
	/* TODO
	if (!is_kernel_in_hyp_mode()) {
		kvm_pr_unimpl("CPU is not in hypervisor mode, not initializing\n");
		return -ENODEV;
	}
	*/

	kvm_info("hypervisor extension initialized\n");

	return 0;
}

void kvm_arch_exit(void)
{
}

static int tachyum_kvm_init(void)
{
	return kvm_init(sizeof(struct kvm_vcpu), 0, THIS_MODULE);
}

module_init(tachyum_kvm_init);
