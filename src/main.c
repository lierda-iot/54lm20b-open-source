#include <zephyr/kernel.h>
#include <zephyr/device.h>

#if defined(CONFIG_APP_SQSPI_TEST) && CONFIG_APP_SQSPI_TEST
#include "sqspi_test.h"
#else
#include "display/gc9b72.h"
#include "touch/bl6178.h"
#include "lvgl.h"
#if defined(CONFIG_APP_LVGL_TRIAL) && CONFIG_APP_LVGL_TRIAL
#include "ui/trial_ui.h"
#else
#include "gui_guider.h"
#endif
#endif

#if defined(CONFIG_APP_SQSPI_TEST) && CONFIG_APP_SQSPI_TEST
int main(void)
{
	int ret = sqspi_test_run();

	if (ret < 0) {
		printk("sQSPI test FAILED: %d\n", ret);
	} else {
		printk("sQSPI test completed\n");
	}

	/* Keep the target alive for serial and logic-analyzer inspection. */
	while (1) {
		k_sleep(K_SECONDS(1));
	}

	return ret;
}
#else
#if !defined(CONFIG_APP_LVGL_TRIAL) || !CONFIG_APP_LVGL_TRIAL
lv_ui guider_ui;
#endif

int main(void)
{
    printk("dzbj_demo: starting LVGL...\n");

    lv_init();

    int ret = gc9b72_init();
    if (ret < 0) {
        printk("GC9B72 init failed: %d\n", ret);
        return ret;
    }
#if defined(CONFIG_APP_LCD_COLOR_TEST) && CONFIG_APP_LCD_COLOR_TEST
    static const uint16_t test_colors[] = {0xF800, 0x07E0, 0x001F};
    for (size_t i = 0; i < ARRAY_SIZE(test_colors); ++i) {
        ret = gc9b72_fill(test_colors[i]);
        if (ret < 0) {
            printk("LCD color fill failed: %d\n", ret);
            return ret;
        }
        printk("LCD color fill sent: 0x%04x\n", test_colors[i]);
        k_msleep(1000);
    }
#endif
    gc9b72_lvgl_register();

    ret = bl6178_init();
    if (ret < 0) {
        printk("BL6178 init failed: %d\n", ret);
    } else {
        bl6178_lvgl_register();
    }

#if defined(CONFIG_APP_LVGL_TRIAL) && CONFIG_APP_LVGL_TRIAL
    trial_ui_init(ret == 0);
#else
    setup_ui(&guider_ui);
#endif

    while (1) {
        lv_task_handler();
        k_msleep(5);
    }
    return 0;
}
#endif
