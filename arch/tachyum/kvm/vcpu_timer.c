// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2021 Tachyum
 */

#include <linux/errno.h>
#include <linux/err.h>
#include <linux/kvm_host.h>
#include <linux/uaccess.h>
#include <asm/csr.h>
#include <asm/delay.h>
#include <asm/kvm_vcpu_timer.h>


int kvm_tachyum_vcpu_timer_init(struct kvm_vcpu *vcpu)
{
	struct kvm_vcpu_timer *t = &vcpu->arch.timer;

	if (t->init_done)
		return -EINVAL;

	hrtimer_init(&t->hrt, CLOCK_MONOTONIC, HRTIMER_MODE_REL);
	//t->hrt.function = kvm_riscv_vcpu_hrtimer_expired;
	t->init_done = true;
	t->next_set = false;

	return 0;
}


int kvm_tachyum_vcpu_timer_reset(struct kvm_vcpu *vcpu)
{
	struct kvm_vcpu_timer *t = &vcpu->arch.timer;
	if (!t->init_done || !t->next_set)
		return -EINVAL;

	hrtimer_cancel(&t->hrt);
	t->next_set = false;
	return 0;
}

/*void kvm_riscv_vcpu_timer_restore(struct kvm_vcpu *vcpu)
{
	struct kvm_guest_timer *gt = &vcpu->kvm->arch.timer;
	csr_write(CSR_HTIMEDELTA, gt->time_delta);
}*/

int kvm_tachyum_guest_timer_init(struct kvm *kvm)
{
	//struct kvm_guest_timer *gt = &kvm->arch.timer;
	//riscv_cs_get_mult_shift(&gt->nsec_mult, &gt->nsec_shift);
	//gt->time_delta = -get_cycles64();

	return 0;
}
