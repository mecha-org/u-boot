// SPDX-License-Identifier: GPL-2.0+
/*
 * ChipWealth CH13726A DSI panel driver
 *
 * Copyright (C) 2026 Mecha Systems
 * Copyright (C) 2026 Silicon Signals Pvt. Ltd.
 * Author(s):
 *   Advait Dhamorikar <advaitd@mechasystems.com>
 *   Pratham Malaviya  <pratham.malaviya@siliconsignals.io>
 */
 
#include <backlight.h>
#include <dm.h>
#include <mipi_dsi.h>
#include <panel.h>
#include <asm/gpio.h>
#include <linux/delay.h>
#include <power/regulator.h>
#include <log.h>
 
struct ch13726a_panel_priv {
	struct udevice *vdd;
	struct udevice *vddio;
	struct udevice *vdd1v2;
	struct udevice *avdd;
	struct gpio_desc reset;
};
 
static const struct display_timing default_timing = {
	.pixelclock.typ		=	120000000,
	.hactive.typ		=	1080,
	.hfront_porch.typ	=	80,	
	.hsync_len.typ		=	80,
	.hback_porch.typ	=	80,
	.vactive.typ		=	1240,
	.vfront_porch.typ	=	90,
	.vsync_len.typ		=	90,
	.vback_porch.typ	=	90,
};
 
#define dcs_write_seq(dev, cmd, seq...)				\
({								\
	struct mipi_dsi_panel_plat *plat = dev_get_plat(dev);	\
	const u8 d[] = { cmd, seq };				\
	int ret;						\
								\
	ret = mipi_dsi_dcs_write_buffer(plat->device,		\
					d, ARRAY_SIZE(d));	\
	if (ret < 0)						\
		log_err("failed to write dcs sequence: %d\n", ret);\
	ret;							\
})
 
static int ch13726a_hw_init(struct udevice *dev)
{
	int ret;
 
	ret = dcs_write_seq(dev, MIPI_DCS_WRITE_CONTROL_DISPLAY, 0x00);
	if (ret < 0) {
		log_debug("%s: Init command failed (%d)\n",
			  __func__, ret);
		return ret;
	}
 
	ret = dcs_write_seq(dev, MIPI_DCS_EXIT_SLEEP_MODE, 0x00);
	if (ret < 0) {
		log_debug("%s: Init command failed (%d)\n",
			  __func__, ret);
		return ret;
	}
 
	mdelay(120);
 
	ret = dcs_write_seq(dev, MIPI_DCS_SET_DISPLAY_ON, 0x00);
	if (ret < 0) {
		log_debug("%s: Init command failed (%d)\n",
			  __func__, ret);
		return ret;
	}
 
	return 0;
}
 
static void ch13726a_reset(struct udevice *dev)
{
	struct ch13726a_panel_priv *priv = dev_get_priv(dev);
 
	dm_gpio_set_value(&priv->reset, false);
	mdelay(10);
	dm_gpio_set_value(&priv->reset, true);
	mdelay(10);
	dm_gpio_set_value(&priv->reset, false);
	mdelay(5);
}
 
static int ch13726a_set_backlight(struct udevice *dev, int percent)
{
	struct mipi_dsi_panel_plat *plat = dev_get_plat(dev);
	struct mipi_dsi_device *device = plat->device;
	u8 brightness;
 
	if (percent < 0)
		percent = 0;
	else if (percent > 100)
		percent = 100;
 
	brightness = (percent * 255) / 100;
 
	return mipi_dsi_dcs_set_display_brightness(device, brightness);
}
 
static int ch13726a_panel_enable_backlight(struct udevice *dev)
{
	struct mipi_dsi_panel_plat *plat = dev_get_plat(dev);
	struct mipi_dsi_device *device = plat->device;
	int ret;
 
	ret = mipi_dsi_attach(device);
	if (ret < 0)
		return ret;
 
	ch13726a_reset(dev);
 
	ret = ch13726a_hw_init(dev);
	if (ret)
		return ret;
 
	ret = mipi_dsi_dcs_exit_sleep_mode(device);
	if (ret)
		return ret;
 
	mdelay(120);
 
	ret = mipi_dsi_dcs_set_display_on(device);
	if (ret)
		return ret;
 
	return 0;
}
 
static int ch13726a_panel_get_display_timing(struct udevice *dev,
					     struct display_timing *timings)
{
	memcpy(timings, &default_timing, sizeof(*timings));
	return 0;
}
 
static int ch13726a_panel_of_to_plat(struct udevice *dev)
{
	struct ch13726a_panel_priv *priv = dev_get_priv(dev);
	int ret;
 
	if (CONFIG_IS_ENABLED(DM_REGULATOR)) {
		ret = device_get_supply_regulator(dev, "vdd-supply",
						  &priv->vdd);
		if (ret && ret != -ENOENT)
			return ret;
 
		ret = device_get_supply_regulator(dev, "vddio-supply",
						  &priv->vddio);
		if (ret && ret != -ENOENT)
			return ret;
 
		ret = device_get_supply_regulator(dev, "vdd1v2-supply",
						  &priv->vdd1v2);
		if (ret && ret != -ENOENT)
			return ret;
 
		ret = device_get_supply_regulator(dev, "avdd-supply",
						  &priv->avdd);
		if (ret && ret != -ENOENT)
			return ret;
	}
 
	ret = gpio_request_by_name(dev, "reset-gpios", 0,
				   &priv->reset,
				   GPIOD_IS_OUT);
	if (ret) {
		log_err("%s: cannot get reset GPIO (%d)\n",
			__func__, ret);
		if (ret != -ENOENT)
			return ret;
	}
 
	return 0;
}
 
static int ch13726a_panel_probe(struct udevice *dev)
{
	struct mipi_dsi_panel_plat *plat = dev_get_plat(dev);
 
	plat->lanes = 4;
	plat->format = MIPI_DSI_FMT_RGB888;
	plat->mode_flags = MIPI_DSI_MODE_VIDEO |
			MIPI_DSI_MODE_VIDEO_BURST |
			MIPI_DSI_MODE_LPM;
 
	return 0;
}
 
static const struct panel_ops ch13726a_panel_ops = {
	.enable_backlight	=	ch13726a_panel_enable_backlight,
	.set_backlight		=	ch13726a_set_backlight,
	.get_display_timing	=	ch13726a_panel_get_display_timing,
};
 
static const struct udevice_id ch13726a_panel_ids[] = {
	{ .compatible	=	"chipwealth,ch13726a" },
	{ }
};
 
U_BOOT_DRIVER(ch13726a_panel) = {
	.name		=	"ch13726a_panel",
	.id			=	UCLASS_PANEL,
	.of_match	=	ch13726a_panel_ids,
	.ops		=	&ch13726a_panel_ops,
	.of_to_plat	=	ch13726a_panel_of_to_plat,
	.probe		=	ch13726a_panel_probe,
	.plat_auto	=	sizeof(struct mipi_dsi_panel_plat),
	.priv_auto	=	sizeof(struct ch13726a_panel_priv),
};
 