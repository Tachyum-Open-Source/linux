#include <linux/linkage.h>
#include <asm/asm.h>

/* restore return address */
#define BHS_TABLE_END               mov A0, T4; ret;

#define BHS_TABLE(reg, val, align)  bhs reg, val, by_##val##_##align;

#define CPY_4x8(off)            \
    ldl T0, [A1 + off + 0];     \
    ldl T1, [A1 + off + 8];     \
    stl [A0 + off + 0], T0;     \
    stl [A0 + off + 8], T1;     \
    ldl T2, [A1 + off + 16];    \
    ldl T3, [A1 + off + 24];    \
    stl [A0 + off + 16], T2;    \
    stl [A0 + off + 24], T3;

#define CPY_4x4(ofs)            \
    ldw T0, [A1 + ofs + 0];     \
    ldw T1, [A1 + ofs + 4];     \
    stw [A0 + ofs + 0], T0;     \
    stw [A0 + ofs + 4], T1;     \
    ldw T2, [A1 + ofs + 8];     \
    ldw T3, [A1 + ofs + 12];    \
    stw [A0 + ofs + 8], T2;     \
    stw [A0 + ofs + 12], T3;

#define CPY_4x2(ofs)            \
    ldh T0, [A1 + ofs + 0];     \
    ldh T1, [A1 + ofs + 2];     \
    sth [A0 + ofs + 0], T0;     \
    sth [A0 + ofs + 2], T1;     \
    ldh T2, [A1 + ofs + 4];     \
    ldh T3, [A1 + ofs + 6];     \
    sth [A0 + ofs + 4], T2;     \
    sth [A0 + ofs + 6], T3;

#define CPY_4x1(ofs)            \
    ldb T0, [A1 + ofs + 0];     \
    ldb T1, [A1 + ofs + 1];     \
    stb [A0 + ofs + 0], T0;     \
    stb [A0 + ofs + 1], T1;     \
    ldb T2, [A1 + ofs + 2];     \
    ldb T3, [A1 + ofs + 3];     \
    stb [A0 + ofs + 2], T2;     \
    stb [A0 + ofs + 3], T3;

#define COPIED_BYTES(bytes)     \
    add A2, -(bytes);           \
    add A0, (bytes);            \
    add A1, (bytes);


SYM_FUNC_START(__memcpy)
SYM_FUNC_START_WEAK(memcpy)
    or T0, A0, A1
    /* Preserve destination return address in T4 */
    mov T4, A0
    li A7, 0

    /* 0 bytes to copy */
    beq A2, 0, `nothing_to_cpy

    /* src/dst intersection alignement table */
    baz T0, 7, `aligned_8
    baz T0, 3, `aligned_4
    baz T0, 1, `aligned_2

.align 3
by_1_1:
    ldb T0, [A1 + A7]
    stb [A0 + A7], T0
    add A7, 1
    bne A7, A2, by_1_1
.align 3
nothing_to_cpy:
    BHS_TABLE_END


.align 3
aligned_8:
    BHS_TABLE(A2, 128, 8)
    BHS_TABLE(A2, 64, 8)
    BHS_TABLE(A2, 16, 8)
    BHS_TABLE(A2, 8, 8)
    BHS_TABLE(A2, 4, 4)
    BHS_TABLE(A2, 2, 2)
    BHS_TABLE(A2, 1, 1)
    BHS_TABLE_END

.align 3
aligned_4:
    BHS_TABLE(A2, 64, 4)
    BHS_TABLE(A2, 16, 4)
    BHS_TABLE(A2, 4, 4)
    BHS_TABLE(A2, 2, 2)
    BHS_TABLE(A2, 1, 1)
    BHS_TABLE_END

.align 3
aligned_2:
    BHS_TABLE(A2, 32, 2)
    BHS_TABLE(A2, 8, 2)
    BHS_TABLE(A2, 2, 2)
    BHS_TABLE(A2, 1, 1)
    BHS_TABLE_END

.align 3
by_128_8:
    CPY_4x8(0)
    CPY_4x8(32)
    CPY_4x8(64)
    CPY_4x8(96)
    COPIED_BYTES(128)
    BHS_TABLE(A2, 128, 8)
    BHS_TABLE(A2, 32, 8)
    BHS_TABLE(A2, 8, 8)
    BHS_TABLE(A2, 4, 4)
    BHS_TABLE(A2, 2, 2)
    BHS_TABLE(A2, 1, 1)
    BHS_TABLE_END

.align 3
by_64_8:
    CPY_4x8(0)
    CPY_4x8(32)
    COPIED_BYTES(64)
    BHS_TABLE(A2, 64, 8)
    BHS_TABLE(A2, 16, 8)
    BHS_TABLE(A2, 8, 8)
    BHS_TABLE(A2, 4, 4)
    BHS_TABLE(A2, 2, 2)
    BHS_TABLE(A2, 1, 1)
    BHS_TABLE_END

.align 3
by_32_8:
    CPY_4x8(0)
    COPIED_BYTES(32)
    BHS_TABLE(A2, 32, 8)
    BHS_TABLE(A2, 16, 8)
    BHS_TABLE(A2, 8, 8)
    BHS_TABLE(A2, 4, 4)
    BHS_TABLE(A2, 2, 2)
    BHS_TABLE(A2, 1, 1)
    BHS_TABLE_END

.align 3
by_16_8:
    ldl T0, [A1 + 0]
    ldl T1, [A1 + 8]
    stl [A0 + 0], T0
    stl [A0 + 8], T1
    COPIED_BYTES(16)
    BHS_TABLE(A2, 16, 8)
    BHS_TABLE(A2, 8, 8)
    BHS_TABLE(A2, 4, 4)
    BHS_TABLE(A2, 2, 2)
    BHS_TABLE(A2, 1, 1)
    BHS_TABLE_END

.align 3
by_8_8:
    ldl T0, [A1 + 0]
    stl [A0 + 0], T0
    COPIED_BYTES(8)
    BHS_TABLE(A2, 8, 8)
    BHS_TABLE(A2, 4, 4)
    BHS_TABLE(A2, 2, 2)
    BHS_TABLE(A2, 1, 1)
    BHS_TABLE_END

.align 3
by_64_4:
    CPY_4x4(0)
    CPY_4x4(16)
    CPY_4x4(32)
    CPY_4x4(48)
    COPIED_BYTES(64)
    BHS_TABLE(A2, 64, 4)
    BHS_TABLE(A2, 16, 4)
    BHS_TABLE(A2, 4, 4)
    BHS_TABLE(A2, 2, 2)
    BHS_TABLE(A2, 1, 1)
    BHS_TABLE_END

.align 3
by_16_4:
    CPY_4x4(0)
    COPIED_BYTES(16)
    BHS_TABLE(A2, 16, 4)
    BHS_TABLE(A2, 4, 4)
    BHS_TABLE(A2, 2, 2)
    BHS_TABLE(A2, 1, 1)
    BHS_TABLE_END

.align 3
by_4_4:
    ldw T0, [A1 + 0]
    stw [A0 + 0], T0
    COPIED_BYTES(4)
    BHS_TABLE(A2, 4, 4)
    BHS_TABLE(A2, 2, 2)
    BHS_TABLE(A2, 1, 1)
    BHS_TABLE_END

.align 3
by_32_2:
    CPY_4x2(0)
    CPY_4x2(8)
    CPY_4x2(16)
    CPY_4x2(24)
    COPIED_BYTES(32)
    BHS_TABLE(A2, 32, 2)
    BHS_TABLE(A2, 8, 2)
    BHS_TABLE(A2, 2, 2)
    BHS_TABLE(A2, 1, 1)
    BHS_TABLE_END

.align 3
by_8_2:
    CPY_4x2(0)
    COPIED_BYTES(8)
    BHS_TABLE(A2, 8, 2)
    BHS_TABLE(A2, 2, 2)
    BHS_TABLE(A2, 1, 1)
    BHS_TABLE_END

.align 3
by_2_2:
    ldh T0, [A1 + 0]
    sth [A0 + 0], T0
    COPIED_BYTES(2)
    BHS_TABLE(A2, 2, 2)
    BHS_TABLE(A2, 1, 1)
    BHS_TABLE_END

SYM_FUNC_END(memcpy)
SYM_FUNC_END(__memcpy)

