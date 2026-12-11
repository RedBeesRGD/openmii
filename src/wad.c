#include <stdio.h>
#include <stdlib.h>
#include <gccore.h>
#include <gctypes.h>
#include <string.h>
#include <malloc.h>

#include "wad.h"
#include "utils.h"
#include "menu.h"
#include "3rdparty/gecko.h"
#include "globals.h"
#include "tests.h"

#include "ohbc/hbc_content0.h"
#include "ohbc/hbc_content1.h"
#include "ohbc/hbc_certs.h"
#include "ohbc/hbc_tik.h"
#include "ohbc/hbc_tmd.h"

#include "bootmii_ios_r.h"
#include "bootmii_ios_d.h"

#define ALIGN64(x) (((x) + 0x3F) & ~0x3F)
#define ALIGN16(x) (((x) + 0x0F) & ~0x0F)

extern u8 console_type;

void print_progress(s32 ret) {
	if(ret == 0) {
		printf(".");
	} else {
		print_color(RED, "!");
		text_newline();
	}
}

s32 install_wad(u8 *wad) {
	s32 ret = 0, cfd;
	s32 BLK_SIZE = 1024;
	u32 offset, size, i;
	u8 *contentBuffer = (u8 *)memalign(32, BLK_SIZE);

	//u8 *wad = (u8 *)bootmii_ios_r;
	u32 certs_size = *(u32 *)(wad + 0x08);
	u32 tik_size   = *(u32 *)(wad + 0x10);
	u32 tmd_size   = *(u32 *)(wad + 0x14);

	u8 *certs = wad + ALIGN64(*(u32 *)(wad + 0x00));
	u8 *tik   = certs + ALIGN64(certs_size);
	u8 *tmd_ptr   = tik   + ALIGN64(tik_size);
	u8 *content   = tmd_ptr   + ALIGN64(tmd_size);

	tmd *p_tmd = (tmd *)SIGNATURE_PAYLOAD((signed_blob *)tmd_ptr);

	if (contentBuffer == NULL) return -1;

	ret = ES_AddTicket((signed_blob *)tik, tik_size, (signed_blob *)certs, certs_size, NULL, 0);
	print_progress(ret);
	if (ret < 0) {
		gecko_printf("ES_AddTicket returned: %d", ret);
		goto fail;
	}

	ret = ES_AddTitleStart((signed_blob *)tmd_ptr, tmd_size, (signed_blob *)certs, certs_size, NULL, 0);
	print_progress(ret);
	if (ret < 0) {
		gecko_printf("ES_AddTitleStart returned: %d", ret);
		goto fail;
	}

	for (i = 0; i < p_tmd->num_contents; i++) {
		tmd_content *c = &p_tmd->contents[i];
		u32 csize = ALIGN16((u32)c->size);

		cfd = ES_AddContentStart(p_tmd->title_id, c->cid);
		print_progress(cfd);
		if (cfd < 0) {
			gecko_printf("ES_AddContentStart(%u) returned: %d", c->cid, cfd);
			ret = cfd;
			goto fail;
		}

		offset = 0;
		while (offset < csize) {
			size = (offset + BLK_SIZE <= csize) ? BLK_SIZE : csize - offset;
			memcpy(contentBuffer, content + offset, size);
			ret = ES_AddContentData(cfd, contentBuffer, size);
			if (ret < 0) break;
			offset += size;
		}
		print_progress(ret);
		if (ret < 0) {
			gecko_printf("ES_AddContentData(%u) returned: %d", c->cid, ret);
			goto fail;
		}

		ret = ES_AddContentFinish(cfd);
		print_progress(ret);
		if (ret < 0) {
			gecko_printf("ES_AddContentFinish(%u) returned: %d", c->cid, ret);
			goto fail;
		}

		content += ALIGN64((u32)c->size);
	}

	ret = ES_AddTitleFinish();
	print_progress(ret);
	if (ret < 0) {
		gecko_printf("ES_AddTitleFinish returned: %d", ret);
		goto fail;
	}

	goto out;

fail:
	ES_AddTitleCancel();

out:
	if (contentBuffer != NULL) {
		free(contentBuffer);
	}

	return ret;
}

s32 install_bootmii_ios(void) {
	if (console_type == CONSOLE_RETAIL) {
		return install_wad((u8 *)bootmii_ios_r);
	} else {
		return install_wad((u8 *)bootmii_ios_d);
	}
}

s32 install_hbc(void) {
	s32 ret, cfd;
	s32 BLK_SIZE = 1024, offset = 0, size;
	u8 *contentBuffer = (u8 *)memalign(32, BLK_SIZE);
	
	ret = ES_AddTicket((signed_blob *)hbc_tik, hbc_tik_size, (signed_blob *)hbc_certs, hbc_certs_size, NULL, 0);
	print_progress(ret);
	if (ret < 0) {
		gecko_printf("ES_AddTicket returned: %d", ret);
		goto fail;
	}
	
	ret = ES_AddTitleStart((signed_blob *)hbc_tmd, hbc_tmd_size, (signed_blob *)hbc_certs, hbc_certs_size, NULL, 0);
	print_progress(ret);
	if (ret < 0) {
		gecko_printf("ES_AddTitleStart returned: %d", ret);
		goto fail;
	}
	
	cfd = ES_AddContentStart(HBC_TID, 0);
	print_progress(cfd);
	if (cfd < 0) {
		gecko_printf("ES_AddContentStart(0) returned: %d", cfd);
		goto fail;
	}
	
	while (offset < hbc_content0_size) {
		size = (offset + BLK_SIZE <= hbc_content0_size) ? BLK_SIZE : hbc_content0_size - offset;
		memcpy(contentBuffer, (u8 *)(hbc_content0+offset), size);
		ret = ES_AddContentData(cfd, contentBuffer, size);
		offset += BLK_SIZE;
	}
	print_progress(ret);
	if (ret < 0) {
		gecko_printf("ES_AddContentData(0) returned: %d", ret);
		goto fail;
	}
	
	ret = ES_AddContentFinish(cfd);
	print_progress(ret);
	if (ret < 0) {
		gecko_printf("ES_AddContentFinish(0) returned: %d", ret);
		goto fail;
	}
	
	cfd = ES_AddContentStart(0x000100014F484243, 1);
	print_progress(cfd);
	if (cfd < 0) {
		gecko_printf("ES_AddContentStart(1) returned: %d", cfd);
		goto fail;
	}
	
	offset = 0;
	
	while (offset < hbc_content1_size) {
		size = (offset + BLK_SIZE <= hbc_content1_size) ? BLK_SIZE : hbc_content1_size - offset;
		memcpy(contentBuffer, (u8 *)(hbc_content1+offset), size);
		ret = ES_AddContentData(cfd, contentBuffer, size);
		offset += BLK_SIZE;
	}
	print_progress(ret);
	if (ret < 0) {
		gecko_printf("ES_AddContentData(1) returned: %d", ret);
		goto fail;
	}
	
	ret = ES_AddContentFinish(cfd);
	print_progress(ret);
	if (ret < 0) {
		gecko_printf("ES_AddContentFinish(1) returned: %d", ret);
		goto fail;
	}

	ret = ES_AddTitleFinish();
	print_progress(ret);
	if (ret < 0) {
		gecko_printf("ES_AddTitleFinish returned: %d", ret);
		goto fail;
	}
	
	goto out;

fail:
	ES_AddTitleCancel();

out:
	if (contentBuffer != NULL) {
		free(contentBuffer);
	}

	return ret;
}

