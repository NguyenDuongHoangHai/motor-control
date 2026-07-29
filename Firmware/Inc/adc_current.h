#ifndef FIRMWARE_ADC_CURRENT_H
#define FIRMWARE_ADC_CURRENT_H

#include <stdbool.h>
#include <stdint.h>

#include "motor_control_types.h"

typedef struct
{
    uint16_t phase_a_raw;
    uint16_t phase_b_raw;
} adc_current_raw_samples_t;

/*
 * Cấu hình ADC1/ADC2 Injected Channels để nhận TIM1_TRGO2 tại Bottom Peak.
 * GPIO analog, shunt amplifier, offset và gain là responsibility của board layer.
 * Hàm không tự start PWM hoặc tự chạy ADC conversion trong CPU/Timer ISR.
 * Thứ tự tích hợp: tim1_pwm_init() -> adc_current_init() -> tim1_pwm_start().
 */
void adc_current_init(void);

/* Enable ADC1_2 IRQ after application has installed its JEOS control-loop path. */
void adc_current_enable_jeos_interrupt(void);
bool adc_current_jeos_is_ready(void);

/*
 * Queue the two phase channels for the next injected conversion boundary.
 * ASSUMPTION: JSQR may be refreshed after both JEOS flags are set without disturbing
 * the next TIM1 trigger; the exact queue behavior must be checked on target hardware.
 */
bool adc_current_schedule_next_pair(motor_control_phase_t adc1_phase,
                                    motor_control_phase_t adc2_phase);

/*
 * Đọc hai raw result chỉ khi cả ADC1 và ADC2 đã hoàn thành Injected conversion.
 * Raw code chưa phải dòng điện vì offset/gain của current-sense circuit chưa được áp dụng.
 * Caller phải chuyển hai giá trị về signed phase current trước khi dùng cho FOC.
 */
bool adc_current_read_raw_samples(adc_current_raw_samples_t *samples);

/*
 * Tính Phase C từ hai signed phase current đã được offset-corrected và scaled.
 * Công thức low-side 3-shunt là I_C = -(I_A + I_B), không phải ADC sample thứ ba.
 * Hàm dùng int32_t để giữ được giá trị âm trong current-control calculation.
 */
int32_t adc_current_calculate_phase_c(int32_t phase_a, int32_t phase_b);

#endif
