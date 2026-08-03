/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2021 Tachyum
 *
 */

#ifndef __KVM_VCPU_TACHYUM_TIMER_H
#define __KVM_VCPU_TACHYUM_TIMER_H

#include <linux/hrtimer.h>

struct kvm_vcpu_timer {
	/* Flag for whether init is done */
	bool init_done;
	/* Flag for whether timer event is configured */
	bool next_set;
	/* Next timer event cycles */
	u64 next_cycles;
	/* Underlying hrtimer instance */
	struct hrtimer hrt;
};


int kvm_tachyum_vcpu_timer_init(struct kvm_vcpu *vcpu);

int kvm_tachyum_vcpu_timer_reset(struct kvm_vcpu *vcpu);

int kvm_tachyum_guest_timer_init(struct kvm *kvm);

#endif
