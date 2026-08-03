// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2021 Tachyum
 *
 */

#include <linux/errno.h>
#include <linux/err.h>
#include <linux/module.h>
#include <linux/uaccess.h>
#include <linux/kvm_host.h>

static atomic64_t tachyum_last_gid = ATOMIC64_INIT(1);

/* NOTE: HGID.GID does not match with TIC.GID */
/* TODO: need proper allocator */
static inline u64 tachyum_alloc_gid(void)
{
	u64 gid = 0;

	do {
		gid = atomic64_fetch_add(1, &tachyum_last_gid) & (TACHYUM_HGID_GID_MASK >> TACHYUM_HGID_GID_SHIFT);
	} while (gid == 0);

	return gid;
}

int kvm_arch_init_vm(struct kvm *kvm, unsigned long type)
{
	int result;

	kvm->arch.gid = tachyum_alloc_gid();
	result = kvm_tachyum_stage2_alloc_pgd(kvm);

#if defined(CONFIG_TACHYUM_TIC)
	vtic_init(&kvm->arch.vtic);
#endif

	return result;
}

void kvm_arch_destroy_vm(struct kvm *kvm)
{
	kvm_destroy_vcpus(kvm);

	/*
	 * No VCPU can enter the guest any more, so the stage-2 tree can go:
	 * this releases the host page reference every mapping owns and frees
	 * the table pages together with the PGD itself.
	 */
	kvm_tachyum_stage2_free_pgd(kvm);
}

int kvm_vm_ioctl_check_extension(struct kvm *kvm, long ext)
{
	int r;

	switch (ext) {
	case KVM_CAP_IOEVENTFD:
		// pr_err("YY: KVM_CAP_IOEVENTFD\n");
		r = 1;
		break;
	case KVM_CAP_DEVICE_CTRL:
		// pr_err("YY: KVM_CAP_DEVICE_CTRL\n");
		r = 1;
		break;
	case KVM_CAP_USER_MEMORY:
		// pr_err("YY: KVM_CAP_USER_MEMORY\n");
		r = 1;
		break;
	case KVM_CAP_SYNC_MMU:
		// pr_err("YY: KVM_CAP_SYNC_MMU\n");
		r = 1;
		break;
	case KVM_CAP_DESTROY_MEMORY_REGION_WORKS:
		// pr_err("YY: KVM_CAP_DESTROY_MEMORY_REGION_WORKS\n");
		r = 1;
		break;
	case KVM_CAP_ONE_REG:
		// pr_err("YY: KVM_CAP_ONE_REG\n");
		r = 1;
		break;
	case KVM_CAP_READONLY_MEM:
		// pr_err("YY: KVM_CAP_READONLY_MEM\n");
		r = 1;
		break;
	case KVM_CAP_MP_STATE:
		// pr_err("YY: KVM_CAP_MP_STATE\n");
		r = 1;
		break;
	case KVM_CAP_IMMEDIATE_EXIT:
		// pr_err("YY: KVM_CAP_IMMEDIATE_EXIT\n");
		r = 1;
		break;
	case KVM_CAP_NR_VCPUS:
		// pr_err("YY: KVM_CAP_NR_VCPUS\n");
		r = num_online_cpus();
		break;
	case KVM_CAP_MAX_VCPUS:
		// pr_err("YY: KVM_CAP_MAX_VCPUS\n");
		r = KVM_MAX_VCPUS;
		break;
	case KVM_CAP_NR_MEMSLOTS:
		// pr_err("YY: KVM_CAP_NR_MEMSLOTS\n");
		r = KVM_USER_MEM_SLOTS;
		break;
	default:
		r = 0;
		break;
	}

	return r;
}

int kvm_arch_vm_ioctl(struct file *filp,
		       unsigned int ioctl, unsigned long arg)
{
	return -EINVAL;
}
