#include <stdio.h>
#include <stdlib.h>
#include <gccore.h>
#include <gctypes.h>
#include <string.h>
#include <malloc.h>

#include "hbc.h"
#include "utils.h"
#include "menu.h"
#include "3rdparty/gecko.h"
#include "globals.h"

#include "ohbc/hbc_content0.h"
#include "ohbc/hbc_content1.h"
#include "ohbc/hbc_certs.h"
#include "ohbc/hbc_tik.h"
#include "ohbc/hbc_tmd.h"

void print_progress(s32 ret) {
	if(ret == 0) {
		printf(".");
	} else {
		print_color(RED, "!");
		text_newline();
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

