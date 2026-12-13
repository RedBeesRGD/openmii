#ifndef _BOOT2_H_
#define _BOOT2_H_

#define NAND_ECC_DATA_SIZE	0x40
#define PAGE_SIZE_NO_ECC	0x800
#define NAND_PAGE_SIZE		(PAGE_SIZE_NO_ECC + NAND_ECC_DATA_SIZE)
#define BLOCK_SIZE		64
#define NAND_BLOCK_SIZE		(NAND_PAGE_SIZE * BLOCK_SIZE)

#define BLOCKMAP_SIGNATURE	0x26f29a401ee684cfULL

#define BOOT1_PAGES		47
#define BOOT2_START		1
#define BOOT2_END		7

#define BAD_BLOCK		-13

s32 NANDFlashInit(void);
s32 get_boot1_hash(u8 hash_out[20]);
s32 install_bootmii_boot2(void);

#endif
