#ifndef FIRMWARE_MOTOR_CONTROL_APP_H
#define FIRMWARE_MOTOR_CONTROL_APP_H

#include <stdbool.h>

void motor_control_app_init(void);
bool motor_control_app_start(void);
void motor_control_app_process(void);
void motor_control_app_adc_jeos_irq(void);
void motor_control_app_set_electrical_angle_for_prototype(float angle_radians);

#endif
