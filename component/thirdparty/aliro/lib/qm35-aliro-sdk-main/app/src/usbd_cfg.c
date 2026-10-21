/*
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include <stdio.h>
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net/net_config.h>
#include <zephyr/sys/ring_buffer.h>
#include <zephyr/usb/usb_device.h>
#include <zephyr/usb/usbd.h>

LOG_MODULE_REGISTER(main_usbd_cfg, CONFIG_USBD_CFG_LOG_LEVEL);

const struct device *const uart_dev = DEVICE_DT_GET_ONE(zephyr_cdc_acm_uart);

#if KERNEL_VERSION_MAJOR >= 4
/* By default, do not register the USB DFU class DFU mode instance. */
static const char *const blocklist[] = {
    "dfu_dfu",
    NULL,
};
#endif

/* doc device instantiation start */
/*
 * Instantiate a context named usb_descriptor using the default USB device
 * controller, the project vendor ID, and the product ID.
 * NOTE: Zephyr project vendor ID must not be used outside of Zephyr samples.
 */
USBD_DEVICE_DEFINE(usb_descriptor, DEVICE_DT_GET(DT_NODELABEL(zephyr_udc0)),
		   CONFIG_USBD_VID, CONFIG_USBD_PID);
/* doc device instantiation end */

/* doc string instantiation start */
USBD_DESC_LANG_DEFINE(usbd_lang);
USBD_DESC_MANUFACTURER_DEFINE(usbd_manufacturer, CONFIG_USBD_MANUFACTURER);
USBD_DESC_PRODUCT_DEFINE(usbd_product, CONFIG_USBD_PRODUCT);
IF_ENABLED(CONFIG_HWINFO, (USBD_DESC_SERIAL_NUMBER_DEFINE(usbd_serialnumber)));
/* doc string instantiation end */

#if KERNEL_VERSION_MAJOR >= 4
USBD_DESC_CONFIG_DEFINE(fs_cfg_desc, "FS Configuration");
USBD_DESC_CONFIG_DEFINE(hs_cfg_desc, "HS Configuration");
#endif

/* doc configuration instantiation start */
static const uint8_t attributes =
    (IS_ENABLED(CONFIG_USBD_SELF_POWERED) ? USB_SCD_SELF_POWERED : 0) |
    (IS_ENABLED(CONFIG_USBD_REMOTE_WAKEUP) ? USB_SCD_REMOTE_WAKEUP : 0);

/* Full speed configuration */
USBD_CONFIGURATION_DEFINE(usbd_fs_config, attributes, CONFIG_USBD_MAX_POWER
#if KERNEL_VERSION_MAJOR >= 4
			  ,
			  &fs_cfg_desc
#endif
);

/* High speed configuration */
USBD_CONFIGURATION_DEFINE(usbd_hs_config, attributes, CONFIG_USBD_MAX_POWER
#if KERNEL_VERSION_MAJOR >= 4
			  ,
			  &hs_cfg_desc
#endif
);
/* doc configuration instantiation end */

/*
 * This does not yet provide valuable information, but rather serves as an
 * example, and will be improved in the future.
 */
static const struct usb_bos_capability_lpm bos_cap_lpm = {
    .bLength = sizeof(struct usb_bos_capability_lpm),
    .bDescriptorType = USB_DESC_DEVICE_CAPABILITY,
    .bDevCapabilityType = USB_BOS_CAPABILITY_EXTENSION,
    .bmAttributes = 0UL,
};

USBD_DESC_BOS_DEFINE(usbd_usbext, sizeof(bos_cap_lpm), &bos_cap_lpm);

static void usbd_fix_code_triple(struct usbd_context *uds_ctx,
				 const enum usbd_speed speed)
{
	/* Always use class code information from Interface Descriptors */
	if (IS_ENABLED(CONFIG_USBD_CDC_ACM_CLASS) ||
	    IS_ENABLED(CONFIG_USBD_CDC_ECM_CLASS) ||
	    IS_ENABLED(CONFIG_USBD_AUDIO2_CLASS)) {
		/*
		 * Class with multiple interfaces have an Interface
		 * Association Descriptor available, use an appropriate triple
		 * to indicate it.
		 */
		usbd_device_set_code_triple(uds_ctx, speed,
					    USB_BCC_MISCELLANEOUS, 0x02, 0x01);
	} else {
		usbd_device_set_code_triple(uds_ctx, speed, 0, 0, 0);
	}
}

static struct usbd_context *init_usb_device(usbd_msg_cb_t msg_cb)
{
	int err;

	/* doc add string descriptor start */
	err = usbd_add_descriptor(&usb_descriptor, &usbd_lang);
	if (err) {
		LOG_ERR("Failed to initialize language descriptor (%d)", err);
		return NULL;
	}

	err = usbd_add_descriptor(&usb_descriptor, &usbd_manufacturer);
	if (err) {
		LOG_ERR("Failed to initialize manufacturer descriptor (%d)",
			err);
		return NULL;
	}

	err = usbd_add_descriptor(&usb_descriptor, &usbd_product);
	if (err) {
		LOG_ERR("Failed to initialize product descriptor (%d)", err);
		return NULL;
	}

	IF_ENABLED(
	    CONFIG_HWINFO,
	    (err = usbd_add_descriptor(&usb_descriptor, &usbd_serialnumber);
	     if (err) {
		     LOG_ERR("Failed to initialize SN descriptor (%d)", err);
		     return NULL;
	     }))
	/* doc add string descriptor end */

	if (usbd_caps_speed(&usb_descriptor) == USBD_SPEED_HS) {
		err = usbd_add_configuration(&usb_descriptor, USBD_SPEED_HS,
					     &usbd_hs_config);
		if (err) {
			LOG_ERR("Failed to add High-Speed configuration");
			return NULL;
		}

		err = usbd_register_all_classes(&usb_descriptor, USBD_SPEED_HS,
						1
#if KERNEL_VERSION_MAJOR >= 4
						,
						blocklist
#endif
		);
		if (err) {
			LOG_ERR("Failed to add register classes");
			return NULL;
		}

		usbd_fix_code_triple(&usb_descriptor, USBD_SPEED_HS);
	}

	/* doc configuration register start */
	err = usbd_add_configuration(&usb_descriptor, USBD_SPEED_FS,
				     &usbd_fs_config);
	if (err) {
		LOG_ERR("Failed to add Full-Speed configuration");
		return NULL;
	}
	/* doc configuration register end */

	/* doc functions register start */
	err = usbd_register_all_classes(&usb_descriptor, USBD_SPEED_FS, 1
#if KERNEL_VERSION_MAJOR >= 4
					,
					blocklist
#endif
	);
	if (err) {
		LOG_ERR("Failed to add register classes");
		return NULL;
	}
	/* doc functions register end */

	usbd_fix_code_triple(&usb_descriptor, USBD_SPEED_FS);

	if (msg_cb != NULL) {
		/* doc device init-and-msg start */
		err = usbd_msg_register_cb(&usb_descriptor, msg_cb);
		if (err) {
			LOG_ERR("Failed to register message callback");
			return NULL;
		}
		/* doc device init-and-msg end */
	}

	if (IS_ENABLED(CONFIG_USBD_20_EXTENSION_DESC)) {
#if KERNEL_VERSION_MAJOR >= 4
		(void)usbd_device_set_bcd_usb(&usb_descriptor, USBD_SPEED_FS,
					      0x0201);
		(void)usbd_device_set_bcd_usb(&usb_descriptor, USBD_SPEED_HS,
					      0x0201);
#else
		(void)usbd_device_set_bcd(&usb_descriptor, USBD_SPEED_FS,
					  0x0201);
		(void)usbd_device_set_bcd(&usb_descriptor, USBD_SPEED_HS,
					  0x0201);
#endif

		err = usbd_add_descriptor(&usb_descriptor, &usbd_usbext);
		if (err) {
			LOG_ERR("Failed to add USB 2.0 Extension Descriptor");
			return NULL;
		}
	}

	/* doc device init start */
	err = usbd_init(&usb_descriptor);
	if (err) {
		LOG_ERR("Failed to initialize device support");
		return NULL;
	}
	/* doc device init end */

	return &usb_descriptor;
}

int enable_usb_device_next(usbd_msg_cb_t msg_cb)
{
	static struct usbd_context *ctx;
	int err;

	ctx = init_usb_device(msg_cb);
	if (ctx == NULL) {
		LOG_ERR("Failed to initialize USB device");
		return -ENODEV;
	}

	if (!usbd_can_detect_vbus(ctx)) {
		err = usbd_enable(ctx);
		if (err) {
			LOG_ERR("Failed to enable device support");
			return err;
		}
	}

	LOG_INF("USB device support enabled");

	return 0;
}

static void usbd_msg_cb(struct usbd_context *const ctx,
			const struct usbd_msg *msg)
{
	LOG_INF("USBD message: %s", usbd_msg_type_string(msg->type));

	if (usbd_can_detect_vbus(ctx)) {
		if (msg->type == USBD_MSG_VBUS_READY) {
			if (usbd_enable(ctx)) {
				LOG_ERR("Failed to enable device support");
			}
		}

		if (msg->type == USBD_MSG_VBUS_REMOVED) {
			if (usbd_disable(ctx)) {
				LOG_ERR("Failed to disable device support");
			}
		}
	}
}

int main_usbd_cfg(size_t argc, char **argv)
{
	if (!device_is_ready(uart_dev)) {
		LOG_ERR("CDC ACM device not ready");
		return 0;
	}

	int rc = enable_usb_device_next(usbd_msg_cb);
	if (rc) {
		LOG_ERR("Cannot initialize device: error %d", rc);
		return 0;
	}
	(void)net_config_init_app(NULL, "Initializing network");
	return 0;
}
