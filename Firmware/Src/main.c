#include "platform.h"
#include "motor_control_app.h"

#include "stm32g474xx.h"

int main(void)
{
    platform_init();
    motor_control_app_init();
    (void)motor_control_app_start();

    while (1)
    {
        motor_control_app_process();
        __WFI();
    }
}
