#include <linux/hardirq.h>

//NOTE: wrapper file, to include stats
// remove once is not needed
void _clear_page(void *addr)
{
	__clear_page(addr, PAGE_SIZE);
#ifdef CONFIG_TACHYUM_CLEAR_COPY_STATS
	inc_cpu_stat(clr_page);
#endif
}
EXPORT_SYMBOL(_clear_page);

void _copy_page(void *to, void *from)
{
	__copy_page(to, from, PAGE_SIZE);
#ifdef CONFIG_TACHYUM_CLEAR_COPY_STATS
	inc_cpu_stat(cpy_page);
#endif
}
EXPORT_SYMBOL(_copy_page);

void _clear_user_page(void *addr)
{
	__clear_page(addr, PAGE_SIZE);
#ifdef CONFIG_TACHYUM_CLEAR_COPY_STATS
	inc_cpu_stat(clr_user_page);
#endif
}
EXPORT_SYMBOL(_clear_user_page);

void _copy_user_page(void *to, void *from)
{
	__copy_page(to, from, PAGE_SIZE);
#ifdef CONFIG_TACHYUM_CLEAR_COPY_STATS
	inc_cpu_stat(cpy_user_page);
#endif
}
EXPORT_SYMBOL(_copy_user_page);
