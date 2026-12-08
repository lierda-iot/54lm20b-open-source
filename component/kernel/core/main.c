/* Zephyr owns startup; exactly one selected app/demo supplies user_main. */
#include "user_main.h"

int main(void)
{
    return user_main();
}
