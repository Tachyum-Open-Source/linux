/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __ASM_VDSO_GETTIMEOFDAY_H
#define __ASM_VDSO_GETTIMEOFDAY_H

#ifndef __ASSEMBLY__

#include <asm/barrier.h>
#include <asm/unistd.h>
#include <asm/csr.h>
#include <uapi/linux/time.h>

#define VDSO_HAS_CLOCK_GETRES	1

static __always_inline
int gettimeofday_fallback(struct __kernel_old_timeval *_tv,
			  struct timezone *_tz)
{
	register struct __kernel_old_timeval *tv asm(REG_XSTR(TACHYUM_REG_SC0)) = _tv;
	register struct timezone *tz asm(REG_XSTR(TACHYUM_REG_SC1)) = _tz;
	register long ret asm(REG_XSTR(TACHYUM_REG_SC0));
	register long nr asm(REG_XSTR(TACHYUM_REG_SC7)) = __NR_gettimeofday;

	asm volatile ("kcall\n"
		      : "=r" (ret)
		      : "r"(tv), "r"(tz), "r"(nr)
		      : "memory");

	return ret;
}

static __always_inline
long clock_gettime_fallback(clockid_t _clkid, struct __kernel_timespec *_ts)
{
	register clockid_t clkid asm(REG_XSTR(TACHYUM_REG_SC0)) = _clkid;
	register struct __kernel_timespec *ts asm(REG_XSTR(TACHYUM_REG_SC1)) = _ts;
	register long ret asm(REG_XSTR(TACHYUM_REG_SC0));
	register long nr asm(REG_XSTR(TACHYUM_REG_SC7)) = __NR_clock_gettime;

	asm volatile ("kcall\n"
		      : "=r" (ret)
		      : "r"(clkid), "r"(ts), "r"(nr)
		      : "memory");

	return ret;
}

static __always_inline
int clock_getres_fallback(clockid_t _clkid, struct __kernel_timespec *_ts)
{
	register clockid_t clkid asm(REG_XSTR(TACHYUM_REG_SC0)) = _clkid;
	register struct __kernel_timespec *ts asm(REG_XSTR(TACHYUM_REG_SC1)) = _ts;
	register long ret asm(REG_XSTR(TACHYUM_REG_SC0));
	register long nr asm(REG_XSTR(TACHYUM_REG_SC7)) = __NR_clock_getres;

	asm volatile ("kcall\n"
		      : "=r" (ret)
		      : "r"(clkid), "r"(ts), "r"(nr)
		      : "memory");

	return ret;
}

static __always_inline u64 __arch_get_hw_counter(s32 clock_mode,
						 const struct vdso_data *vd)
{
	return csr_read(utime);
}

static __always_inline const struct vdso_data *__arch_get_vdso_data(void)
{
	return _vdso_data;
}

#endif /* !__ASSEMBLY__ */

#endif /* __ASM_VDSO_GETTIMEOFDAY_H */
