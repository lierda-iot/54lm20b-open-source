#include <zephyr/kernel.h>
#include "user_main.h"
#include "sqspi_test.h"

int user_main(void)
{
    int ret = sqspi_test_run();
    if (ret < 0) {
        printk("sQSPI test FAILED: %d\n", ret);
    } else {
        printk("sQSPI test completed\n");
    }
    while (1) {
        k_sleep(K_SECONDS(1));
    }
    return ret;
}
