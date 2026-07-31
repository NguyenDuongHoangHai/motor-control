#ifndef FIRMWARE_TIM1_PWM_H
#define FIRMWARE_TIM1_PWM_H

#include <stdbool.h>
#include <stdint.h>

#include "motor_control_types.h"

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
 * CH1-CH3 dùng PWM Mode 1 theo REQ 1: compare lớn hơn tạo khoảng OCxREF
 * active dài hơn trước khi xét output polarity, dead-time và gate-driver mapping.
 * Giá trị chỉ được transfer đồng thời tại Update Event kế tiếp.
 */
bool tim1_pwm_set_compare_ticks(
    const tim1_pwm_compare_ticks_t *compare_ticks);

/*
 * Nhận DutyA/B/C từ SVPWM trong miền 0.0 đến 1.0 rồi đổi sang CCR1/2/3.
 * Duty là project convention của power-stage reference, không tự khẳng định chân CHx
 * là high-side hay low-side khi chưa có schematic/gate-driver mapping.
 */
bool tim1_pwm_set_duty_cycle(const motor_control_duty_cycle_t *duty_cycle);

uint16_t tim1_pwm_get_period_ticks(void);

/* BIF phản ánh Break hardware; MOE = 0 có thể chỉ là trạng thái stopped bình thường. */
bool tim1_pwm_fault_is_active(void);

/*
 * Bật counter trước, sau đó mới bật MOE để sáu Complementary PWM xuất ra cuối.
 * Hàm chỉ chạy khi BKIN không còn latched; fault source phải được xử lý bên ngoài.
 * Gate driver vẫn là external dependency, không được điều khiển trong module này.
 * Trả về true khi CEN và MOE đã bật mà BIF vẫn không active.
 */
bool tim1_pwm_start(void);

/*
 * Tắt MOE trước CEN và xóa cờ Break đã latched bằng software.
 * Caller phải xác nhận comparator fault đã hết trước khi gọi start lần nữa.
 * Việc này giữ AOE = 0: PWM không tự restart sau BKIN.
 */
void tim1_pwm_stop(void);

#endif
