#include <asm/asm.h>
#include <asm/bitsperlong.h>
#if BITS_PER_LONG == 64
#define PTR .quad
#define ALGN .balign 8
#else
#define PTR .long
#define ALGN .balign 4
#endif

#if defined(CONFIG_KALLSYMS)

.rodata
ALGN

#if !IS_ENABLED(CONFIG_KALLSYMS_BASE_RELATIVE)
.global kallsyms_addresses
.weak kallsyms_addresses
kallsyms_addresses:
#else
.global kallsyms_offsets
.weak kallsyms_offsets
kallsyms_offsets:
#endif

.global kallsyms_names
.weak kallsyms_names
kallsyms_names:

.global kallsyms_num_syms
.weak kallsyms_num_syms
kallsyms_num_syms:

.global kallsyms_relative_base
.weak kallsyms_relative_base
kallsyms_relative_base:

.global kallsyms_token_table
.weak kallsyms_token_table
kallsyms_token_table:

.global kallsyms_token_index
.weak kallsyms_token_index
kallsyms_token_index:

.global kallsyms_markers
.weak kallsyms_markers
kallsyms_markers:

.global kallsyms_seqs_of_names
.weak kallsyms_seqs_of_names
kallsyms_seqs_of_names:

/* shared by all kallsyms */
	.long 0

#endif /* CONFIG_KALLSYMS */

#if defined(CONFIG_BPF_SYSCALL) && !defined(CONFIG_DEBUG_INFO_BTF)
/*
 * '__start_BTF', '__stop_BTF' are defined in linker script when "!defined(CONFIG_DEBUG_INFO_BTF)"
 * and used in btf.c when "defined(CONFIG_BPF_SYSCALL)"
 */

.rodata
ALGN

.global __start_BTF
.weak __start_BTF
__start_BTF:

.global __stop_BTF
.weak __stop_BTF
__stop_BTF:

	.long 0

#endif /* CONFIG_BPF_SYSCALL && !CONFIG_DEBUG_INFO_BTF */
