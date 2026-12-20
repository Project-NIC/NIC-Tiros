/* NIC-Tiros — Ham on the USB cable as a network adapter (CDC-NCM), after NIC-Strelka's and the
 * SDK's samples/subsys/usb/common/sample_usbd_init.c: Ham 192.168.7.1, the computer or the phone
 * given an address by Ham's DHCP (net.c); the page and its API over the cable as over the Wi-Fi.
 * The driver blocks its enabling until VBUS is ready, so the device is enabled on the stack's VBUS
 * message alone, never at the start. A new firmware goes in by MCUboot's own USB (FIRMWARE.md). */
#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/usb/usbd.h>
#include "app.h"

LOG_MODULE_REGISTER(usb, LOG_LEVEL_INF);

/* Zephyr's test VID/PID until NIC has its own; the product string tells the unit */
USBD_DEVICE_DEFINE(ham_usbd, DEVICE_DT_GET(DT_NODELABEL(zephyr_udc0)), 0x2fe3, 0x0001);
USBD_DESC_LANG_DEFINE(ham_lang);
USBD_DESC_MANUFACTURER_DEFINE(ham_mfr, "NIC");
USBD_DESC_PRODUCT_DEFINE(ham_product, "NIC-Tiros Ham");
USBD_DESC_CONFIG_DEFINE(ham_cfg_desc, "on the cable");
/* self-powered, the cell being the supply; 500 mA named, in units of 2 mA */
USBD_CONFIGURATION_DEFINE(ham_fs_config, USB_SCD_SELF_POWERED, 250, &ham_cfg_desc);
USBD_CONFIGURATION_DEFINE(ham_hs_config, USB_SCD_SELF_POWERED, 250, &ham_cfg_desc);

static int enabled;

static void message(struct usbd_context *const ctx, const struct usbd_msg *msg)
{
	ARG_UNUSED(ctx);
	if (msg->type == USBD_MSG_VBUS_READY && !enabled) {
		enabled = usbd_enable(&ham_usbd) == 0;
	} else if (msg->type == USBD_MSG_VBUS_REMOVED && enabled) {
		usbd_disable(&ham_usbd);
		enabled = 0;
	}
}

static int add_config(enum usbd_speed speed, struct usbd_config_node *cfg)
{
	int rc = usbd_add_configuration(&ham_usbd, speed, cfg);
	if (rc) {
		return rc;
	}
	/* NCM's interface association: the device's class triple says so, as Windows needs it */
	usbd_device_set_code_triple(&ham_usbd, speed, USB_BCC_MISCELLANEOUS, 0x02, 0x01);
	return usbd_register_all_classes(&ham_usbd, speed, 1, NULL);
}

int usb_start(void)
{
	int rc;
	if ((rc = usbd_add_descriptor(&ham_usbd, &ham_lang)) ||
	    (rc = usbd_add_descriptor(&ham_usbd, &ham_mfr)) ||
	    (rc = usbd_add_descriptor(&ham_usbd, &ham_product)) ||
	    (rc = add_config(USBD_SPEED_FS, &ham_fs_config)) ||
	    (usbd_caps_speed(&ham_usbd) == USBD_SPEED_HS &&
	     (rc = add_config(USBD_SPEED_HS, &ham_hs_config))) ||
	    (rc = usbd_msg_register_cb(&ham_usbd, message)) || (rc = usbd_init(&ham_usbd))) {
		LOG_ERR("usb %d", rc);
		return rc;
	}
	return 0;
}
