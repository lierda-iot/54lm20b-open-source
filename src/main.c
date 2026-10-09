#include <zephyr/kernel.h>
#include <zephyr/device.h>

#if defined(CONFIG_APP_SQSPI_TEST) && CONFIG_APP_SQSPI_TEST
#include "sqspi_test.h"
#else
#include "display/gc9b72.h"
#include "touch/bl6178.h"
#include "lvgl.h"
#include "gui_guider.h"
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
lv_ui guider_ui;

int main(void)
{
    printk("dzbj_demo: starting LVGL...\n");

    lv_init();

    int ret = gc9b72_init();
    if (ret < 0) {
        printk("GC9B72 init failed: %d\n", ret);
        return ret;
    }
    gc9b72_lvgl_register();
    setup_ui(&guider_ui);

    ret = bl6178_init();
    if (ret < 0) {
        printk("BL6178 init failed: %d\n", ret);
    } else {
        bl6178_lvgl_register();
    }

    while (1) {
        lv_task_handler();
        k_msleep(5);
    }
    return 0;
}
#endif
