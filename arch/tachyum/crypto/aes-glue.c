// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Glue code for AES implementation for Tachyum/Prodigy
 *
 * VPU registers are stored/restored per scheduling unit, so the accelerated
 * path must not run in hard/soft interrupt context. This is enforced with
 * crypto_simd_usable(): any call from interrupt context (and, when the crypto
 * self-tests request it, from process context too) falls back to the pure
 * software cipher, which never touches the VPU. That also protects an
 * in-flight process-context computation from being clobbered by a softirq
 * running the same cipher on top of it.
 */

#include <crypto/aes.h>
#include <linux/module.h>
#include <linux/init.h>
#include <linux/types.h>
#include <linux/errno.h>
#include <linux/crypto.h>
#include <asm/byteorder.h>
#include <asm/simd.h>
#include <asm/switch_to.h>
#include <crypto/algapi.h>
#include <crypto/internal/simd.h>
#include <crypto/internal/skcipher.h>
#include <crypto/xts.h>
#include <crypto/gf128mul.h>
#include <crypto/scatterwalk.h>

#include <linux/sched/task_stack.h>
#include <asm/thread_info.h>
#include <asm/fstate.h>

// TODO: disable preemption for no more than MAX_BYTES
// check '/arch/powerpc/crypto/sha256-spe-glue.c'
#define MAX_BYTES 768

struct tachyum_aes_ctx {
	/* VPU-format key schedule consumed by the tachyum_* asm routines */
	struct crypto_aes_ctx keys;
	/* generic software key schedule for the no-SIMD fallback path */
	struct crypto_aes_ctx fallback;
};

extern void tachyum_encrypt_aes128(u8 *out, const u8 *in, u32 *key_enc);
extern void tachyum_decrypt_aes128(u8 *out, const u8 *in, u32 *key_dec);

extern void tachyum_encrypt_aes192(u8 *out, const u8 *in, u32 *key_enc);
extern void tachyum_decrypt_aes192(u8 *out, const u8 *in, u32 *key_dec);

extern void tachyum_encrypt_aes256(u8 *out, const u8 *in, u32 *key_enc);
extern void tachyum_decrypt_aes256(u8 *out, const u8 *in, u32 *key_dec);

extern void tachyum_expand_key_128(u32 *key_enc, const u8 *key);
extern void tachyum_expand_key_192(u32 *key_enc, const u8 *key);
extern void tachyum_expand_key_256(u32 *key_enc, const u8 *key);

extern void tachyum_decrypt_key_128(u32 *key_dec, u32 *key_enc);
extern void tachyum_decrypt_key_192(u32 *key_dec, u32 *key_enc);
extern void tachyum_decrypt_key_256(u32 *key_dec, u32 *key_enc);

static void vpu_begin(void)
{
	preempt_disable();
	enable_kernel_vectors();
}

static void vpu_end(void)
{
	disable_kernel_vectors();
	preempt_enable();
}

static int tachyum_aes_setkey(struct crypto_tfm *tfm, const u8 *in_key,
		unsigned int key_len)
{
	struct tachyum_aes_ctx *ctx = crypto_tfm_ctx(tfm);
	int err;

	/*
	 * Expand the software fallback schedule first; this also validates
	 * key_len, so the VPU switch below only sees the three valid sizes.
	 */
	err = aes_expandkey(&ctx->fallback, in_key, key_len);
	if (err)
		return err;

	vpu_begin();
	switch (key_len) {
	case AES_KEYSIZE_128:
		tachyum_expand_key_128(ctx->keys.key_enc, in_key);
		tachyum_decrypt_key_128(ctx->keys.key_dec, ctx->keys.key_enc);
		break;
	case AES_KEYSIZE_192:
		tachyum_expand_key_192(ctx->keys.key_enc, in_key);
		tachyum_decrypt_key_192(ctx->keys.key_dec, ctx->keys.key_enc);
		break;
	case AES_KEYSIZE_256:
		tachyum_expand_key_256(ctx->keys.key_enc, in_key);
		tachyum_decrypt_key_256(ctx->keys.key_dec, ctx->keys.key_enc);
		break;
	}
	vpu_end();
	ctx->keys.key_length = key_len;

	return 0;
}

static void tachyum_aes_encrypt(struct crypto_tfm *tfm, u8 *out, const u8 *in)
{
	struct tachyum_aes_ctx *ctx = crypto_tfm_ctx(tfm);

	if (!crypto_simd_usable()) {
		aes_encrypt(&ctx->fallback, out, in);
		return;
	}

	vpu_begin();
	switch (ctx->keys.key_length) {
	case AES_KEYSIZE_128:
		tachyum_encrypt_aes128(out, in, ctx->keys.key_enc);
		break;
	case AES_KEYSIZE_192:
		tachyum_encrypt_aes192(out, in, ctx->keys.key_enc);
		break;
	case AES_KEYSIZE_256:
		tachyum_encrypt_aes256(out, in, ctx->keys.key_enc);
		break;
	}
	vpu_end();
}

static void tachyum_aes_decrypt(struct crypto_tfm *tfm, u8 *out, const u8 *in)
{
	struct tachyum_aes_ctx *ctx = crypto_tfm_ctx(tfm);

	if (!crypto_simd_usable()) {
		aes_decrypt(&ctx->fallback, out, in);
		return;
	}

	vpu_begin();
	switch (ctx->keys.key_length) {
	case AES_KEYSIZE_128:
		tachyum_decrypt_aes128(out, in, ctx->keys.key_dec);
		break;
	case AES_KEYSIZE_192:
		tachyum_decrypt_aes192(out, in, ctx->keys.key_dec);
		break;
	case AES_KEYSIZE_256:
		tachyum_decrypt_aes256(out, in, ctx->keys.key_dec);
		break;
	}
	vpu_end();
}

static struct crypto_alg aes_cipher_alg = {
	.cra_name		=	"aes",
	.cra_driver_name	=	"aes-tachyum-spe",
	.cra_priority		=	300,
	.cra_flags		=	CRYPTO_ALG_TYPE_CIPHER,
	.cra_blocksize		=	AES_BLOCK_SIZE,
	.cra_ctxsize		=	sizeof(struct tachyum_aes_ctx),
	.cra_alignmask		=	0,
	.cra_module		=	THIS_MODULE,
	.cra_u			=	{
		.cipher = {
			.cia_min_keysize	=	AES_MIN_KEY_SIZE,
			.cia_max_keysize	=	AES_MAX_KEY_SIZE,
			.cia_setkey		=	tachyum_aes_setkey,
			.cia_encrypt		=	tachyum_aes_encrypt,
			.cia_decrypt		=	tachyum_aes_decrypt
		}
	}
};

static int __init tachyum_aes_mod_init(void)
{
	int err;

	err = crypto_register_alg(&aes_cipher_alg);
	return err;
}

static void __exit tachyum_aes_mod_fini(void)
{
	crypto_unregister_alg(&aes_cipher_alg);
}

module_init(tachyum_aes_mod_init);
module_exit(tachyum_aes_mod_fini);

MODULE_LICENSE("GPL");
//MODULE_DESCRIPTION("AES-ECB/CBC/CTR/XTS, SPE optimized");
MODULE_DESCRIPTION("AES optimized");

MODULE_ALIAS_CRYPTO("aes");
// MODULE_ALIAS_CRYPTO("ecb(aes)");
// MODULE_ALIAS_CRYPTO("cbc(aes)");
// MODULE_ALIAS_CRYPTO("ctr(aes)");
// MODULE_ALIAS_CRYPTO("xts(aes)");
// MODULE_ALIAS_CRYPTO("aes-ppc-spe");
