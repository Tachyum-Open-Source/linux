// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2021 Tachyum
 *
 */

#include <linux/bitops.h>
#include <linux/errno.h>
#include <linux/err.h>
#include <linux/kdebug.h>
#include <linux/module.h>
#include <linux/percpu.h>
#include <linux/uaccess.h>
#include <linux/vmalloc.h>
#include <linux/sched/signal.h>
#include <linux/fs.h>
#include <linux/kvm_host.h>
#include <asm/csr.h>
#include <linux/io.h>

u64 g_irq_plus_count[64] = {0};
u64 g_irq_minus_count[64] = {0};

int kvm_vm_ioctl_irq_line(struct kvm *kvm, struct kvm_irq_level *irq_level,
			  bool line_status)
{
	if (atomic_read(&kvm->online_vcpus)) {
		if (irq_level->irq) {
			g_irq_plus_count[irq_level->irq]++;
			vtic_set_pending_virq(&kvm->arch.vtic, irq_level->irq);
		} else {
			g_irq_minus_count[irq_level->irq]++;
		}
	}

	return 0;
}

int kvm_arch_vcpu_precreate(struct kvm *kvm, unsigned int id)
{
	return 0;
}

int fix_guest_memory(struct kvm_vcpu *vcpu, u64 fault_addr);

int kvm_arch_vcpu_create(struct kvm_vcpu *vcpu)
{
	/* Mark this VCPU never ran */
	vcpu->arch.ran_atleast_once = false;

	/* Setup VCPU timer */
	kvm_tachyum_vcpu_timer_init(vcpu);

	/* Reset VCPU */
	kvm_tachyum_reset_vcpu(vcpu);

	return 0;
}

void kvm_arch_vcpu_postcreate(struct kvm_vcpu *vcpu)
{
}

void kvm_arch_vcpu_destroy(struct kvm_vcpu *vcpu)
{
	//TODO: cleanup 2.nd stage MMU
}

extern bool tachyum_kvm_has_active_timer(struct kvm_vcpu *vcpu);
int kvm_cpu_has_pending_timer(struct kvm_vcpu *vcpu)
{
	return tachyum_kvm_has_active_timer(vcpu);
}

void kvm_arch_vcpu_blocking(struct kvm_vcpu *vcpu)
{
}

void kvm_arch_vcpu_unblocking(struct kvm_vcpu *vcpu)
{
}

int kvm_arch_vcpu_runnable(struct kvm_vcpu *vcpu)
{
	return !vcpu->arch.power_off && !vcpu->arch.pause;
}

int kvm_arch_vcpu_should_kick(struct kvm_vcpu *vcpu)
{
	return kvm_vcpu_exiting_guest_mode(vcpu) == IN_GUEST_MODE;
}

bool kvm_arch_vcpu_in_kernel(struct kvm_vcpu *vcpu)
{
	return TACHYUM_xCSR_CPL_EXTR(vcpu->arch.guest_csr.csr) == TACHYUM_KERN_LVL;
}

vm_fault_t kvm_arch_vcpu_fault(struct kvm_vcpu *vcpu, struct vm_fault *vmf)
{
	return VM_FAULT_SIGBUS;
}

long kvm_arch_vcpu_async_ioctl(struct file *filp,
			       unsigned int ioctl, unsigned long arg)
{
	//void __user *argp = (void __user *)arg;

	return -ENOIOCTLCMD;
}

long kvm_arch_vcpu_ioctl(struct file *filp,
			 unsigned int ioctl, unsigned long arg)
{
	struct kvm_vcpu *vcpu = filp->private_data;
	void __user *argp = (void __user *)arg;
	long r = -EINVAL;

	switch (ioctl) {
	case KVM_SET_ONE_REG:
	case KVM_GET_ONE_REG: {
		struct kvm_one_reg reg;
		r = -EFAULT;
		if (copy_from_user(&reg, argp, sizeof(reg)))
			break;

		if (ioctl == KVM_SET_ONE_REG) {
			kvm_debug("KVM_SET_ONE_REG: %llu", reg.id);
			r = kvm_tachyum_vcpu_set_reg(vcpu, &reg);
		}
		else {
			kvm_debug("KVM_GET_ONE_REG: %llu", reg.id);
			r = kvm_tachyum_vcpu_get_reg(vcpu, &reg);
		}
		break;
	}
	default:
		break;
	}

	return r;
}

int kvm_arch_vcpu_ioctl_get_sregs(struct kvm_vcpu *vcpu,
				  struct kvm_sregs *sregs)
{
	return -EINVAL;
}

int kvm_arch_vcpu_ioctl_set_sregs(struct kvm_vcpu *vcpu,
				  struct kvm_sregs *sregs)
{
	return -EINVAL;
}

int kvm_arch_vcpu_ioctl_get_fpu(struct kvm_vcpu *vcpu, struct kvm_fpu *fpu)
{
	return -EINVAL;
}

int kvm_arch_vcpu_ioctl_set_fpu(struct kvm_vcpu *vcpu, struct kvm_fpu *fpu)
{
	return -EINVAL;
}

int kvm_arch_vcpu_ioctl_translate(struct kvm_vcpu *vcpu,
				  struct kvm_translation *tr)
{
	return -EINVAL;
}

int kvm_arch_vcpu_ioctl_get_regs(struct kvm_vcpu *vcpu, struct kvm_regs *regs)
{
	return -EINVAL;
}

int kvm_arch_vcpu_ioctl_set_regs(struct kvm_vcpu *vcpu, struct kvm_regs *regs)
{
	return -EINVAL;
}


int kvm_arch_vcpu_ioctl_get_mpstate(struct kvm_vcpu *vcpu,
				    struct kvm_mp_state *mp_state)
{
	if (vcpu->arch.power_off)
		mp_state->mp_state = KVM_MP_STATE_STOPPED;
	else
		mp_state->mp_state = KVM_MP_STATE_RUNNABLE;

	return 0;
}

int kvm_arch_vcpu_ioctl_set_mpstate(struct kvm_vcpu *vcpu,
				    struct kvm_mp_state *mp_state)
{
	int ret = 0;

	switch (mp_state->mp_state) {
	case KVM_MP_STATE_RUNNABLE:
		vcpu->arch.power_off = false;
		break;
	case KVM_MP_STATE_STOPPED:
		break;
	default:
		ret = -EINVAL;
	}

	return ret;
}

int kvm_arch_vcpu_ioctl_set_guest_debug(struct kvm_vcpu *vcpu,
					struct kvm_guest_debug *dbg)
{
	return -EINVAL;
}

extern uint64_t virt_tachyum_ivt[];

extern void tic_virt_sync_affinity(struct kvm_vtic *vtic);

extern void __kvm_arch_vcpu_load(struct kvm_vcpu_arch*);
extern void __kvm_arch_vcpu_put(struct kvm_vcpu_arch*);

void kvm_arch_vcpu_load(struct kvm_vcpu *vcpu, int cpu)
{
	struct kvm_vcpu_csr *guest_csr = &vcpu->arch.guest_csr;
	struct kvm_vcpu_csr *host_csr = &vcpu->arch.host_csr;
	u64 tmpx, htime_tmp;

	kvm_debug("kvm_arch_vcpu_load: %d", cpu);

	/* store host regs */
	host_csr->ktp = kvm_csr_read(ktp);
	host_csr->ktmp0 = kvm_csr_read(ktmp0);
	host_csr->kcsr = kvm_csr_read(kcsr);
	host_csr->kdcsr = kvm_csr_read(kdcsr);
	host_csr->kxcsr = kvm_csr_read(kxcsr);
	host_csr->kxdcsr = kvm_csr_read(kxdcsr);
	host_csr->kip = kvm_csr_read(kip);
	host_csr->kifa = kvm_csr_read(kifa);
	host_csr->kisr = kvm_csr_read(kisr);
	host_csr->kivt = kvm_csr_read(kivt);
	host_csr->kirqp0 = kvm_csr_read(kirqp0);
	host_csr->kirqp1 = kvm_csr_read(kirqp1);
	host_csr->kirqp2 = kvm_csr_read(kirqp2);
	host_csr->kirqp3 = kvm_csr_read(kirqp3);
	host_csr->ktimec = kvm_csr_read(ktimec);
	host_csr->ktimeofs = kvm_csr_read(ktimeofs);
	host_csr->htimeofs = kvm_csr_read(htimeofs);
	host_csr->kmmu = kvm_csr_read(kmmu);
	host_csr->kummu = kvm_csr_read(kummu);
	host_csr->kgcr = kvm_csr_read(kgcr);
	host_csr->ktimer = kvm_csr_read(ktimer);
	host_csr->kirqlm = kvm_csr_read(kirqlm);
	host_csr->kirql = kvm_csr_read(kirql);

	/* compensate time spend in hypervisor */
	htime_tmp = guest_csr->htime;
	guest_csr->htime = kvm_csr_read(htime);
	guest_csr->htimeofs = guest_csr->htimeofs - (guest_csr->htime - htime_tmp);

	/* load guest regs */
	kvm_csr_write(htimeofs, guest_csr->htimeofs);
	kvm_csr_write(ktp, guest_csr->ktp);
	kvm_csr_write(ktmp0, guest_csr->ktmp0);
	kvm_csr_write(kcsr, guest_csr->kcsr);
	kvm_csr_write(kdcsr, guest_csr->kdcsr);
	kvm_csr_write(kxcsr, guest_csr->kxcsr);
	kvm_csr_write(kxdcsr, guest_csr->kxdcsr);
	kvm_csr_write(kip, guest_csr->kip);
	kvm_csr_write(kifa, guest_csr->kifa);
	kvm_csr_write(kisr, guest_csr->kisr);
	kvm_csr_write(kivt, guest_csr->kivt);
	kvm_csr_write(kirqp0, guest_csr->kirqp0);
	kvm_csr_write(kirqp1, guest_csr->kirqp1);
	kvm_csr_write(kirqp2, guest_csr->kirqp2);
	kvm_csr_write(kirqp3, guest_csr->kirqp3);
	kvm_csr_write(ktimec, guest_csr->ktimec);
	kvm_csr_write(ktimeofs, guest_csr->ktimeofs);
	kvm_csr_write(kmmu, guest_csr->kmmu);
	kvm_csr_write(kummu, guest_csr->kummu);
	kvm_csr_write(kgcr, guest_csr->kgcr);
	kvm_csr_write(ktimer, guest_csr->ktimer);
	kvm_csr_write(kirqlm, guest_csr->kirqlm);
	kvm_csr_write(kirql, guest_csr->kirql);
	kvm_csr_write(kcore, TACHYUM_xCORE_VCORE_DEPS(vcpu->vcpu_id));

	__kvm_arch_vcpu_load(&vcpu->arch);

	// TODO: mmu configuration is now part of xGCR register,
	// but there is no HKGCR reg, use HGCR for now
	// tmpx = HKMMU_MODE_SETTINGS;
	tmpx = FIELD_PREP(xMMU_PA, PFN_DOWN(vcpu->kvm->arch.pgd_phys)) | (xMMU_MMU_SETTINGS);

	kvm_csr_write(hkmmu, tmpx);
	kvm_csr_write(hkivt, virt_tachyum_ivt);

	vcpu->cpu = cpu;
}


void kvm_arch_vcpu_put(struct kvm_vcpu *vcpu)
{
	struct kvm_vcpu_csr *guest_csr = &vcpu->arch.guest_csr;
	struct kvm_vcpu_csr *host_csr = &vcpu->arch.host_csr;

	kvm_debug("kvm_arch_vcpu_put");
	vcpu->cpu = -1;

	/* guest regs */
	guest_csr->ktp = kvm_csr_read(ktp);
	guest_csr->ktmp0 = kvm_csr_read(ktmp0);
	guest_csr->kcsr = kvm_csr_read(kcsr);
	guest_csr->kdcsr = kvm_csr_read(kdcsr);
	guest_csr->kxcsr = kvm_csr_read(kxcsr);
	guest_csr->kxdcsr = kvm_csr_read(kxdcsr);
	guest_csr->kip = kvm_csr_read(kip);
	guest_csr->kifa = kvm_csr_read(kifa);
	guest_csr->kisr = kvm_csr_read(kisr);
	guest_csr->kivt = kvm_csr_read(kivt);
	guest_csr->kirqp0 = kvm_csr_read(kirqp0);
	guest_csr->kirqp1 = kvm_csr_read(kirqp1);
	guest_csr->kirqp2 = kvm_csr_read(kirqp2);
	guest_csr->kirqp3 = kvm_csr_read(kirqp3);
	guest_csr->ktimec = kvm_csr_read(ktimec);
	guest_csr->ktimeofs = kvm_csr_read(ktimeofs);
	guest_csr->kmmu = kvm_csr_read(kmmu);
	guest_csr->kummu = kvm_csr_read(kummu);
	guest_csr->kgcr = kvm_csr_read(kgcr);
	guest_csr->ktimer = kvm_csr_read(ktimer);
	guest_csr->kirqlm = kvm_csr_read(kirqlm);
	guest_csr->kirql = kvm_csr_read(kirql);

	/* compensating time */
	guest_csr->htimeofs = kvm_csr_read(htimeofs);
	guest_csr->htime = kvm_csr_read(htime);

	/* host regs */
	kvm_csr_write(ktp, host_csr->ktp);
	kvm_csr_write(ktmp0, host_csr->ktmp0);
	kvm_csr_write(kcsr, host_csr->kcsr);
	kvm_csr_write(kdcsr, host_csr->kdcsr);
	kvm_csr_write(kxcsr, host_csr->kxcsr);
	kvm_csr_write(kxdcsr, host_csr->kxdcsr);
	kvm_csr_write(kip, host_csr->kip);
	kvm_csr_write(kifa, host_csr->kifa);
	kvm_csr_write(kisr, host_csr->kisr);
	kvm_csr_write(kivt, host_csr->kivt);
	kvm_csr_write(kirqp0, host_csr->kirqp0);
	kvm_csr_write(kirqp1, host_csr->kirqp1);
	kvm_csr_write(kirqp2, host_csr->kirqp2);
	kvm_csr_write(kirqp3, host_csr->kirqp3);
	kvm_csr_write(ktimec, host_csr->ktimec);
	kvm_csr_write(ktimeofs, host_csr->ktimeofs);
	kvm_csr_write(htimeofs, host_csr->htimeofs);
	kvm_csr_write(kmmu, host_csr->kmmu);
	kvm_csr_write(kummu, host_csr->kummu);
	kvm_csr_write(kgcr, host_csr->kgcr);
	kvm_csr_write(ktimer, host_csr->ktimer);
	kvm_csr_write(kirqlm, host_csr->kirqlm);
	kvm_csr_write(kirql, host_csr->kirql);

	// debugging purpose
	kvm_csr_write(hkmmu, 0xdeadbeef000UL);
	kvm_csr_write(kmmu, 0xdeadbeef000UL);
	kvm_csr_write(kummu, 0xdeadbeef000UL);

	__kvm_arch_vcpu_put(&vcpu->arch);
}

void tachyum_virtual_exception(struct kvm_vcpu *vcpu, u8 vector)
{
	u64 kgcr, vector_handler = kvm_csr_read(kivt);
	u64 ktp;
	kgcr = kvm_csr_read(kgcr);
	ktp = kvm_csr_read(ktp);

	if (kgcr & TACHYUM_xGCR_IVT_MASK)
		vector_handler += vector << 11;

	vcpu->arch.guest_csr.kip = vcpu->arch.guest_context.pc;
	vcpu->arch.guest_csr.kifa = vcpu->arch.guest_csr.kip;
	vcpu->arch.guest_csr.kcsr = vcpu->arch.guest_csr.csr;
	vcpu->arch.guest_csr.csr = vcpu->arch.guest_csr.kdcsr;
	vcpu->arch.guest_csr.kisr = TACHYUM_xISR_VECTOR_DEPS(vector);
	vcpu->arch.guest_context.pc = vector_handler;

	kvm_csr_write(kip, vcpu->arch.guest_csr.kip);
	kvm_csr_write(kifa, vcpu->arch.guest_csr.kifa);
	kvm_csr_write(kcsr, vcpu->arch.guest_csr.kcsr);
	kvm_csr_write(kisr, vcpu->arch.guest_csr.kisr);
}

int tachyum_virtuals(struct kvm_vcpu *vcpu)
{
	/* Guest context is uninterrable, cannot emulate virtual irq */
	bool in_wfi = vcpu->arch.in_wfi;
	vcpu->arch.in_wfi = false;

	if ((TACHYUM_xCSR_CPL_EXTR(vcpu->arch.guest_csr.csr) != TACHYUM_USER_LVL) &&
		!(vcpu->arch.guest_csr.csr & TACHYUM_xCSR_IE_MASK) && !in_wfi)
		return 0;

	/* Process virtuals only when CPU is at idle level */
	if (vcpu->arch.guest_csr.kirql != 0xFF)
		return 0;

	if (vlic_is_processing(&vcpu->arch.vlic, TACHYUM_VLIC_NONE)) {
		if (vipi_has_active_vipis(&vcpu->arch.vipi)) {
			vlic_set_processing(&vcpu->arch.vlic, TACHYUM_VLIC_VIPI);
			vipi_clr_pending_vipi(&vcpu->arch.vipi, 0);
			tachyum_virtual_exception(vcpu, TACHYUM_V_IPI0);
		} else if (vtic_has_vcpu_active_virqs(&vcpu->kvm->arch.vtic, vcpu->vcpu_id)) {
			vlic_set_processing(&vcpu->arch.vlic, TACHYUM_VLIC_VIRQ_START);
			tachyum_virtual_exception(vcpu, TACHYUM_V_EXTINT);
		}
	}

	return 0;
}

void kvm_tachyum_enter_guest(struct kvm_vcpu *vcpu);
void kvm_tachyum_enter_guest(struct kvm_vcpu *vcpu)
{
	struct kvm_vcpu_csr *guest_csr = &vcpu->arch.guest_csr;
	struct kvm_vcpu_csr *host_csr = &vcpu->arch.host_csr;

	/* Set VM ID*/
	kvm_csr_write(hgid, TACHYUM_HGID_GID_DEPS(vcpu->kvm->arch.gid));

	/* Set assid */
	host_csr->kasid = kvm_csr_read(kasid);
	kvm_csr_write(kasid, guest_csr->kasid);

	/* Disable redirection, enable virtualization */
	csr_write(hsvr, ~(TACHYUM_xSVR_KHR_MASK) & csr_read(hsvr));

	/* switch to guest */
	kvm_tachyum_switch_to(&vcpu->arch);

	/* Enable redirection, disable virtualization */
	csr_write(hsvr, TACHYUM_xSVR_KHR_MASK | csr_read(hsvr));

	/* Restore assid */
	guest_csr->kasid = kvm_csr_read(kasid);
	kvm_csr_write(kasid, host_csr->kasid);

	/* Clear VM ID*/
	kvm_csr_write(hgid, 0);
}

/**
 * kvm_arch_vcpu_ioctl_run - the main VCPU run function to execute guest code
 * @vcpu:	The VCPU pointer
 *
 * This function is called through the VCPU_RUN ioctl called from user space. It
 * will execute VM code in a loop until the time slice for the process is used
 * or some emulation is needed from user space in which case the function will
 * return with return value 0 and with the kvm_run structure filled in with the
 * required data for the requested emulation.
 */
int kvm_arch_vcpu_ioctl_run(struct kvm_vcpu *vcpu)
{
	int ret;
	struct kvm_cpu_trap trap;
	struct kvm_run *run = vcpu->run;
	kvm_debug("kvm_arch_vcpu_ioctl_run");

	/* Mark this VCPU ran at least once */
	vcpu->arch.ran_atleast_once = true;

	vcpu->arch.srcu_idx = srcu_read_lock(&vcpu->kvm->srcu);

	/* Process MMIO value returned from user-space */
	if (run->exit_reason == KVM_EXIT_MMIO || run->exit_reason == KVM_EXIT_TACHYUM_CSR) {
		ret = kvm_tachyum_vcpu_uspace_return(vcpu, vcpu->run);
		if (ret) {
			srcu_read_unlock(&vcpu->kvm->srcu, vcpu->arch.srcu_idx);
			return ret;
		}
	}

	if (run->immediate_exit__unsafe) {
		srcu_read_unlock(&vcpu->kvm->srcu, vcpu->arch.srcu_idx);
		return -EINTR;
	}

	vcpu_load(vcpu);
	kvm_sigset_activate(vcpu);

	ret = 1;
	run->exit_reason = KVM_EXIT_UNKNOWN;
	while (ret > 0) {
		/* Check conditions before entering the guest */
		cond_resched();

		kvm_tachyum_check_vcpu_requests(vcpu);

		/*
		 * Preparing the interrupts to be injected.
		 * Must be done in a non-preemptible context.
		 */
		preempt_disable();
		local_irq_disable();

		/*
		 * Exit if we have a signal pending so that we can deliver
		 * the signal to user space.
		 */
		if (signal_pending(current)) {
			ret = -EINTR;
			run->exit_reason = KVM_EXIT_INTR;
		}

		/*
		 * Ensure we set mode to IN_GUEST_MODE after we disable
		 * interrupts and before the final VCPU requests check.
		 * See the comment in kvm_vcpu_exiting_guest_mode() and
		 * Documentation/virtual/kvm/vcpu-requests.rst
		 */
		smp_store_mb(vcpu->mode, IN_GUEST_MODE);

		srcu_read_unlock(&vcpu->kvm->srcu, vcpu->arch.srcu_idx);
		smp_mb__after_srcu_read_unlock();

		/* We might have got VCPU interrupts updated asynchronously
		   so update it in HW. */
		kvm_tachyum_vcpu_flush_interrupts(vcpu);

		if (ret <= 0 ||
		    kvm_request_pending(vcpu)) {
			vcpu->mode = OUTSIDE_GUEST_MODE;
			local_irq_enable();
			preempt_enable();
			vcpu->arch.srcu_idx = srcu_read_lock(&vcpu->kvm->srcu);
			continue;
		}

		/* Enter the guest */
		guest_enter_irqoff();

		kvm_debug("kvm_tachyum_switch_to");

		tachyum_virtuals(vcpu);

		kvm_tachyum_enter_guest(vcpu);

		vcpu->mode = OUTSIDE_GUEST_MODE;
		vcpu->stat.exits++;

		trap.hisr = kvm_csr_read(hisr);
		trap.hifa = kvm_csr_read(hifa);
		trap.hip = kvm_csr_read(hip);
		trap.hcsr = kvm_csr_read(hcsr); //debug purpose

		/* Action while interrupts are disabled */
		ret = kvm_tachyum_vcpu_exit_no_preempt(vcpu, run, &trap);

		/* Syncup interrupts state with HW */
		kvm_tachyum_vcpu_sync_interrupts(vcpu);

		/*
		 * We may have taken a host interrupt in HYP mode (i.e.
		 * while executing the guest). This interrupt is still
		 * pending, as we haven't serviced it yet!
		 *
		 * We're now back in KRNL mode with interrupts disabled
		 * so enabling the interrupts now will have the effect
		 * of taking the interrupt again, in KRNL mode this time.
		 */
		local_irq_enable();

		/*
		 * We do local_irq_enable() before calling guest_exit() so
		 * that if a timer interrupt hits while running the guest
		 * we account that tick as being spent in the guest. We
		 * enable preemption after calling guest_exit() so that if
		 * we get preempted we make sure ticks after that is not
		 * counted as guest time.
		 */
		guest_exit();

		preempt_enable();

		vcpu->arch.srcu_idx = srcu_read_lock(&vcpu->kvm->srcu);

		ret = kvm_tachyum_vcpu_exit(vcpu, run, &trap);
	}

	kvm_sigset_deactivate(vcpu);

	vcpu_put(vcpu);

	srcu_read_unlock(&vcpu->kvm->srcu, vcpu->arch.srcu_idx);

	return ret;
}

void kvm_tachyum_vcpu_flush_interrupts(struct kvm_vcpu *vcpu)
{
	// TODO: require HW support
}

void kvm_tachyum_vcpu_sync_interrupts(struct kvm_vcpu *vcpu)
{
	// TODO: require HW support
}

void tachyum_kvm_trap_me(void);
void kvm_tachyum_check_vcpu_requests(struct kvm_vcpu *vcpu)
{
	struct rcuwait *wait = kvm_arch_vcpu_get_wait(vcpu);

	if (kvm_request_pending(vcpu)) {
		if (kvm_check_request(KVM_REQ_SLEEP, vcpu)) {
			// tachyum_kvm_trap_me();
			rcuwait_wait_event(wait,
				(!vcpu->arch.power_off) && (!vcpu->arch.pause),
				TASK_INTERRUPTIBLE);

			if (vcpu->arch.power_off || vcpu->arch.pause) {
				/*
				 * Awaken to handle a signal, request to
				 * sleep again later.
				 */
				kvm_make_request(KVM_REQ_SLEEP, vcpu);
			}
		}

		if (kvm_check_request(KVM_REQ_VCPU_RESET, vcpu))
			kvm_tachyum_reset_vcpu(vcpu);

		if (kvm_check_request(KVM_REQ_UPDATE_HKMMU, vcpu)) {
			pr_err("missing handling for KVM_REQ_UPDATE_HKMMU");
			//kvm_riscv_stage2_update_hgatp(vcpu);
		}

		if (kvm_check_request(KVM_REQ_TLB_FLUSH, vcpu)) {
			pr_err("missing handling for KVM_REQ_TLB_FLUSH");
			//__kvm_riscv_hfence_gvma_all();
		}
	}
}

void kvm_tachyum_reset_vcpu(struct kvm_vcpu *vcpu)
{
	struct kvm_vcpu_csr *guest_csr = &vcpu->arch.guest_csr;
	//struct kvm_cpu_context *guest_context = &vcpu->arch.guest_context;

	/* emulate init values */
	vipi_reset(&vcpu->arch.vipi);
	vlic_reset(&vcpu->arch.vlic);

	/* Starting at kernel level */
	guest_csr->csr = TACHYUM_xCSR_CPL_DEPS(TACHYUM_KERN_LVL);
	/* Because of first mmu fault */
	guest_csr->kdcsr = TACHYUM_xCSR_CPL_DEPS(TACHYUM_KERN_LVL);

	guest_csr->htime = kvm_csr_read(htime);
}

const struct _kvm_stats_desc kvm_vm_stats_desc[] = {
	KVM_GENERIC_VM_STATS()
};

const struct kvm_stats_header kvm_vm_stats_header = {
	.name_size = KVM_STATS_NAME_SIZE,
	.num_desc = ARRAY_SIZE(kvm_vm_stats_desc),
	.id_offset =  sizeof(struct kvm_stats_header),
	.desc_offset = sizeof(struct kvm_stats_header) + KVM_STATS_NAME_SIZE,
	.data_offset = sizeof(struct kvm_stats_header) + KVM_STATS_NAME_SIZE +
		       sizeof(kvm_vm_stats_desc),
};

const struct _kvm_stats_desc kvm_vcpu_stats_desc[] = {
	KVM_GENERIC_VCPU_STATS(),
	STATS_DESC_COUNTER(VCPU, hvc_exit_stat),
	STATS_DESC_COUNTER(VCPU, wfe_exit_stat),
	STATS_DESC_COUNTER(VCPU, wfi_exit_stat),
	STATS_DESC_COUNTER(VCPU, mmio_exit_user),
	STATS_DESC_COUNTER(VCPU, mmio_exit_kernel),
	STATS_DESC_COUNTER(VCPU, signal_exits),
	STATS_DESC_COUNTER(VCPU, exits)
};

const struct kvm_stats_header kvm_vcpu_stats_header = {
	.name_size = KVM_STATS_NAME_SIZE,
	.num_desc = ARRAY_SIZE(kvm_vcpu_stats_desc),
	.id_offset = sizeof(struct kvm_stats_header),
	.desc_offset = sizeof(struct kvm_stats_header) + KVM_STATS_NAME_SIZE,
	.data_offset = sizeof(struct kvm_stats_header) + KVM_STATS_NAME_SIZE +
		       sizeof(kvm_vcpu_stats_desc),
};
