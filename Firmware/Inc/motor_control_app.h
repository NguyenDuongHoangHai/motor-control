#ifndef FIRMWARE_MOTOR_CONTROL_APP_H
#define FIRMWARE_MOTOR_CONTROL_APP_H

#include <stdbool.h>

void motor_control_app_init(void);

/* Idempotent khi application đã running và Break không active. */
bool motor_control_app_start(void);

/*
 * Xóa Break đã latched khi application đang stopped.
 * Hàm không restart PWM; caller phải loại bỏ fault source rồi gọi start riêng.
 * Trả về false nếu không có fault đang chờ acknowledge.
 */
bool motor_control_app_acknowledge_fault(void);

void motor_control_app_process(void);
void motor_control_app_adc_jeos_irq(void);
void motor_control_app_set_electrical_angle_for_prototype(float angle_radians);

#endif
