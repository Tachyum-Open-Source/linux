#ifndef _ASM_TACHYUM_PURGE_H
#define _ASM_TACHYUM_PURGE_H


// different page size which TLB caches as a signle entry and
// we have capabilities to flush as a signle item per request
// sizes progress from 0 to 2 (for now).
// for 4k mode sizes nicely correspond to L1/L2/L3 leafs
// for 64k mode SZ_1 is CONT_PTE
#ifdef CONFIG_TACHYUM_BASE_PAGE_64K
  #define PURGE_SZ_0		(TACHYUM_STRIDE_64K)
  #define PURGE_SZ_0_STR	"64K"

  #ifdef CONFIG_TACHYUM_SUPER_PAGE_32M
    #define PURGE_SZ_1		(TACHYUM_STRIDE_32M)
    #define PURGE_SZ_1_STR	"32M"
  #else
    #define PURGE_SZ_1		(TACHYUM_STRIDE_2M)
    #define PURGE_SZ_1_STR	"2M"
  #endif

  #define PURGE_SZ_2		(TACHYUM_STRIDE_512M)
  #define PURGE_SZ_2_STR	"512M"
#else
  #define PURGE_SZ_0		(TACHYUM_STRIDE_4K)
  #define PURGE_SZ_0_STR	"4K"

  #define PURGE_SZ_1		(TACHYUM_STRIDE_2M)
  #define PURGE_SZ_1_STR	"2M"

  #define PURGE_SZ_2		(TACHYUM_STRIDE_1G)
  #define PURGE_SZ_2_STR	"1G"
#endif

#define TACHYUM_PURGE(addr, stride, p2n)	(((TACHYUM_PURGE_PFN_MASK) & (addr)) | TACHYUM_PURGE_P2N_DEPS(p2n) | TACHYUM_PURGE_STRIDE_DEPS(stride))
#define PURGE_RANGE_THRESHOLD			(4)

#define RANGE_TO_PAGES(start, end, size)	(((end) - (start)) / (size))
#define RANGE_IN_THRESHOLD(start, end, size)	(RANGE_TO_PAGES(start, end, size) <= PURGE_RANGE_THRESHOLD)
#define RANGE_TO_P2N(start, end, size)		ilog2(RANGE_TO_PAGES(start, end, size))
#ifdef CONFIG_TACHYUM_SUPPORT_P2N
#define RANGE_IS_P2N(start, end, size)		(is_power_of_2(RANGE_TO_PAGES(start, end, size)) && \
						 (RANGE_TO_PAGES(start, end, size) < (1UL << (1 << (TACHYUM_PURGE_P2N_LEN)))))
#else
#define RANGE_IS_P2N(start, end, size)		(RANGE_TO_PAGES(start, end, size) == 1)
#endif

static inline void purge_user_local_whole(u32 asid)
{
	__asm__ __volatile__ ("purgelu %w0" : : "r" (asid) : "memory");
}

static inline void purge_user_local_p2n(u32 asid, u64 start, u64 p2n, u64 stride)
{
#if 0
// XXX FIX_ME
	BUG_ON(start & VA_VALID_MASK); // canonical user-space address check
#endif
	const u64 purge_arg0 = TACHYUM_PURGE(start, stride, p2n);
	__asm__ __volatile__ ("purgelu %w0, %1" : : "r" (asid), "r" (purge_arg0) : "memory");
}

static inline void purge_user_local_single(u32 asid, u64 start, u64 stride)
{
	purge_user_local_p2n(asid, start, 0, stride);
}

static inline void purge_user_global_whole(u32 asid)
{
	__asm__ __volatile__ ("purgeu %w0" : : "r" (asid) : "memory");
}

static inline void purge_user_global_p2n(u32 asid, u64 start, u64 p2n, u64 stride)
{
	const u64 purge_arg0 = TACHYUM_PURGE(start, stride, p2n);
	__asm__ __volatile__ ("purgeu %w0, %1" : : "r" (asid), "r" (purge_arg0) : "memory");
}

static inline void purge_user_global_single(u32 asid, u64 start, u64 stride)
{
	purge_user_global_p2n(asid, start, 0, stride);
}

/*
 * Guest (stage-2) purges.  The GID plays the role the ASID plays for user
 * translations: it tags every guest TLB entry of one VM, so purging by GID
 * invalidates exactly that VM's stage-2 translations.
 */
static inline void purge_guest_local_whole(u32 gid)
{
	__asm__ __volatile__ ("purgelg %w0" : : "r" (gid) : "memory");
}

static inline void purge_guest_local_p2n(u32 gid, u64 start, u64 p2n, u64 stride)
{
	const u64 purge_arg0 = TACHYUM_PURGE(start, stride, p2n);
	__asm__ __volatile__ ("purgelg %w0, %1" : : "r" (gid), "r" (purge_arg0) : "memory");
}

static inline void purge_guest_local_single(u32 gid, u64 start, u64 stride)
{
	purge_guest_local_p2n(gid, start, 0, stride);
}

static inline void purge_guest_global_whole(u32 gid)
{
	__asm__ __volatile__ ("purgeg %w0" : : "r" (gid) : "memory");
}

static inline void purge_guest_global_p2n(u32 gid, u64 start, u64 p2n, u64 stride)
{
	const u64 purge_arg0 = TACHYUM_PURGE(start, stride, p2n);
	__asm__ __volatile__ ("purgeg %w0, %1" : : "r" (gid), "r" (purge_arg0) : "memory");
}

static inline void purge_guest_global_single(u32 gid, u64 start, u64 stride)
{
	purge_guest_global_p2n(gid, start, 0, stride);
}

static inline void purge_kernel_local_whole(void)
{
	__asm__ __volatile__ ("purgelk" : : : "memory");
}

static inline void purge_kernel_local_p2n(u64 start, u64 p2n, u64 stride)
{
	const u64 purge_arg0 = TACHYUM_PURGE(start, stride, p2n);
	__asm__ __volatile__ ("purgelk %0" : : "r" (purge_arg0) : "memory");
}

static inline void purge_kernel_local_single(u64 start, u64 stride)
{
	purge_kernel_local_p2n(start, 0, stride);
}

static inline void purge_kernel_global_whole(void)
{
	__asm__ __volatile__ ("purgek" : : : "memory");
}

static inline void purge_kernel_global_p2n(u64 start, u64 p2n, u64 stride)
{
	const u64 purge_arg0 = TACHYUM_PURGE(start, stride, p2n);
	__asm__ __volatile__ ("purgek %0" : : "r" (purge_arg0) : "memory");
}

static inline void purge_kernel_global_single(u64 start, u64 stride)
{
	purge_kernel_global_p2n(start, stride, 0);
}

static inline void purge_entire_local(void)
{
	__asm__ __volatile__ ("purgel" : : : "memory");
}

static inline void purge_entire_global(void)
{
	__asm__ __volatile__ ("purge" : : : "memory");
}

#endif /* _ASM_TACHYUM_PURGE_H */
