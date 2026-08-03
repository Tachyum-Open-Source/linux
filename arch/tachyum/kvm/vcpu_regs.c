// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2021 Tachyum
 */

#include <linux/errno.h>
#include <linux/err.h>
#include <linux/kvm_host.h>
#include <linux/uaccess.h>


int kvm_tachyum_vcpu_get_reg(struct kvm_vcpu *vcpu,
		const struct kvm_one_reg *reg)
{
	struct kvm_cpu_guest_context *cntx = &vcpu->arch.guest_context;
	unsigned long __user *uaddr =
			(unsigned long __user *)(unsigned long)reg->addr;
	unsigned long reg_value;
	unsigned reg_num = reg->id;

	if (reg_num >= sizeof(struct kvm_tachyum_core) / sizeof(unsigned long))
		return -EINVAL;

	if (reg_num >= KVM_REG_TACHYUM_CORE_REG(regs[0]) &&
		 reg_num <= KVM_REG_TACHYUM_CORE_REG(regs[31])) {
		reg_value = cntx->regs[reg_num];
		kvm_debug("kvm_tachyum_vcpu_get_reg: get reg %d to 0x%lx\n", reg_num, reg_value);
	} else if (reg_num == KVM_REG_TACHYUM_CORE_REG(pc)) {
		reg_value = cntx->pc;
		kvm_debug("kvm_tachyum_vcpu_get_reg: get PC 0x%lx\n", reg_value);
	} else if (reg_num == KVM_REG_TACHYUM_CORE_REG(rsp)) {
		reg_value = cntx->pc;
		kvm_debug("kvm_tachyum_vcpu_get_reg: get RSP 0x%lx\n", reg_value);
	} else return -EINVAL;

	if (copy_to_user(uaddr, &reg_value, sizeof(reg_value)))
		return -EFAULT;

	return 0;
}


int kvm_tachyum_vcpu_set_reg(struct kvm_vcpu *vcpu,
		const struct kvm_one_reg *reg)
{
	struct kvm_cpu_guest_context *cntx = &vcpu->arch.guest_context;
	unsigned long __user *uaddr =
			(unsigned long __user *)(unsigned long)reg->addr;
	unsigned long reg_value;
	unsigned reg_num = reg->id;

	if (reg_num >= sizeof(struct kvm_tachyum_core) / sizeof(unsigned long))
		return -EINVAL;

	if (copy_from_user(&reg_value, uaddr, sizeof(reg_value)))
		return -EFAULT;

	if (reg_num >= KVM_REG_TACHYUM_CORE_REG(regs[0]) &&
	    reg_num <= KVM_REG_TACHYUM_CORE_REG(regs[31])) {
		kvm_debug("kvm_tachyum_vcpu_set_reg: set reg %d to 0x%lx\n", reg_num, reg_value);
		cntx->regs[reg_num] = reg_value;
	} else if (reg_num == KVM_REG_TACHYUM_CORE_REG(pc)) {
		kvm_debug("kvm_tachyum_vcpu_set_reg: set PC to 0x%lx\n", reg_value);
		cntx->pc = reg_value;
	} else if (reg_num == KVM_REG_TACHYUM_CORE_REG(rsp)) {
		kvm_debug("kvm_tachyum_vcpu_set_reg: set RSP to 0x%lx\n", reg_value);
		cntx->rsp = reg_value;
	} else return -EINVAL;

	return 0;
}
