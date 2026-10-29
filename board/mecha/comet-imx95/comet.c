// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright 2026 Mecha Systems Pvt. Ltd.
 */

#include <asm/arch/sys_proto.h>
#include <asm/mach-imx/boot_mode.h>
#include <efi_loader.h>
#include <env.h>
#include <init.h>

#if CONFIG_IS_ENABLED(EFI_HAVE_CAPSULE_SUPPORT)
#define IMX95_COMET_BOOT_IMAGE_GUID \
	EFI_GUID(0x70d1354a, 0x5c94, 0x4dc6, 0x8a, 0x98, \
		 0xc2, 0xdd, 0xea, 0xdc, 0xba, 0x89)

struct efi_fw_image fw_images[] = {
	{
		.image_type_id = IMX95_COMET_BOOT_IMAGE_GUID,
		.fw_name = u"Mecha Comet i.MX95",
		.image_index = 1,
	},
};

struct efi_capsule_update_info update_info = {
	.dfu_string = "mmc 0=flash-bin raw 0 0x2000 mmcpart 1",
	.num_images = ARRAY_SIZE(fw_images),
	.images = fw_images,
};
#endif /* EFI_HAVE_CAPSULE_SUPPORT */

int board_init(void)
{
	return 0;
}

int board_late_init(void)
{
	if (IS_ENABLED(CONFIG_ENV_IS_IN_MMC))
		board_late_mmc_env_init();

	/*
	 * Loaded over USB (uuu): skip the normal boot and wait for the host
	 * in fastboot, so uuu can flash the eMMC.
	 */
	if (IS_ENABLED(CONFIG_CMD_FASTBOOT) && get_boot_device() == USB_BOOT) {
		printf("USB boot: starting fastboot\n");
		env_set("bootcmd", "fastboot 0");
		env_set("bootdelay", "0");
	}

	return 0;
}