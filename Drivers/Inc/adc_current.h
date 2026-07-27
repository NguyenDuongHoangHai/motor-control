#ifndef ADC_CURRENT_H
#define ADC_CURRENT_H

#include <stdbool.h>
#include <stdint.h>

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
