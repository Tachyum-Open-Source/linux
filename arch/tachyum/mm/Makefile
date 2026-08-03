# SPDX-License-Identifier: GPL-2.0-only

ifdef CONFIG_FTRACE
CFLAGS_REMOVE_init.o = $(CC_FLAGS_FTRACE)
endif

obj-y += init.o
obj-y += fault.o
obj-y += extable.o
obj-y += ioremap.o
obj-y += context.o
obj-y += tlbflush.o
obj-y += pageattr.o

obj-$(CONFIG_TACHYUM_CONTINUOUS_PAGES) += contpte.o

obj-$(CONFIG_HUGETLB_PAGE) += hugetlbpage.o
obj-$(CONFIG_KASAN)   += kasan_init.o
obj-$(CONFIG_PTDUMP_CORE) += ptdump.o

# TODO: remove before upstream
obj-$(CONFIG_KGDB_KDB) += kdb_pgdir.o

ifdef CONFIG_KASAN
KASAN_SANITIZE_kasan_init.o := n
KASAN_SANITIZE_init.o := n
ifdef CONFIG_DEBUG_VIRTUAL
KASAN_SANITIZE_physaddr.o := n
endif
endif
