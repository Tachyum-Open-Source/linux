# SPDX-License-Identifier: GPL-2.0
# Makefile for Tachyum KVM support
#

common-objs-y = $(addprefix ../../../virt/kvm/, kvm_main.o coalesced_mmio.o)
common-objs-y += $(addprefix ../../../virt/kvm/, eventfd.o)
common-objs-y += $(addprefix ../../../virt/kvm/, binary_stats.o)
#common-objs-y += $(addprefix ../../../virt/kvm/, vfio.o)

ccflags-y := -Ivirt/kvm -Iarch/tachyum/kvm

kvm-objs := $(common-objs-y)

kvm-objs += main.o vm.o mmu.o
# vmid.o tlb.o
kvm-objs += vcpu.o vcpu_exit.o vcpu_regs.o vcpu_switch.o vcpu_timer.o

obj-$(CONFIG_KVM)	+= kvm.o
