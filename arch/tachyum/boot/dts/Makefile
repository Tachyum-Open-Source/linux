# SPDX-License-Identifier: GPL-2.0

# TODO: remove before upstream
#
# Inject the Tachyum board parameters into the DTB C-preprocessor step.
# Do this as a *target-specific* append on the .dtb pattern so that the
# generic scripts/Makefile.dtbs keeps its plain `dtc_cpp_flags =` — a global
# `+=` there would let inherited/environment flags leak into dtc for every
# arch (see issue #507).
tachyum_dtc_defines := \
	-DTACHYUM_MEM_BASE=$(or $(TACHYUM_MEM_BASE),0x0) \
	-DTACHYUM_MEM_SIZE=$(or $(TACHYUM_MEM_SIZE),0x40000000) \
	-DTACHYUM_CORES=$(or $(TACHYUM_CORES),1)

$(obj)/%.dtb: dtc_cpp_flags += $(tachyum_dtc_defines)

dtb-$(CONFIG_BUILTIN_DTB_TINY) += tiny.dtb
dtb-$(CONFIG_BUILTIN_DTB_TINY_HELLO) += tiny-hello.dtb
dtb-$(CONFIG_BUILTIN_DTB_TINY_SMP_HELLO) += tiny-smp-hello.dtb
dtb-$(CONFIG_BUILTIN_DTB_TINY_BUSYBOX) += tiny-busybox.dtb

obj-$(CONFIG_BUILTIN_DTB) += $(addsuffix .o, $(dtb-y))

clean-files := *.dtb *.dtb.S
