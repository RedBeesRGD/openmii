#include <gccore.h>
#include <stdlib.h>
#include <wiiuse/wpad.h>
#include <string.h>

#include "utils.h"
#include "globals.h"
#include "tests.h"
#include "boot2.h"
#include "3rdparty/gecko.h"

#include "bootmii_blocks_r.h"
#include "bootmii_blocks_d.h"

#define BOOT2_FULL_FLASH_START 1
#define BOOT2_FULL_FLASH_END 7

s32 flash_fd = -1;

s32 NANDFlashInit(void)
{
	flash_fd = IOS_Open("/dev/flash", IPC_OPEN_RW);

	if (flash_fd < 0)
		return flash_fd;

	return 0;
}

static s32 __isBlockBad(void)
{
	s32 rv;

	rv = IOS_Ioctl(flash_fd, 4, NULL, 0, NULL, 0); /* Is this block bad? */

	return (rv == BAD_BLOCK);
}

static s32 __eraseBlock(int blockno)
{
	int rv;
		
	rv = IOS_Seek(flash_fd, blockno * BLOCK_SIZE, 0);

	if (rv < 0)
		return SEEK_ERROR;

	if(__isBlockBad())
		return BAD_BLOCK;
	
	rv = IOS_Ioctl(flash_fd, 3, NULL, 0, NULL, 0); /* Erase block */

	if(rv < 0)
		return ERASE_ERROR;
	
	return 0;
}

static s32 __isPageEmpty(u8* data)
{
	u8 emptyPage[NAND_PAGE_SIZE];

	memset(emptyPage, 0xFF, NAND_PAGE_SIZE);
	
	return (!memcmp(data, emptyPage, NAND_PAGE_SIZE));
}

static s32 __flashPage(u8* data, int pageno)
{
	static unsigned char buffer[NAND_PAGE_SIZE] ALIGNED(32);
	
	/* [nitr8]: warning: unused variable
	int rv; */
	
	if(__isPageEmpty(data))
		return 0;

	memcpy(buffer, data, NAND_PAGE_SIZE);
	
	IOS_Seek(flash_fd, pageno, 0);
	IOS_Write(flash_fd, buffer, (u32) NAND_PAGE_SIZE);
	
	return 0;
}

static s32 __flashBlock(u8* data, int blockno)
{
	/* [nitr8]: error: 'for' loop initial declarations are only allowed in C99 mode */
	int pg;
	int rv;
	u8* nandPage;

	/* [nitr8]: with allocating memory right here and then returning
		    due to the call to "__eraseBlock()" failing,
		    we get a MEMORY LEAK because we never reach the call
		    to "free()" */
	/* nandPage = (u8*)malloc(NAND_PAGE_SIZE); */
	
	rv = __eraseBlock(blockno);

	if(rv < 0)
		return rv;

	/* [nitr8]: moved down here */
	nandPage = (u8*)malloc(NAND_PAGE_SIZE);

	/* [nitr8]: error: 'for' loop initial declarations are only allowed in C99 mode
	for(int pg = 0; pg < 64; pg++){ */
	for(pg = 0; pg < BLOCK_SIZE; pg++)
	{
		memcpy(nandPage, data+pg*NAND_PAGE_SIZE, NAND_PAGE_SIZE);
		__flashPage(nandPage, pg+blockno*BLOCK_SIZE);
	}
	
	free(nandPage);
	
	return 0;
}

s32 install_bootmii_boot2_r( ) {
	int block;
	const u8* data = (const u8*)bootmii_blocks_r;

	if(bootmii_blocks_r_size < (BOOT2_FULL_FLASH_END - BOOT2_FULL_FLASH_START + 1) * NAND_BLOCK_SIZE)
		return MISSING_FILE;

	for(block = BOOT2_FULL_FLASH_START; block <= BOOT2_FULL_FLASH_END; block++)
	{
		const u8* blockData = data + (block - BOOT2_FULL_FLASH_START) * NAND_BLOCK_SIZE;
			gecko_printf(" [+] Flashing block %d...\n", block);
			__flashBlock((u8*)blockData, block);
	}

	return 0;
}

s32 install_bootmii_boot2_d( ) {
	int block;
	const u8* data = (const u8*)bootmii_blocks_d;

	if(bootmii_blocks_d_size < (BOOT2_FULL_FLASH_END - BOOT2_FULL_FLASH_START + 1) * NAND_BLOCK_SIZE)
		return MISSING_FILE;

	for(block = BOOT2_FULL_FLASH_START; block <= BOOT2_FULL_FLASH_END; block++)
	{
		const u8* blockData = data + (block - BOOT2_FULL_FLASH_START) * NAND_BLOCK_SIZE;
			gecko_printf(" [+] Flashing block %d...\n", block);
			__flashBlock((u8*)blockData, block);
	}

	return 0;
}