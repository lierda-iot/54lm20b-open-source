#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include "display/gc9b72.h"
#include "touch/bl6178.h"
#include "lvgl.h"
#include "gui_guider.h"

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

    ret = bl6178_init();
    if (ret < 0) {
        printk("BL6178 init failed: %d\n", ret);
        return ret;
    }
    bl6178_lvgl_register();

    setup_ui(&guider_ui);

    while (1) {
        lv_task_handler();
        k_msleep(5);
    }
    return 0;
}