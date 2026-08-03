# SPDX-License-Identifier: GPL-2.0-only
#
# Makefile for the Tachyum Linux kernel
#

ifdef CONFIG_FTRACE
CFLAGS_REMOVE_ftrace.o		= $(CC_FLAGS_FTRACE)
CFLAGS_REMOVE_patching.o	= $(CC_FLAGS_FTRACE)
endif

ifneq ($(TACHYUM_MEM_BASE),)
CPPFLAGS_vmlinux.lds += -DTACHYUM_MEM_BASE=$(TACHYUM_MEM_BASE)
else
CPPFLAGS_vmlinux.lds += -DTACHYUM_MEM_BASE=0x0
endif

extra-y += vmlinux.lds

obj-y	+= head.o
obj-y	+= cpuinfo.o
obj-y	+= entry.o
obj-y	+= fpu.o
obj-y	+= irq.o
obj-y	+= process.o
obj-y	+= ptrace.o
obj-y	+= reset.o
obj-y	+= setup.o
obj-y	+= signal.o
obj-y	+= stats.o
obj-y	+= syscall_table.o
obj-y	+= sys_tachyum.o
obj-y	+= time.o
obj-y	+= traps.o
obj-y	+= tachyum_ksyms.o
obj-y	+= stacktrace.o
obj-y	+= vdso.o
obj-y	+= cacheinfo.o
obj-y	+= patching.o
obj-y	+= weaksyms.o
obj-y	+= vdso/
obj-y	+= probes/
obj-$(CONFIG_PROC_FS)		+= tachyum_stats.o
obj-$(CONFIG_TACHYUM_INSPECT_MD5_ROOTFS_CHECK)	+= tachyum_md5.o

obj-$(CONFIG_SMP)		+= smpboot.o
obj-$(CONFIG_SMP)		+= smp.o
obj-$(CONFIG_SMP)		+= ipi.o
obj-$(CONFIG_SMP)		+= cpu_ops.o
obj-$(CONFIG_MODULES)		+= module.o
obj-$(CONFIG_MODULE_SECTIONS)	+= module-sections.o

obj-$(CONFIG_FUNCTION_TRACER)	+= mcount.o ftrace.o
obj-$(CONFIG_DYNAMIC_FTRACE)	+= mcount-dyn.o

obj-$(CONFIG_KGDB)		+= kgdb.o
obj-$(CONFIG_HAVE_HW_BREAKPOINT)	+= hw_breakpoint.o
obj-$(CONFIG_HOTPLUG_CPU)	+= cpu-hotplug.o
obj-$(CONFIG_EFI)		+= efi.o
obj-$(CONFIG_PARAVIRT)		+= paravirt.o
obj-$(CONFIG_TACHYUM_NMI_TEST)	+= nmi_test.o

clean:
