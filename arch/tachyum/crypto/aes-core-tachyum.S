#include <linux/linkage.h>
#include <asm/asm.h>

#define AES_KEYSIZE_128     16
#define AES_KEYSIZE_192     24
#define AES_KEYSIZE_256     32

#if defined(__TACHYUM_FEATURE_VRF_MEMOPS)
.macro vect_load vreg, mreg, base, offset, count
    vld     \vreg, \mreg, [\base + `(\offset)]
.endm
.macro vect_store vreg, mreg, base, offset, count
    vst     [\base + `(\offset)], \mreg, \vreg
.endm
#else
.macro vect_load_for vreg, mreg, base, offset, count, i
.if (\i) < (\count)
    ldb     T4, [\base + (\offset) + (\i)]
    vins    \vreg, T4, (\i);
    vect_load_for \vreg, \mreg, \base, \offset, \count, \i + 1
.endif
.endm
.macro vect_load vreg, mreg, base, offset, count
    vect_load_for \vreg, \mreg, \base, \offset, \count, 0
.endm
.macro vect_store_for vreg, mreg, base, offset, count, i
.if (\i) < (\count)
    vxtr    T4, \vreg, (\i)
    stb     [\base + (\offset) + (\i)], T4
    vect_store_for \vreg, \mreg, \base, \offset, \count, \i + 1
.endif
.endm
.macro vect_store vreg, mreg, base, offset, count
    vect_store_for \vreg, \mreg, \base, \offset, \count, 0
.endm
#endif

.macro decrypt_key_prolog key_size
    pmask       p1, 16
    vect_load   VT0B, m1, A1, (((\key_size) + 24) * 4), 16
    vect_store  VT0B, m1, A0, 0, 16
.endm

.macro decrypt_key_round round key_size
    vect_load   VT0B, p1, A1, ((\key_size) * 4 + 96 - (16 * (\round))), 16
    vaesimc     VT1B, VT0B
    vect_store  VT1B, m1, A0, (\round) * 16, 16
.endm

.macro decrypt_key_epilogue round
    vect_load   VT0B, m1, A1, 0, 16
    vect_store  VT0B, m1, A0, (\round) * 16, 16
    vfill       VT0W, p0, 0
    vfill       VT1W, p0, 0
.endm

.macro decrypt_prologue
    pmask       p1, 16
    vect_load   VT0B, p1, A1, 0, 16
    vect_load   VT1B, p1, A2, 0, 16
    vxor        VT0B, p1, VT0B, VT1B
.endm

.macro decrypt_epilogue
    vect_store  VT0B, m1, A0, 0, 16
    vfill       VT0B, p0, 0
    vfill       VT1B, p0, 0
.endm

.macro decrypt_round round
    vect_load   VT1B, p1, A2, (16 * (\round)), 16
    vaesdec     VT0B, VT0B, VT1B
.endm

.macro decrypt_last round
    vect_load   VT1B, p1, A2, (16 * (\round)), 16
    vaesdecf    VT0B, VT0B, VT1B
.endm

.macro encrypt_prologue
    pmask       p1, 16
    vect_load   VT0B, p1, A1, 0, 16
    vect_load   VT1B, p1, A2, 0, 16
    vxor        VT0B, p1, VT0B, VT1B
.endm

.macro encrypt_epilogue
    vect_store  VT0B, m1, A0, 0, 16
    vfill       VT0B, p0, 0
    vfill       VT1B, p0, 0
.endm

.macro encrypt_round round
    vect_load   VT1B, p1, A2, (16 * (\round)), 16
    vaesenc     VT0B, VT0B, VT1B
.endm

.macro encrypt_last round
    vect_load   VT1B, p1, A2, (16 * (\round)), 16
    vaesencf    VT0B, VT0B, VT1B
.endm

.macro keygen_round_128 round keyg_imm
    vaeskeyg    VT0B, VT1B, \keyg_imm
    vxtrb       VT0W, p0, VT0W, 3
    vshle       VT2W, p0, VT1W, 1
    vxor        VT1W, p0, VT1W, VT2W
    vshle       VT2W, p0, VT2W, 1
    vxor        VT1W, p0, VT1W, VT2W
    vshle       VT2W, p0, VT2W, 1
    vxor        VT1W, p0, VT1W, VT2W
    vxor        VT1W, p0, VT1W, VT0W
    vect_store  VT1B, m1, A0, (16 * (\round)), 16
.endm

.macro keygen_round_192 round keyg_imm
    vshre       VT0W, p0, VT1W, 4
    vaeskeyg    VT0B, VT0B, \keyg_imm
    vxtrb       VT0W, p0, VT0W, 1
    vshle       VT2W, p0, VT1W, 1
    vxor        VT1W, p0, VT1W, VT2W
    vshle       VT2W, p0, VT2W, 1
    vxor        VT1W, p0, VT1W, VT2W
    vshle       VT2W, p0, VT2W, 1
.if \round < 8
    vxor        VT1W, p0, VT1W, VT2W
    vshle       VT2W, p0, VT2W, 1
    vxor        VT1W, p0, VT1W, VT2W
    vshle       VT2W, p0, VT2W, 1
    vxor        VT1W, p0, VT1W, VT2W
    vxor        VT1W, p0, VT1W, VT0W
    vect_store  VT1B, m1, A0, (24 * (\round)), 24
.else
    pmask       p1, 16
    vxor        VT1W, p0, VT1W, VT2W
    vxor        VT1W, p0, VT1W, VT0W
    vect_store  VT1B, m1, A0, (24 * (\round)), 24
.endif
.endm

.macro keygen_round_256 round keyg_imm
    vshre       VT0W, p0, VT1W, 6
    vaeskeyg    VT0B, VT0B, \keyg_imm
    vxtrb       VT0W, p0, VT0W, 1
    vshle       VT2W, p0, VT1W, 1
    vxor        VT1W, p0, VT1W, VT2W
    vshle       VT2W, p0, VT2W, 1
    vxor        VT1W, p0, VT1W, VT2W
    vshle       VT2W, p0, VT2W, 1
    vxor        VT1W, p0, VT1W, VT2W
    vxor        VT1W, p1, VT1W, VT0W
    pmask       p1, 16
    vect_store  VT1B, m1, A0, (32 * (\round)), 32
.if \round < 7
    vshre       VT2W, p0, VT2W, 7
    vshre       VT0W, p0, VT1W, 2
    vaeskeyg    VT0B, VT0B, 0
    vxtrb       VT0W, p0, VT0W, 0
    vxor        VT0W, p0, VT0W, VT2W
    vshle       VT2W, p0, VT2W, 1
    vxor        VT0W, p0, VT0W, VT2W
    vshle       VT2W, p0, VT2W, 1
    vxor        VT0W, p0, VT0W, VT2W
    vshle       VT2W, p0, VT2W, 1
    vxor        VT0W, p0, VT0W, VT2W
    vect_store  VT0B, m1, A0, (32 * (\round)) + 16, 16
    vshle       VT0W, p0, VT0W, 4
    vxor        VT1W, p0, VT1W, VT0W
.endif
.endm

SYM_FUNC_START(tachyum_expand_key_128)
    pmask       p1, 16
    vect_load   VT1B, m1, A1, 0, 16
    vect_store  VT1B, m1, A0, 0, 16
    keygen_round_128 1 0x01
    keygen_round_128 2 0x02
    keygen_round_128 3 0x04
    keygen_round_128 4 0x08
    keygen_round_128 5 0x10
    keygen_round_128 6 0x20
    keygen_round_128 7 0x40
    keygen_round_128 8 0x80
    keygen_round_128 9 0x1b
    keygen_round_128 10 0x36
    vfill       VT0W, p0, 0
    vfill       VT1W, p0, 0
    vfill       VT2W, p0, 0
    ret
SYM_FUNC_END(tachyum_expand_key_128)

SYM_FUNC_START(tachyum_expand_key_192)
    pmask       p1, 24
    vect_load   VT1B, m1, A1, 0, 24
    vect_store  VT1B, m1, A0, 0, 24
    keygen_round_192 1 0x01
    keygen_round_192 2 0x02
    keygen_round_192 3 0x04
    keygen_round_192 4 0x08
    keygen_round_192 5 0x10
    keygen_round_192 6 0x20
    keygen_round_192 7 0x40
    keygen_round_192 8 0x80
    vfill       VT0W, p0, 0
    vfill       VT1W, p0, 0
    vfill       VT2W, p0, 0
    ret
SYM_FUNC_END(tachyum_expand_key_192)

SYM_FUNC_START(tachyum_expand_key_256)
    pmask       p1, 32
    vect_load   VT1B, m1, A1, 0, 32
    vect_store  VT1B, m1, A0, 0, 32
    keygen_round_256 1 0x01
    keygen_round_256 2 0x02
    keygen_round_256 3 0x04
    keygen_round_256 4 0x08
    keygen_round_256 5 0x10
    keygen_round_256 6 0x20
    keygen_round_256 7 0x40
    vfill       VT0W, p0, 0
    vfill       VT1W, p0, 0
    vfill       VT2W, p0, 0
    ret
SYM_FUNC_END(tachyum_expand_key_256)

SYM_FUNC_START(tachyum_encrypt_aes128)
    encrypt_prologue
    encrypt_round 1
    encrypt_round 2
    encrypt_round 3
    encrypt_round 4
    encrypt_round 5
    encrypt_round 6
    encrypt_round 7
    encrypt_round 8
    encrypt_round 9
    encrypt_last  10
    encrypt_epilogue
    ret
SYM_FUNC_END(tachyum_encrypt_aes128)

SYM_FUNC_START(tachyum_encrypt_aes192)
    encrypt_prologue
    encrypt_round 1
    encrypt_round 2
    encrypt_round 3
    encrypt_round 4
    encrypt_round 5
    encrypt_round 6
    encrypt_round 7
    encrypt_round 8
    encrypt_round 9
    encrypt_round 10
    encrypt_round 11
    encrypt_last  12
    encrypt_epilogue
    ret
SYM_FUNC_END(tachyum_encrypt_aes192)

SYM_FUNC_START(tachyum_encrypt_aes256)
    encrypt_prologue
    encrypt_round 1
    encrypt_round 2
    encrypt_round 3
    encrypt_round 4
    encrypt_round 5
    encrypt_round 6
    encrypt_round 7
    encrypt_round 8
    encrypt_round 9
    encrypt_round 10
    encrypt_round 11
    encrypt_round 12
    encrypt_round 13
    encrypt_last  14
    encrypt_epilogue
    ret
SYM_FUNC_END(tachyum_encrypt_aes256)

SYM_FUNC_START(tachyum_decrypt_aes128)
    decrypt_prologue
    decrypt_round 1
    decrypt_round 2
    decrypt_round 3
    decrypt_round 4
    decrypt_round 5
    decrypt_round 6
    decrypt_round 7
    decrypt_round 8
    decrypt_round 9
    decrypt_last  10
    decrypt_epilogue
    ret
SYM_FUNC_END(tachyum_decrypt_aes128)

SYM_FUNC_START(tachyum_decrypt_aes192)
    decrypt_prologue
    decrypt_round 1
    decrypt_round 2
    decrypt_round 3
    decrypt_round 4
    decrypt_round 5
    decrypt_round 6
    decrypt_round 7
    decrypt_round 8
    decrypt_round 9
    decrypt_round 10
    decrypt_round 11
    decrypt_last  12
    decrypt_epilogue
    ret
SYM_FUNC_END(tachyum_decrypt_aes192)

SYM_FUNC_START(tachyum_decrypt_aes256)
    decrypt_prologue
    decrypt_round 1
    decrypt_round 2
    decrypt_round 3
    decrypt_round 4
    decrypt_round 5
    decrypt_round 6
    decrypt_round 7
    decrypt_round 8
    decrypt_round 9
    decrypt_round 10
    decrypt_round 11
    decrypt_round 12
    decrypt_round 13
    decrypt_last  14
    decrypt_epilogue
    ret
SYM_FUNC_END(tachyum_decrypt_aes256)

SYM_FUNC_START(tachyum_decrypt_key_128)
    decrypt_key_prolog AES_KEYSIZE_128
    decrypt_key_round 1 AES_KEYSIZE_128
    decrypt_key_round 2 AES_KEYSIZE_128
    decrypt_key_round 3 AES_KEYSIZE_128
    decrypt_key_round 4 AES_KEYSIZE_128
    decrypt_key_round 5 AES_KEYSIZE_128
    decrypt_key_round 6 AES_KEYSIZE_128
    decrypt_key_round 7 AES_KEYSIZE_128
    decrypt_key_round 8 AES_KEYSIZE_128
    decrypt_key_round 9 AES_KEYSIZE_128
    decrypt_key_epilogue 10
    ret
SYM_FUNC_END(tachyum_decrypt_key_128)

SYM_FUNC_START(tachyum_decrypt_key_192)
    decrypt_key_prolog AES_KEYSIZE_192
    decrypt_key_round 1 AES_KEYSIZE_192
    decrypt_key_round 2 AES_KEYSIZE_192
    decrypt_key_round 3 AES_KEYSIZE_192
    decrypt_key_round 4 AES_KEYSIZE_192
    decrypt_key_round 5 AES_KEYSIZE_192
    decrypt_key_round 6 AES_KEYSIZE_192
    decrypt_key_round 7 AES_KEYSIZE_192
    decrypt_key_round 8 AES_KEYSIZE_192
    decrypt_key_round 9 AES_KEYSIZE_192
    decrypt_key_round 10 AES_KEYSIZE_192
    decrypt_key_round 11 AES_KEYSIZE_192
    decrypt_key_epilogue 12
    ret
SYM_FUNC_END(tachyum_decrypt_key_192)

SYM_FUNC_START(tachyum_decrypt_key_256)
    decrypt_key_prolog AES_KEYSIZE_256
    decrypt_key_round 1 AES_KEYSIZE_256
    decrypt_key_round 2 AES_KEYSIZE_256
    decrypt_key_round 3 AES_KEYSIZE_256
    decrypt_key_round 4 AES_KEYSIZE_256
    decrypt_key_round 5 AES_KEYSIZE_256
    decrypt_key_round 6 AES_KEYSIZE_256
    decrypt_key_round 7 AES_KEYSIZE_256
    decrypt_key_round 8 AES_KEYSIZE_256
    decrypt_key_round 9 AES_KEYSIZE_256
    decrypt_key_round 10 AES_KEYSIZE_256
    decrypt_key_round 11 AES_KEYSIZE_256
    decrypt_key_round 12 AES_KEYSIZE_256
    decrypt_key_round 13 AES_KEYSIZE_256
    decrypt_key_epilogue 14
    ret
SYM_FUNC_END(tachyum_decrypt_key_256)
