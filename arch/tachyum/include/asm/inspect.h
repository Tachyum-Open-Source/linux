#ifndef __TACHYUM_INSPECT_H__
#define __TACHYUM_INSPECT_H__

#include <linux/const.h>

#define TACHYUM_INSPECTLOG_HEARTBEAT     _BITULL(0)
#define TACHYUM_INSPECTLOG_SYSCALLS      _BITULL(1)
#define TACHYUM_INSPECTLOG_VECTORS       _BITULL(2)
#define TACHYUM_INSPECTLOG_KUART0_DUPL   _BITULL(3)
#define TACHYUM_INSPECTLOG_WFI           _BITULL(4)
#define TACHYUM_INSPECTLOG_KUART0        _BITULL(5)

#ifndef __ASSEMBLY__
extern u64 tachyum_inspect_enable;
static inline bool tachyum_inspect_is_enabled(u64 type)
{
    return !!(tachyum_inspect_enable & type);
}

extern void tachyum_inspect_heartbeat(struct pt_regs *regs);
extern void tachyum_inspect_wfi_enter(void);
extern void tachyum_inspect_wfi_exit(void);
extern void tachyum_inspect_kuart0(struct pt_regs *regs);

#endif

#endif
