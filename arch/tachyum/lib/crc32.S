#include <linux/linkage.h>
#include <asm/asm.h>

#define TMP0_R      T0
#define TMP0W_R     T0W
#define TMP0Z_R     T0Z
#define TMP1_R      T1
#define TMP1W_R     T1W
#define TMP1Z_R     T1Z
#define TMP2_R      T2
#define TMP2W_R     T2W
#define TMP2Z_R     T2Z
#define CNT_R       T3
#define LIM_R       T4

.macro tachyum_swap_b tmp_r, tmp_w, tmp_z, is_be=0
.if \is_be
    rbit \tmp_z, \tmp_w
    shr \tmp_r, \tmp_r, 24
.endif
.endm

.macro tachyum_swap_h tmp_r, tmp_w, tmp_z, is_be=0
.if \is_be
    bswaph \tmp_z, \tmp_w
    rbit \tmp_z, \tmp_w
    shr \tmp_r, \tmp_r, 16
.endif
.endm

.macro tachyum_swap_w tmp_r, tmp_w, tmp_z, is_be=0
.if \is_be
    bswap \tmp_z, \tmp_w
    rbit \tmp_z, \tmp_w
.endif
.endm

.macro tachyum_swap_l tmp_r, is_be=0
.if \is_be
    bswap \tmp_r, \tmp_r
    rbit \tmp_r, \tmp_r
.endif
.endm

.macro tachyum_crc insn_l, insn_w, insn_h, insn_b, is_be=0
.if \is_be
    rbit A0Z, A0W
.endif
/* Less than 8B - dummy CRC */
    blo A2, 8, 50f

/* Is 8B aligned - try to CRC 32B block */
    and LIM_R, A1, 0x7
    beq LIM_R, 0, 20f
/* Get LIM_R = 8 - (A2 % 8) */
    sub LIM_R, 8, LIM_R
    sub A2, A2, LIM_R

/* Leading CRC of LIM_R bytes */
    baz A1, 0x1, 10f
    ldb TMP0_R, [A1]
    tachyum_swap_b TMP0_R TMP0W_R TMP0Z_R is_be=\is_be
    \insn_b A0Z, A0W, TMP0W_R
    add A1, A1, 1
    baz LIM_R, 6, 20f
.align 3; 10:
    baz A1, 0x2, 11f
    ldh TMP0_R, [A1]
    tachyum_swap_h TMP0_R TMP0W_R TMP0Z_R is_be=\is_be
    \insn_h A0Z, A0W, TMP0W_R
    add A1, A1, 2
    baz LIM_R, 4, 20f
.align 3; 11:
    baz A1, 0x4, 20f
    ldw TMP0_R, [A1]
    tachyum_swap_w TMP0_R TMP0W_R TMP0Z_R is_be=\is_be
    \insn_w A0Z, A0W, TMP0W_R
    add A1, A1, 4

/* 32B block CRC */
.align 3; 20:
    blo A2, 32, 30f
    and LIM_R, A2, -32
    li CNT_R, 0
.align 3; 21:
    ldl TMP0_R, [A1]
    ldl TMP1_R, [A1 + 8]
    ldl TMP2_R, [A1 + 16]
    tachyum_swap_l TMP0_R is_be=\is_be
    tachyum_swap_l TMP1_R is_be=\is_be
    tachyum_swap_l TMP2_R is_be=\is_be
    \insn_l A0Z, A0W, TMP0_R
    \insn_l A0Z, A0W, TMP1_R
    ldl TMP0_R, [A1 + 24]
    tachyum_swap_l TMP0_R is_be=\is_be
    add CNT_R, CNT_R, 32
    add A1, A1, 32
    \insn_l A0Z, A0W, TMP2_R
    \insn_l A0Z, A0W, TMP0_R
    blo CNT_R, LIM_R, 21b
    sub A2, A2, CNT_R

/* 8B block CRC */
.align 3; 30:
    blo A2, 8, 40f
    and LIM_R, A2, -8
    li CNT_R, 0
.align 3; 31:
    ldl TMP0_R, [A1 + CNT_R]
    tachyum_swap_l TMP0_R is_be=\is_be
    \insn_l A0Z, A0W, TMP0_R
    add CNT_R, CNT_R, 8
    blo CNT_R, LIM_R, 31b
    sub A2, A2, CNT_R
    add A1, A1, CNT_R

/* Trailing CRC */
.align 3; 40:
    baz A2, 0x4, 41f
    ldw TMP0_R, [A1]
    tachyum_swap_w TMP0_R TMP0W_R TMP0Z_R is_be=\is_be
    \insn_w A0Z, A0W, TMP0W_R
    add A1, A1, 4
.align 3; 41:
    baz A2, 0x2, 42f
    ldh TMP0_R, [A1]
    tachyum_swap_h TMP0_R TMP0W_R TMP0Z_R is_be=\is_be
    \insn_h A0Z, A0W, TMP0W_R
    add A1, A1, 2
.align 3; 42:
    baz A2, 0x1, 60f
    ldb TMP0_R, [A1]
    tachyum_swap_b TMP0_R TMP0W_R TMP0Z_R is_be=\is_be
    \insn_b A0Z, A0W, TMP0W_R
.if \is_be
    rbit A0Z, A0W
.endif
    ret

/* Unlikely small data */
.align 3; 50:
    beq A2, 0, 60f
    li CNT_R, 0
.align 3; 51:
    ldb TMP0_R, [A1 + CNT_R]
.if \is_be
    rbit TMP0Z_R, TMP0W_R
    shr TMP0_R, TMP0_R, 24
.endif
    \insn_b A0Z, A0W, TMP0W_R
    add CNT_R, CNT_R, 1
    bne CNT_R, A2, 51b

.align 3; 60:
.if \is_be
    rbit A0Z, A0W
.endif
    ret
.endm

.align 5
SYM_FUNC_START(crc32_le)
    tachyum_crc crc32 crc32 crc32h crc32b
SYM_FUNC_END(crc32_le)

.align 5
SYM_FUNC_START(__crc32c_le)
    tachyum_crc crc32c crc32c crc32ch crc32cb
SYM_FUNC_END(__crc32c_le)

.align 5
SYM_FUNC_START(crc32_be)
    tachyum_crc crc32 crc32 crc32h crc32b is_be=1
SYM_FUNC_END(crc32_be)
