#ifndef TIM1_PWM_H
#define TIM1_PWM_H

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    uint16_t phase_a_compare_ticks;
    uint16_t phase_b_compare_ticks;
    uint16_t phase_c_compare_ticks;
} tim1_pwm_compare_ticks_t;

/*
 * Cấu hình riêng TIM1 cho TODO 1-5: PWM, dead-time, BKIN và TRGO2.
 * Board layer phải cấu hình GPIO alternate function và giữ gate driver disable.
 * Hàm này không cấu hình PLL, APB2 prescaler hoặc cực tính fault của mạch thật.
 */
void tim1_pwm_init(void);

/*
 * Ghi ba giá trị CCR preload cho duty cycle của ba phase.
 * PWM Mode 2 làm compare nhỏ hơn tạo high-side ON interval dài hơn.
 * Giá trị chỉ được transfer đồng thời tại Update Event kế tiếp.
 */
bool tim1_pwm_set_compare_ticks(
    const tim1_pwm_compare_ticks_t *compare_ticks);

/*
 * Bật counter trước, sau đó mới bật MOE để sáu Complementary PWM xuất ra cuối.
 * Hàm chỉ chạy khi BKIN không còn latched; fault source phải được xử lý bên ngoài.
 * Gate driver vẫn là external dependency, không được điều khiển trong module này.
 */
void tim1_pwm_start(void);

/*
 * Tắt MOE trước CEN và xóa cờ Break đã latched bằng software.
 * Caller phải xác nhận comparator fault đã hết trước khi gọi start lần nữa.
 * Việc này giữ AOE = 0: PWM không tự restart sau BKIN.
 */
void tim1_pwm_stop(void);

#endif
