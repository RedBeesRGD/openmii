#include <gccore.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>

#include "utils.h"
#include "globals.h"
#include "tests.h"
#include "boot2.h"
#include "3rdparty/gecko.h"
#include "3rdparty/otp.h"
#include "3rdparty/runtimeiospatch.h"

#include "bootmii_loader_boot2.h"

extern u8 console_type;
extern u8 bootmii_status;

#define ALIGN16(x) (((x) + 0x0F) & ~0x0F)
#define BOOT2_MAX_PAGES (BLOCK_SIZE * 2 - 1)
#define BOOT2_MAX_SIZE (BOOT2_MAX_PAGES * PAGE_SIZE_NO_ECC)

typedef struct {
	u64 signature;
	u32 generation;
	u8 blocks[0x40];
} __attribute__((packed)) boot2blockmap;

typedef struct {
	u32 len;
	u32 data_offset;
	u32 certs_len;
	u32 tik_len;
	u32 tmd_len;
	u32 padding[3];
} boot2header;

s32 flash_fd = -1;

static u32 be32(const u8 *p) {
	return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | (u32)p[3];
}

static u64 be64(const u8 *p) {
	return ((u64)be32(p) << 32) | (u64)be32(p + 4);
}

static void wbe16(u8 *p, u16 x) {
	p[0] = (u8)(x >> 8);
	p[1] = (u8)x;
}

static void wbe32(u8 *p, u32 x) {
	p[0] = (u8)(x >> 24);
	p[1] = (u8)(x >> 16);
	p[2] = (u8)(x >> 8);
	p[3] = (u8)x;
}

static void wbe64(u8 *p, u64 x) {
	wbe32(p, (u32)(x >> 32));
	wbe32(p + 4, (u32)x);
}

static u32 rol32(u32 v, int bits) {
	return (v << bits) | (v >> (32 - bits));
}

static void sha1_transform(u32 state[5], const u8 block[64]) {
	u32 w[80];
	u32 a, b, c, d, e, f, k, tmp;
	int i;

	for (i = 0; i < 16; i++)
		w[i] = be32(block + i * 4);
	for (i = 16; i < 80; i++)
		w[i] = rol32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);

	a = state[0];
	b = state[1];
	c = state[2];
	d = state[3];
	e = state[4];

	for (i = 0; i < 80; i++) {
		if (i < 20) {
			f = (b & c) | ((~b) & d);
			k = 0x5A827999;
		} else if (i < 40) {
			f = b ^ c ^ d;
			k = 0x6ED9EBA1;
		} else if (i < 60) {
			f = (b & c) | (b & d) | (c & d);
			k = 0x8F1BBCDC;
		} else {
			f = b ^ c ^ d;
			k = 0xCA62C1D6;
		}
		tmp = rol32(a, 5) + f + e + k + w[i];
		e = d;
		d = c;
		c = rol32(b, 30);
		b = a;
		a = tmp;
	}

	state[0] += a;
	state[1] += b;
	state[2] += c;
	state[3] += d;
	state[4] += e;
}

static void sha1_calc(const u8 *data, u32 len, u8 out[20]) {
	u32 state[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
	u8 tail[128];
	u32 off = 0;
	u32 rem;
	int i;

	while (len - off >= 64) {
		sha1_transform(state, data + off);
		off += 64;
	}

	rem = len - off;
	memset(tail, 0, sizeof(tail));
	memcpy(tail, data + off, rem);
	tail[rem] = 0x80;

	if (rem < 56) {
		wbe64(tail + 56, (u64)len * 8);
		sha1_transform(state, tail);
	} else {
		wbe64(tail + 120, (u64)len * 8);
		sha1_transform(state, tail);
		sha1_transform(state, tail + 64);
	}

	for (i = 0; i < 5; i++)
		wbe32(out + i * 4, state[i]);
}

static const u8 aes_sbox[256] = {
	0x63,0x7c,0x77,0x7b,0xf2,0x6b,0x6f,0xc5,0x30,0x01,0x67,0x2b,0xfe,0xd7,0xab,0x76,
	0xca,0x82,0xc9,0x7d,0xfa,0x59,0x47,0xf0,0xad,0xd4,0xa2,0xaf,0x9c,0xa4,0x72,0xc0,
	0xb7,0xfd,0x93,0x26,0x36,0x3f,0xf7,0xcc,0x34,0xa5,0xe5,0xf1,0x71,0xd8,0x31,0x15,
	0x04,0xc7,0x23,0xc3,0x18,0x96,0x05,0x9a,0x07,0x12,0x80,0xe2,0xeb,0x27,0xb2,0x75,
	0x09,0x83,0x2c,0x1a,0x1b,0x6e,0x5a,0xa0,0x52,0x3b,0xd6,0xb3,0x29,0xe3,0x2f,0x84,
	0x53,0xd1,0x00,0xed,0x20,0xfc,0xb1,0x5b,0x6a,0xcb,0xbe,0x39,0x4a,0x4c,0x58,0xcf,
	0xd0,0xef,0xaa,0xfb,0x43,0x4d,0x33,0x85,0x45,0xf9,0x02,0x7f,0x50,0x3c,0x9f,0xa8,
	0x51,0xa3,0x40,0x8f,0x92,0x9d,0x38,0xf5,0xbc,0xb6,0xda,0x21,0x10,0xff,0xf3,0xd2,
	0xcd,0x0c,0x13,0xec,0x5f,0x97,0x44,0x17,0xc4,0xa7,0x7e,0x3d,0x64,0x5d,0x19,0x73,
	0x60,0x81,0x4f,0xdc,0x22,0x2a,0x90,0x88,0x46,0xee,0xb8,0x14,0xde,0x5e,0x0b,0xdb,
	0xe0,0x32,0x3a,0x0a,0x49,0x06,0x24,0x5c,0xc2,0xd3,0xac,0x62,0x91,0x95,0xe4,0x79,
	0xe7,0xc8,0x37,0x6d,0x8d,0xd5,0x4e,0xa9,0x6c,0x56,0xf4,0xea,0x65,0x7a,0xae,0x08,
	0xba,0x78,0x25,0x2e,0x1c,0xa6,0xb4,0xc6,0xe8,0xdd,0x74,0x1f,0x4b,0xbd,0x8b,0x8a,
	0x70,0x3e,0xb5,0x66,0x48,0x03,0xf6,0x0e,0x61,0x35,0x57,0xb9,0x86,0xc1,0x1d,0x9e,
	0xe1,0xf8,0x98,0x11,0x69,0xd9,0x8e,0x94,0x9b,0x1e,0x87,0xe9,0xce,0x55,0x28,0xdf,
	0x8c,0xa1,0x89,0x0d,0xbf,0xe6,0x42,0x68,0x41,0x99,0x2d,0x0f,0xb0,0x54,0xbb,0x16
};

static const u8 aes_rsbox[256] = {
	0x52,0x09,0x6a,0xd5,0x30,0x36,0xa5,0x38,0xbf,0x40,0xa3,0x9e,0x81,0xf3,0xd7,0xfb,
	0x7c,0xe3,0x39,0x82,0x9b,0x2f,0xff,0x87,0x34,0x8e,0x43,0x44,0xc4,0xde,0xe9,0xcb,
	0x54,0x7b,0x94,0x32,0xa6,0xc2,0x23,0x3d,0xee,0x4c,0x95,0x0b,0x42,0xfa,0xc3,0x4e,
	0x08,0x2e,0xa1,0x66,0x28,0xd9,0x24,0xb2,0x76,0x5b,0xa2,0x49,0x6d,0x8b,0xd1,0x25,
	0x72,0xf8,0xf6,0x64,0x86,0x68,0x98,0x16,0xd4,0xa4,0x5c,0xcc,0x5d,0x65,0xb6,0x92,
	0x6c,0x70,0x48,0x50,0xfd,0xed,0xb9,0xda,0x5e,0x15,0x46,0x57,0xa7,0x8d,0x9d,0x84,
	0x90,0xd8,0xab,0x00,0x8c,0xbc,0xd3,0x0a,0xf7,0xe4,0x58,0x05,0xb8,0xb3,0x45,0x06,
	0xd0,0x2c,0x1e,0x8f,0xca,0x3f,0x0f,0x02,0xc1,0xaf,0xbd,0x03,0x01,0x13,0x8a,0x6b,
	0x3a,0x91,0x11,0x41,0x4f,0x67,0xdc,0xea,0x97,0xf2,0xcf,0xce,0xf0,0xb4,0xe6,0x73,
	0x96,0xac,0x74,0x22,0xe7,0xad,0x35,0x85,0xe2,0xf9,0x37,0xe8,0x1c,0x75,0xdf,0x6e,
	0x47,0xf1,0x1a,0x71,0x1d,0x29,0xc5,0x89,0x6f,0xb7,0x62,0x0e,0xaa,0x18,0xbe,0x1b,
	0xfc,0x56,0x3e,0x4b,0xc6,0xd2,0x79,0x20,0x9a,0xdb,0xc0,0xfe,0x78,0xcd,0x5a,0xf4,
	0x1f,0xdd,0xa8,0x33,0x88,0x07,0xc7,0x31,0xb1,0x12,0x10,0x59,0x27,0x80,0xec,0x5f,
	0x60,0x51,0x7f,0xa9,0x19,0xb5,0x4a,0x0d,0x2d,0xe5,0x7a,0x9f,0x93,0xc9,0x9c,0xef,
	0xa0,0xe0,0x3b,0x4d,0xae,0x2a,0xf5,0xb0,0xc8,0xeb,0xbb,0x3c,0x83,0x53,0x99,0x61,
	0x17,0x2b,0x04,0x7e,0xba,0x77,0xd6,0x26,0xe1,0x69,0x14,0x63,0x55,0x21,0x0c,0x7d
};

static const u8 aes_rcon[11] = {
	0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1b, 0x36
};

static u8 aes_xtime(u8 x) {
	return (u8)((x << 1) ^ ((x & 0x80) ? 0x1b : 0x00));
}

static u8 aes_mul(u8 a, u8 b) {
	u8 r = 0;
	while (b) {
		if (b & 1) r ^= a;
		a = aes_xtime(a);
		b >>= 1;
	}
	return r;
}

static void aes_key_expand(const u8 key[16], u8 rk[176]) {
	int i;
	memcpy(rk, key, 16);
	for (i = 4; i < 44; i++) {
		u8 t[4];
		memcpy(t, rk + (i - 1) * 4, 4);
		if ((i & 3) == 0) {
			u8 tmp = t[0];
			t[0] = aes_sbox[t[1]] ^ aes_rcon[i >> 2];
			t[1] = aes_sbox[t[2]];
			t[2] = aes_sbox[t[3]];
			t[3] = aes_sbox[tmp];
		}
		rk[i * 4 + 0] = rk[(i - 4) * 4 + 0] ^ t[0];
		rk[i * 4 + 1] = rk[(i - 4) * 4 + 1] ^ t[1];
		rk[i * 4 + 2] = rk[(i - 4) * 4 + 2] ^ t[2];
		rk[i * 4 + 3] = rk[(i - 4) * 4 + 3] ^ t[3];
	}
}

static void aes_add_rk(u8 s[16], const u8 *rk) {
	int i;
	for (i = 0; i < 16; i++) s[i] ^= rk[i];
}

static void aes_enc_block(const u8 rk[176], u8 s[16]) {
	int r, i;
	aes_add_rk(s, rk);
	for (r = 1; r <= 10; r++) {
		u8 t;
		for (i = 0; i < 16; i++) s[i] = aes_sbox[s[i]];
		t = s[1]; s[1] = s[5]; s[5] = s[9]; s[9] = s[13]; s[13] = t;
		t = s[2]; s[2] = s[10]; s[10] = t; t = s[6]; s[6] = s[14]; s[14] = t;
		t = s[15]; s[15] = s[11]; s[11] = s[7]; s[7] = s[3]; s[3] = t;
		if (r < 10) {
			for (i = 0; i < 16; i += 4) {
				u8 a0 = s[i], a1 = s[i+1], a2 = s[i+2], a3 = s[i+3];
				u8 x = a0 ^ a1 ^ a2 ^ a3;
				s[i+0] ^= x ^ aes_xtime(a0 ^ a1);
				s[i+1] ^= x ^ aes_xtime(a1 ^ a2);
				s[i+2] ^= x ^ aes_xtime(a2 ^ a3);
				s[i+3] ^= x ^ aes_xtime(a3 ^ a0);
			}
		}
		aes_add_rk(s, rk + r * 16);
	}
}

static void aes_dec_block(const u8 rk[176], u8 s[16]) {
	int r, i;
	aes_add_rk(s, rk + 160);
	for (r = 9; r >= 0; r--) {
		u8 t;
		t = s[13]; s[13] = s[9]; s[9] = s[5]; s[5] = s[1]; s[1] = t;
		t = s[2]; s[2] = s[10]; s[10] = t; t = s[6]; s[6] = s[14]; s[14] = t;
		t = s[3]; s[3] = s[7]; s[7] = s[11]; s[11] = s[15]; s[15] = t;
		for (i = 0; i < 16; i++) s[i] = aes_rsbox[s[i]];
		aes_add_rk(s, rk + r * 16);
		if (r > 0) {
			for (i = 0; i < 16; i += 4) {
				u8 a0 = s[i], a1 = s[i+1], a2 = s[i+2], a3 = s[i+3];
				s[i+0] = aes_mul(a0, 0x0e) ^ aes_mul(a1, 0x0b) ^ aes_mul(a2, 0x0d) ^ aes_mul(a3, 0x09);
				s[i+1] = aes_mul(a0, 0x09) ^ aes_mul(a1, 0x0e) ^ aes_mul(a2, 0x0b) ^ aes_mul(a3, 0x0d);
				s[i+2] = aes_mul(a0, 0x0d) ^ aes_mul(a1, 0x09) ^ aes_mul(a2, 0x0e) ^ aes_mul(a3, 0x0b);
				s[i+3] = aes_mul(a0, 0x0b) ^ aes_mul(a1, 0x0d) ^ aes_mul(a2, 0x09) ^ aes_mul(a3, 0x0e);
			}
		}
	}
}

static void aes_cbc_encrypt(const u8 key[16], const u8 iv_in[16], const u8 *in, u8 *out, u32 len) {
	u8 rk[176], iv[16], blk[16];
	u32 off;
	int i;

	aes_key_expand(key, rk);
	memcpy(iv, iv_in, 16);

	for (off = 0; off < len; off += 16) {
		for (i = 0; i < 16; i++) blk[i] = in[off + i] ^ iv[i];
		aes_enc_block(rk, blk);
		memcpy(out + off, blk, 16);
		memcpy(iv, blk, 16);
	}
}

static void aes_cbc_decrypt(const u8 key[16], const u8 iv_in[16], const u8 *in, u8 *out, u32 len) {
	u8 rk[176], iv[16], blk[16], next_iv[16];
	u32 off;
	int i;

	aes_key_expand(key, rk);
	memcpy(iv, iv_in, 16);

	for (off = 0; off < len; off += 16) {
		memcpy(next_iv, in + off, 16);
		memcpy(blk, in + off, 16);
		aes_dec_block(rk, blk);
		for (i = 0; i < 16; i++) out[off + i] = blk[i] ^ iv[i];
		memcpy(iv, next_iv, 16);
	}
}

static u8 parity8(u8 v) {
	v ^= v >> 4;
	v ^= v >> 2;
	v ^= v >> 1;
	return v & 1;
}

static void calc_ecc_512(const u8 *data, u8 *ecc) {
	u32 a = 0, b = 0;
	u32 i;
	int bit, j;

	for (i = 0; i < 512; i++) {
		u8 v = data[i];
		for (bit = 0; bit < 8; bit++) {
			if (v & (1 << bit)) {
				a ^= (u32)(((bit & 1) ^ 1) << 0);
				b ^= (u32)((bit & 1) << 0);
				a ^= (u32)((((bit >> 1) & 1) ^ 1) << 1);
				b ^= (u32)(((bit >> 1) & 1) << 1);
				a ^= (u32)((((bit >> 2) & 1) ^ 1) << 2);
				b ^= (u32)(((bit >> 2) & 1) << 2);
			}
		}
		if (parity8(v)) {
			for (j = 0; j < 9; j++) {
				if ((i >> j) & 1)
					b ^= (1u << (3 + j));
				else
					a ^= (1u << (3 + j));
			}
		}
	}

	ecc[0] = (u8)(a & 0xFF);
	ecc[1] = (u8)((a >> 8) & 0x0F);
	ecc[2] = (u8)(b & 0xFF);
	ecc[3] = (u8)((b >> 8) & 0x0F);
}

static void build_page_with_ecc(const u8 *data, u8 *page_out) {
	int i;
	memcpy(page_out, data, PAGE_SIZE_NO_ECC);
	memset(page_out + PAGE_SIZE_NO_ECC, 0, NAND_ECC_DATA_SIZE);
	page_out[PAGE_SIZE_NO_ECC] = 0xFF;
	for (i = 0; i < 4; i++)
		calc_ecc_512(data + i * 512, page_out + PAGE_SIZE_NO_ECC + 0x30 + i * 4);
}

s32 NANDFlashInit(void) {
	flash_fd = IOS_Open("/dev/flash", IPC_OPEN_RW);
	if (flash_fd < 0)
		return flash_fd;
	return 0;
}

static s32 __isBlockBad(int blockno) {
	s32 rv;

	rv = IOS_Seek(flash_fd, blockno * BLOCK_SIZE, 0);
	if (rv < 0)
		return 1;

	rv = IOS_Ioctl(flash_fd, 4, NULL, 0, NULL, 0);
	return (rv == BAD_BLOCK);
}

static s32 __eraseBlock(int blockno) {
	s32 rv;

	rv = IOS_Seek(flash_fd, blockno * BLOCK_SIZE, 0);
	if (rv < 0)
		return SEEK_ERROR;

	rv = IOS_Ioctl(flash_fd, 4, NULL, 0, NULL, 0);
	if (rv == BAD_BLOCK)
		return BAD_BLOCK;

	rv = IOS_Ioctl(flash_fd, 3, NULL, 0, NULL, 0);
	if (rv < 0)
		return ERASE_ERROR;

	return 0;
}

static s32 __readPage(u8 *data, int pageno) {
	static u8 buffer[NAND_PAGE_SIZE] ALIGNED(32);
	s32 rv;

	rv = IOS_Seek(flash_fd, pageno, 0);
	if (rv < 0)
		return SEEK_ERROR;

	rv = IOS_Read(flash_fd, buffer, (u32)NAND_PAGE_SIZE);
	memcpy(data, buffer, NAND_PAGE_SIZE);
	return rv;
}

static s32 __writePageVerify(const u8 *data, int pageno) {
	static u8 wr_buf[NAND_PAGE_SIZE] ALIGNED(32);
	static u8 rd_buf[NAND_PAGE_SIZE] ALIGNED(32);
	s32 rv;

	build_page_with_ecc(data, wr_buf);

	rv = IOS_Seek(flash_fd, pageno, 0);
	if (rv < 0)
		return SEEK_ERROR;

	rv = IOS_Write(flash_fd, wr_buf, (u32)NAND_PAGE_SIZE);
	if (rv < 0)
		return rv;

	rv = IOS_Seek(flash_fd, pageno, 0);
	if (rv < 0)
		return SEEK_ERROR;

	rv = IOS_Read(flash_fd, rd_buf, (u32)NAND_PAGE_SIZE);
	if (rv < 0)
		return rv;

	if (memcmp(wr_buf, rd_buf, PAGE_SIZE_NO_ECC) != 0 ||
	    memcmp(wr_buf + PAGE_SIZE_NO_ECC + 0x30, rd_buf + PAGE_SIZE_NO_ECC + 0x30, 16) != 0)
		return -20;

	return 0;
}

static int find_valid_map(const u8 *page_data) {
	const u8 *m0 = page_data;
	const u8 *m1 = page_data + sizeof(boot2blockmap);
	const u8 *m2 = page_data + sizeof(boot2blockmap) * 2;

	if (be64(m0) == BLOCKMAP_SIGNATURE) {
		if (memcmp(m0, m1, sizeof(boot2blockmap)) == 0)
			return 0;
		if (memcmp(m0, m2, sizeof(boot2blockmap)) == 0)
			return 0;
	}
	if (be64(m1) == BLOCKMAP_SIGNATURE) {
		if (memcmp(m1, m2, sizeof(boot2blockmap)) == 0)
			return 1;
	}
	return -1;
}

static s32 read_boot2_copy(int b0, int b1, u8 *out_buf, boot2header *hdr_out,
			   u8 title_key_out[16], u8 content_iv_out[16],
			   u8 **elf_out, u32 *elf_len_out, u8 *dec_buf) {
	u8 page[NAND_PAGE_SIZE];
	u8 common_key[16];
	u8 iv[16];
	u8 hash[20];
	u32 pages_read = 0;
	u32 need_pages, p;
	u32 content_size, enc_size;
	u32 orig_hdrlen, orig_ldrlen, orig_elflen;
	const u8 *tik, *tmd_ptr;
	static const u8 elf_magic[9] = { 0x7F, 'E', 'L', 'F', 0x01, 0x02, 0x01, 0x61, 0x01 };

	if (__readPage(page, b0 * BLOCK_SIZE) < 0)
		return -1;
	memcpy(out_buf, page, PAGE_SIZE_NO_ECC);
	pages_read = 1;

	hdr_out->len = be32(out_buf + 0x00);
	hdr_out->data_offset = be32(out_buf + 0x04);
	hdr_out->certs_len = be32(out_buf + 0x08);
	hdr_out->tik_len = be32(out_buf + 0x0C);
	hdr_out->tmd_len = be32(out_buf + 0x10);

	if (hdr_out->len != 0x20 || hdr_out->tik_len != 0x2A4 || hdr_out->tmd_len != 0x208)
		return -2;
	if (hdr_out->certs_len == 0 || hdr_out->data_offset < hdr_out->len + hdr_out->certs_len + hdr_out->tik_len + hdr_out->tmd_len)
		return -2;
	if (hdr_out->data_offset > BOOT2_MAX_SIZE)
		return -2;

	need_pages = (hdr_out->data_offset + PAGE_SIZE_NO_ECC - 1) / PAGE_SIZE_NO_ECC;
	while (pages_read < need_pages) {
		int pno = (pages_read < BLOCK_SIZE) ? (b0 * BLOCK_SIZE + (int)pages_read)
						    : (b1 * BLOCK_SIZE + (int)(pages_read - BLOCK_SIZE));
		if (__readPage(page, pno) < 0)
			return -3;
		memcpy(out_buf + pages_read * PAGE_SIZE_NO_ECC, page, PAGE_SIZE_NO_ECC);
		pages_read++;
	}

	tik = out_buf + hdr_out->len + hdr_out->certs_len;
	tmd_ptr = tik + hdr_out->tik_len;

	content_size = (u32)be64(tmd_ptr + 0x1EC);
	enc_size = ALIGN16(content_size);
	if (content_size < 0x10 || hdr_out->data_offset + enc_size > BOOT2_MAX_SIZE)
		return -4;

	need_pages = (hdr_out->data_offset + enc_size + PAGE_SIZE_NO_ECC - 1) / PAGE_SIZE_NO_ECC;
	if (need_pages > BOOT2_MAX_PAGES)
		return -4;

	for (p = pages_read; p < need_pages; p++) {
		int pno = (p < BLOCK_SIZE) ? (b0 * BLOCK_SIZE + (int)p)
					   : (b1 * BLOCK_SIZE + (int)(p - BLOCK_SIZE));
		if (__readPage(page, pno) < 0)
			return -5;
		memcpy(out_buf + p * PAGE_SIZE_NO_ECC, page, PAGE_SIZE_NO_ECC);
	}

	otp_read(common_key, 0x14, 0x10);
	memset(iv, 0, sizeof(iv));
	memcpy(iv, tik + 0x1DC, 8);
	aes_cbc_decrypt(common_key, iv, tik + 0x1BF, title_key_out, 16);

	memset(content_iv_out, 0, 16);
	memcpy(content_iv_out, tmd_ptr + 0x1E8, 2);
	aes_cbc_decrypt(title_key_out, content_iv_out, out_buf + hdr_out->data_offset, dec_buf, enc_size);

	sha1_calc(dec_buf, content_size, hash);
	if (memcmp(hash, tmd_ptr + 0x1F4, 20) != 0)
		return -6;

	orig_hdrlen = be32(dec_buf + 0);
	orig_ldrlen = be32(dec_buf + 4);
	orig_elflen = be32(dec_buf + 8);

	if (orig_hdrlen < 0x10 || orig_elflen < sizeof(elf_magic))
		return -7;
	if (orig_hdrlen + orig_ldrlen + orig_elflen > content_size)
		return -7;
	if (memcmp(dec_buf + orig_hdrlen + orig_ldrlen, elf_magic, sizeof(elf_magic)) != 0)
		return -8;

	*elf_out = dec_buf + orig_hdrlen + orig_ldrlen;
	*elf_len_out = orig_elflen;
	return 0;
}

static s32 fakesign_tmd(u8 *tmd_ptr, u32 tmd_len) {
	u8 hash[20];
	u32 i;

	memset(tmd_ptr + 0x04, 0, 256);
	memset(tmd_ptr + 0x1AE, 0, 12);
	wbe16(tmd_ptr + 0x1E2, 0);

	for (i = 0; i < 65536; i++) {
		wbe16(tmd_ptr + 0x1B0, (u16)i);
		sha1_calc(tmd_ptr + 0x140, tmd_len - 0x140, hash);
		if (hash[0] == 0x00)
			return 0;
	}
	return -1;
}

s32 get_boot1_hash(u8 hash_out[20]) {
	static const u8 boot1_key[16] = {
		0x92, 0x58, 0xA7, 0x52, 0x64, 0x96, 0x0D, 0x82,
		0x67, 0x6F, 0x90, 0x44, 0x56, 0x88, 0x2A, 0x73
	};
	u32 state[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
	u8 rk[176];
	u8 iv[16];
	u8 next_iv[16];
	u8 page[NAND_PAGE_SIZE];
	int p, i;
	u32 off;

	if (flash_fd < 0)
		return -1;

	aes_key_expand(boot1_key, rk);
	memset(iv, 0, sizeof(iv));

	for (p = 0; p < BOOT1_PAGES; p++) {
		if (__readPage(page, p) < 0)
			return -2;

		for (off = 0; off < PAGE_SIZE_NO_ECC; off += 16) {
			memcpy(next_iv, page + off, 16);
			aes_dec_block(rk, page + off);
			for (i = 0; i < 16; i++)
				page[off + i] ^= iv[i];
			memcpy(iv, next_iv, 16);
		}

		for (off = 0; off < PAGE_SIZE_NO_ECC; off += 64)
			sha1_transform(state, page + off);
	}

	for (i = 0; i < 5; i++)
		wbe32(hash_out + i * 4, state[i]);

	return 0;
}

s32 install_bootmii_boot2(void) {
	s32 ret = 0;
	int block, i;
	u8 phys_bad[8];
	int good_blocks[8];
	int num_good = 0;
	int active_asc[8], active_desc[8];
	int num_active = 0;
	int found_map = 0;
	u32 best_gen = 0;
	u8 best_map[sizeof(boot2blockmap)];
	u8 new_map[sizeof(boot2blockmap)];
	u8 page[NAND_PAGE_SIZE];
	u8 *orig_buf = NULL;
	u8 *dec_buf = NULL;
	u8 *new_plain = NULL;
	u8 *new_buf = NULL;
	boot2header hdr;
	u8 orig_title_key[16];
	u8 orig_content_iv[16];
	u8 new_hash[20];
	u8 *orig_elf = NULL;
	u32 orig_elflen = 0;
	u32 bm_hdrlen, bm_ldrlen, bm_copy_len;
	u32 new_content_size, new_enc_size, total_bytes, total_pages;
	u8 *tmd_ptr;
	int target[2];
	int backup_valid = 0;

	if (flash_fd < 0)
		return -1;

	if ((console_type != CONSOLE_RETAIL) && (console_type != CONSOLE_DEVEL))
		return -19;

	if (bootmii_status != BOOTMII_YES)
		return -19;

	if (bootmii_loader_boot2_size < 0x10)
		return MISSING_FILE;

	bm_hdrlen = be32(bootmii_loader_boot2 + 0);
	bm_ldrlen = be32(bootmii_loader_boot2 + 4);
	if (bm_hdrlen < 0x10 || bm_hdrlen > (u32)bootmii_loader_boot2_size)
		return MISSING_FILE;

	memset(phys_bad, 0, sizeof(phys_bad));
	for (block = BOOT2_START; block <= BOOT2_END; block++) {
		if (__isBlockBad(block)) {
			phys_bad[block] = 1;
			gecko_printf(" [!] Block %d is bad\n", block);
		} else {
			good_blocks[num_good++] = block;
		}
	}

	if (num_good < 4) {
		gecko_printf(" [!] Not enough good boot2 blocks (%d)\n", num_good);
		return -11;
	}

	Disable_FlashECCCheck();
	for (block = BOOT2_START; block <= BOOT2_END; block++) {
		int mapno;
		if (phys_bad[block])
			continue;
		__readPage(page, (block + 1) * BLOCK_SIZE - 1);
		mapno = find_valid_map(page);
		if (mapno >= 0) {
			const u8 *m = page + mapno * sizeof(boot2blockmap);
			u32 gen = be32(m + 8);
			gecko_printf(" [+] Found blockmap in block %d (gen %u)\n", block, gen);
			if (!found_map || gen >= best_gen) {
				memcpy(best_map, m, sizeof(boot2blockmap));
				best_gen = gen;
				found_map = 1;
			}
		}
	}
	Enable_FlashECCCheck();

	if (!found_map || best_gen == 0xFFFFFFFF) {
		gecko_printf(" [!] No valid boot2 blockmap found\n");
		return -10;
	}

	for (block = BOOT2_START; block <= BOOT2_END; block++) {
		if (!phys_bad[block] && best_map[12 + block] == 0x00)
			active_asc[num_active++] = block;
	}
	for (i = 0; i < num_active; i++)
		active_desc[i] = active_asc[num_active - 1 - i];

	if (num_active < 2) {
		gecko_printf(" [!] Not enough active boot2 blocks (%d)\n", num_active);
		return -12;
	}

	orig_buf = (u8 *)memalign(32, BOOT2_MAX_SIZE);
	dec_buf = (u8 *)memalign(32, BOOT2_MAX_SIZE);
	new_plain = (u8 *)memalign(32, BOOT2_MAX_SIZE);
	new_buf = (u8 *)memalign(32, BOOT2_MAX_SIZE);
	if (!orig_buf || !dec_buf || !new_plain || !new_buf) {
		ret = -14;
		goto out;
	}

	ret = read_boot2_copy(active_desc[0], active_desc[1], orig_buf, &hdr,
			      orig_title_key, orig_content_iv, &orig_elf, &orig_elflen, dec_buf);
	if (ret == 0) {
		backup_valid = 1;
	} else {
		gecko_printf(" [!] Backup boot2 read failed (%d), trying primary\n", ret);
		ret = read_boot2_copy(active_asc[0], active_asc[1], orig_buf, &hdr,
				      orig_title_key, orig_content_iv, &orig_elf, &orig_elflen, dec_buf);
		if (ret < 0) {
			gecko_printf(" [!] Primary boot2 read failed (%d)\n", ret);
			goto out;
		}
	}

	new_content_size = bm_hdrlen + bm_ldrlen + orig_elflen;
	new_enc_size = ALIGN16(new_content_size);

	if (new_enc_size > BOOT2_MAX_SIZE) {
		gecko_printf(" [!] Combined boot2 too large (%u bytes)\n", new_enc_size);
		ret = -15;
		goto out;
	}

	memset(new_plain, 0, new_enc_size);
	memcpy(new_plain, bootmii_loader_boot2, bm_hdrlen);
	wbe32(new_plain + 0, bm_hdrlen);
	wbe32(new_plain + 4, bm_ldrlen);
	wbe32(new_plain + 8, orig_elflen);
	wbe32(new_plain + 12, 0);

	bm_copy_len = (u32)bootmii_loader_boot2_size - bm_hdrlen;
	if (bm_copy_len > bm_ldrlen)
		bm_copy_len = bm_ldrlen;
	memcpy(new_plain + bm_hdrlen, bootmii_loader_boot2 + bm_hdrlen, bm_copy_len);
	memcpy(new_plain + bm_hdrlen + bm_ldrlen, orig_elf, orig_elflen);

	sha1_calc(new_plain, new_content_size, new_hash);

	total_bytes = hdr.data_offset + new_enc_size;
	if (total_bytes > BOOT2_MAX_SIZE) {
		gecko_printf(" [!] Combined boot2 too large (%u bytes)\n", total_bytes);
		ret = -15;
		goto out;
	}

	memset(new_buf, 0, BOOT2_MAX_SIZE);
	memcpy(new_buf, orig_buf, hdr.data_offset);
	tmd_ptr = new_buf + hdr.len + hdr.certs_len + hdr.tik_len;
	wbe64(tmd_ptr + 0x1EC, (u64)new_content_size);
	memcpy(tmd_ptr + 0x1F4, new_hash, 20);
	if (fakesign_tmd(tmd_ptr, hdr.tmd_len) < 0) {
		gecko_printf(" [!] Failed to fakesign boot2 TMD\n");
		ret = -16;
		goto out;
	}

	aes_cbc_encrypt(orig_title_key, orig_content_iv, new_plain, new_buf + hdr.data_offset, new_enc_size);

	aes_cbc_decrypt(orig_title_key, orig_content_iv, new_buf + hdr.data_offset, dec_buf, new_enc_size);
	sha1_calc(dec_buf, new_content_size, page);
	if (memcmp(page, new_hash, 20) != 0) {
		gecko_printf(" [!] Self-check failed\n");
		ret = -17;
		goto out;
	}

	if (num_good >= 6) {
		target[0] = good_blocks[2];
		target[1] = good_blocks[3];
	} else if (backup_valid) {
		target[0] = good_blocks[0];
		target[1] = good_blocks[1];
	} else {
		gecko_printf(" [!] Refusing to overwrite sole valid boot2 copy\n");
		ret = -18;
		goto out;
	}

	wbe64(new_map + 0, BLOCKMAP_SIGNATURE);
	wbe32(new_map + 8, best_gen + 1);
	memset(new_map + 12, 0x01, 0x40);
	for (block = target[0]; block <= BOOT2_END; block++) {
		if (!phys_bad[block])
			new_map[12 + block] = 0x00;
	}

	gecko_printf(" [+] Flashing BootMii/boot2 to blocks %d and %d (gen %u)...\n",
		     target[0], target[1], best_gen + 1);

	ret = __eraseBlock(target[1]);
	if (ret < 0)
		goto out;

	ret = __eraseBlock(target[0]);
	if (ret < 0)
		goto out;

	total_pages = (total_bytes + PAGE_SIZE_NO_ECC - 1) / PAGE_SIZE_NO_ECC;
	for (i = 0; i < (int)total_pages; i++) {
		int pno = (i < BLOCK_SIZE) ? (target[0] * BLOCK_SIZE + i)
					   : (target[1] * BLOCK_SIZE + (i - BLOCK_SIZE));
		ret = __writePageVerify(new_buf + (u32)i * PAGE_SIZE_NO_ECC, pno);
		if (ret < 0) {
			gecko_printf(" [!] Write/verify failed at page %d (%d)\n", pno, ret);
			__eraseBlock(target[1]);
			__eraseBlock(target[0]);
			goto out;
		}
	}

	memset(page, 0, PAGE_SIZE_NO_ECC);
	memcpy(page, new_map, sizeof(boot2blockmap));
	memcpy(page + sizeof(boot2blockmap), new_map, sizeof(boot2blockmap));
	memcpy(page + sizeof(boot2blockmap) * 2, new_map, sizeof(boot2blockmap));

	ret = __writePageVerify(page, target[1] * BLOCK_SIZE + (BLOCK_SIZE - 1));
	if (ret < 0) {
		gecko_printf(" [!] Blockmap write/verify failed (%d)\n", ret);
		__eraseBlock(target[1]);
		__eraseBlock(target[0]);
		goto out;
	}

	ret = 0;

out:
	free(orig_buf);
	free(dec_buf);
	free(new_plain);
	free(new_buf);
	return ret;
}
