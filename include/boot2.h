#ifndef _BOOT2_H_
#define _BOOT2_H_

/* [nitr8]: Added - used for calculation of the ECC data in a NAND block */
#define NAND_ECC_DATA_SIZE	0x40

/* [nitr8]: Moved here */
#define PAGE_SIZE_NO_ECC	0x800
#define NAND_PAGE_SIZE		(PAGE_SIZE_NO_ECC + NAND_ECC_DATA_SIZE)
#define NAND_BLOCK_SIZE		(NAND_PAGE_SIZE * 64)

/* [nitr8]: Added - used for calculation of the ECC data in a NAND block */
#define ECC_BUFFER_ALLOC	(NAND_ECC_DATA_SIZE + 32)

/* [nitr8]: Added - used for calculation of the ECC data in a NAND block */
#define NAND_ECC_OK		0
#define NAND_ECC_CORRECTED	1
#define NAND_ECC_UNCORRECTABLE	-1

/* [nitr8]: Added - used for calculation of the ECC data in a NAND block */
#define BLOCKMAP_SIGNATURE	0x26f29a401ee684cfULL

/* [nitr8]: With SDBoot being "installed" in NAND block 1, mark blocks 1 and 2 as "INVALID"
	    by skipping them as that would end up in running into an endless loop due to MINI
	    (as of BootMii) recognizing those as VALID blocks and MINI then trying to use them
	    as a boot2 copy for further booting. Block 2 is deactivated here as well due to boot2
	    (because of it's size) ALWAYS using "paired" blocks (like 1 & 2, 3 & 4, 7 & 6...). */
/* #define BOOT2_START		1 */
#define BOOT2_START		3

#define BOOT2_END		7

#define BAD_BLOCK           -13


/* [nitr8]: Added - used for calculation of the ECC data in a NAND block */
#define BLOCK_SIZE		64

s32 NANDFlashInit(void);
s32 install_bootmii_boot2_r();
s32 install_bootmii_boot2_d();

#endif