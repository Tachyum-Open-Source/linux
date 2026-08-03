#include <linux/linkage.h>
#include <asm/asm.h>

// simple implementation
SYM_FUNC_START(__memmove)
SYM_FUNC_START_WEAK(memmove)
    add T2, A2, -1
    beq A2, 0, 1f
    li T1, 0
    bhs A0, A1, 4f

.align 3
2:
    ldb T0, [A1 + T1]
    stb [A0 + T1], T0
    add T1, 1
    blo T1, A2, 2b
    ret

.align 3
4:
    ldb T0, [A1 + T2]
    stb [A0 + T2], T0
    add T2, -1
    bne T2, -1, 4b

.align 3
1:
    ret

SYM_FUNC_END(memmove)
SYM_FUNC_END(__memmove)
