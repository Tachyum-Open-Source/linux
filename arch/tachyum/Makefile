# This file is included by the global makefile so that you can add your own
# architecture-specific flags and dependencies.
#
# This file is subject to the terms and conditions of the GNU General Public
# License.  See the file "COPYING" in the main directory of this archive
# for more details.
#

LDFLAGS_vmlinux := --standalone --no-undefined -z norelro

export BITS
BITS := 64
UTS_MACHINE := tachyum

KBUILD_AFLAGS += -mkernel-mode -mpic

KBUILD_CFLAGS += -Wall
ifeq ($(LLVM),)
# GNU toolchain only
KBUILD_CFLAGS += -mkernel-mode -mpic
endif
KBUILD_CFLAGS += -fno-tree-vectorize

KBUILD_AFLAGS_MODULE += -mkernel-mode -mpic

KBUILD_CFLAGS_MODULE += -mkernel-mode -mpic
KBUILD_CFLAGS_MODULE += $(call cc-option,-mno-relax)

ifeq ($(CONFIG_DYNAMIC_FTRACE),y)
  KBUILD_CPPFLAGS += -DCC_USING_PATCHABLE_FUNCTION_ENTRY
  CC_FLAGS_FTRACE := -fpatchable-function-entry=4
endif

ifeq ($(CONFIG_ARCH_TACHYUM_USE_PRODIGY_PHASE1),y)
  TACHYUM_ISA_BUILD_FLAGS += -march=prodigy-1-p1
endif

ifeq ($(CONFIG_ARCH_TACHYUM_USE_PRODIGY_PHASE2),y)
  TACHYUM_ISA_BUILD_FLAGS += -march=prodigy-1-p2
endif

KBUILD_CFLAGS += $(TACHYUM_ISA_BUILD_FLAGS)
KBUILD_AFLAGS += $(TACHYUM_ISA_BUILD_FLAGS)
KBUILD_CFLAGS_MODULE += $(TACHYUM_ISA_BUILD_FLAGS)
KBUILD_AFLAGS_MODULE += $(TACHYUM_ISA_BUILD_FLAGS)

ifdef CROSS_COMPILE
# Use libgcc.a for any ISA support not included if cross compiling
LIBGCC := $(shell $(CC) $(KBUILD_CFLAGS) $(EXTRA_CFLAGS) -print-libgcc-file-name)
endif

libs-y += arch/tachyum/lib/
ifdef CROSS_COMPILE
libs-y += $(LIBGCC)
endif
libs-$(CONFIG_EFI_STUB) += $(objtree)/drivers/firmware/efi/libstub/lib.a

# Default target when executing plain make
boot		:= arch/tachyum/boot
KBUILD_IMAGE	:= $(boot)/Image.gz

all:	Image.gz

Image: vmlinux
	$(Q)$(MAKE) $(build)=$(boot) $(boot)/$@
	@$(kecho) '  Kernel: $(boot)/$@ is ready'

Image.%: Image
	$(Q)$(MAKE) $(build)=$(boot) $(boot)/$@
	@$(kecho) '  Kernel: $(boot)/$@ is ready'

zinstall install:
	$(Q)$(MAKE) $(build)=$(boot) $@

define archhelp
  echo  '* Image.gz      - Compressed kernel image (arch/$(ARCH)/boot/Image.gz)'
  echo  '  Image         - Uncompressed kernel image (arch/$(ARCH)/boot/Image)'
  echo  '  install       - Install uncompressed kernel'
  echo  '  zinstall      - Install compressed kernel'
  echo  '                  Install using (your) ~/bin/installkernel or'
  echo  '                  (distribution) /sbin/installkernel or'
  echo  '                  install to $$(INSTALL_PATH) and run lilo'
endef
