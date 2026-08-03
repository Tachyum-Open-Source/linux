/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_TACHYUM_HYPERVISOR_H
#define _ASM_TACHYUM_HYPERVISOR_H

#include <asm/xen/hypervisor.h>

void kvm_init_hyp_services(void);
bool kvm_arm_hyp_service_available(u32 func_id);

#ifdef CONFIG_XEN
void __init xen_early_init(void);
#else
static inline void xen_early_init(void) { return; }
#endif

#endif /* _ASM_TACHYUM_HYPERVISOR_H */
