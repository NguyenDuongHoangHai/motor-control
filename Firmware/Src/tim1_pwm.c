#include "tim1_pwm.h"

#include <stddef.h>

#include "stm32g474xx.h"

/*
 * Đây là working assumption của bài phỏng vấn, không phải clock fact của board.
 * Công thức Center-aligned PWM là fPWM = fTIM1 / (2 x (PSC + 1) x ARR).
 * Với PSC = 0, TIM1 = 170 MHz và ARR = 4250, output PWM là 20 kHz.
 */
#define TIM1_PWM_TIMER_CLOCK_HZ (170000000UL)
#define TIM1_PWM_FREQUENCY_HZ (20000UL)
#define TIM1_PWM_PERIOD_TICKS \
    (TIM1_PWM_TIMER_CLOCK_HZ / (2UL * TIM1_PWM_FREQUENCY_HZ))

#define TIM1_PWM_INITIAL_COMPARE_TICKS (2125UL)

#define TIM1_PWM_DEAD_TIME_NS (1200UL)
#define TIM1_PWM_DEAD_TIME_DTG (0xA6UL)
#define TIM1_PWM_DEAD_TIME_RANGE_2_BASE_TICKS (64UL)
#define TIM1_PWM_DEAD_TIME_RANGE_2_MULTIPLIER (2UL)
#define TIM1_PWM_DEAD_TIME_RANGE_2_VALUE \
    (TIM1_PWM_DEAD_TIME_DTG & 0x3FUL)
#define TIM1_PWM_DEAD_TIME_TIMER_TICKS \
    ((TIM1_PWM_DEAD_TIME_RANGE_2_BASE_TICKS + \
      TIM1_PWM_DEAD_TIME_RANGE_2_VALUE) * \
     TIM1_PWM_DEAD_TIME_RANGE_2_MULTIPLIER)

#define TIM1_PWM_POWER_OUTPUT_COMPARE_MODE_1 (6UL)
#define TIM1_PWM_BOTTOM_PEAK_OUTPUT_COMPARE_MODE_2 (7UL)
#define TIM1_PWM_BOTTOM_PEAK_COMPARE_TICKS (0UL)
#define TIM1_PWM_TRGO2_OC4REF \
    (TIM_CR2_MMS2_2 | TIM_CR2_MMS2_1 | TIM_CR2_MMS2_0)

/*
 * ASSUMPTION HW-01: Comparator đưa mức HIGH khi phát hiện over-current fault.
 * BKIN không dùng digital filter để ưu tiên đường shutdown hardware ngắn nhất.
 * Cực tính comparator và safe output state phải được kiểm tra lại với schematic.
 */
#define TIM1_PWM_BREAK_POLARITY_ACTIVE_HIGH (TIM_BDTR_BKP)
#define TIM1_PWM_BREAK_FILTER_NONE (0UL)

_Static_assert((TIM1_PWM_TIMER_CLOCK_HZ %
                (2UL * TIM1_PWM_FREQUENCY_HZ)) == 0UL,
               "TIM1 PWM frequency must divide the center-aligned timer clock");
_Static_assert(TIM1_PWM_PERIOD_TICKS > 0UL,
               "TIM1 PWM period must not be zero");
_Static_assert(TIM1_PWM_PERIOD_TICKS <= UINT16_MAX,
               "TIM1 PWM period must fit in the timer counter");
_Static_assert(TIM1_PWM_INITIAL_COMPARE_TICKS <= TIM1_PWM_PERIOD_TICKS,
               "Initial compare must fit in the PWM period");
_Static_assert(TIM1_PWM_DEAD_TIME_TIMER_TICKS == 204UL,
               "TIM1 dead-time encoding must equal 204 timer ticks");
_Static_assert(((uint64_t)TIM1_PWM_DEAD_TIME_TIMER_TICKS * 1000000000ULL) ==
                   ((uint64_t)TIM1_PWM_DEAD_TIME_NS *
                    TIM1_PWM_TIMER_CLOCK_HZ),
               "TIM1 dead-time must equal 1.2 us at 170 MHz");

typedef enum
{
    TIM1_PWM_STATE_UNINITIALIZED = 0,
    TIM1_PWM_STATE_STOPPED,
    TIM1_PWM_STATE_RUNNING
} tim1_pwm_state_t;

/*
 * State này chỉ kiểm soát thứ tự gọi API: init -> start/stop.
 * Nó không phản chiếu tức thời trạng thái output vì BKIN có thể clear MOE
 * hoàn toàn bằng hardware; BIF và MOE mới là trạng thái thật của TIM1.
 */
static tim1_pwm_state_t tim1_pwm_state = TIM1_PWM_STATE_UNINITIALIZED;

static void tim1_pwm_enable_and_reset_peripheral(void)
{
    /*
     * Khối này nhận clock tree đã được system initialization cấu hình.
     * Nó enable rồi reset TIM1 để các register bắt đầu ở trạng thái xác định.
     * Output là TIM1 sẵn sàng cho PSC, ARR, channel và BDTR phía dưới.
     */
    RCC->APB2ENR |= RCC_APB2ENR_TIM1EN;
    (void)RCC->APB2ENR;

    RCC->APB2RSTR |= RCC_APB2RSTR_TIM1RST;
    RCC->APB2RSTR &= ~RCC_APB2RSTR_TIM1RST;
}

static void tim1_pwm_configure_time_base(void)
{
    /* REQ 1: TODO 1 - Cấu hình ARR cho Center-aligned PWM 20 kHz. */
    /*
     * Khối này tạo time base của Center-aligned PWM với CNT đi lên rồi đi xuống.
     * ARPE giữ ARR trong preload; CKD = 0 làm tDTS bằng tCK_INT cho dead-time.
     * RCR = 0 giữ Update Event theo timer model mặc định, không lọc event lặp lại.
     */
    TIM1->CR1 = TIM_CR1_CMS_0 | TIM_CR1_CMS_1 | TIM_CR1_ARPE;
    TIM1->PSC = 0UL;
    TIM1->ARR = TIM1_PWM_PERIOD_TICKS;
    TIM1->RCR = 0UL;
}

static void tim1_pwm_configure_power_pwm_channels(void)
{
    /* REQ 1: TODO 2 - Cấu hình PWM Mode 1 cho CH1, CH2 và CH3. */
    /*
     * Khối power PWM: CH1/CH2/CH3 dùng PWM Mode 1 theo yêu cầu REQ 1;
     * CH1N/CH2N/CH3N là các output Complementary được chèn dead-time bởi BDTR.
     * Với OCxP/OCxNP mặc định, compare lớn hơn tạo khoảng OCxREF active dài hơn.
     * Trạng thái MOSFET vật lý vẫn phụ thuộc polarity và mapping của gate driver.
     * CCR1-CCR3 có preload nên duty cycle chỉ đổi ở Update Event, không giữa period.
     */
    TIM1->CCMR1 =
        TIM_CCMR1_OC1PE |
        (TIM1_PWM_POWER_OUTPUT_COMPARE_MODE_1 << TIM_CCMR1_OC1M_Pos) |
        TIM_CCMR1_OC2PE |
        (TIM1_PWM_POWER_OUTPUT_COMPARE_MODE_1 << TIM_CCMR1_OC2M_Pos);

    TIM1->CCMR2 =
        TIM_CCMR2_OC3PE |
        (TIM1_PWM_POWER_OUTPUT_COMPARE_MODE_1 << TIM_CCMR2_OC3M_Pos);

    TIM1->CCR1 = TIM1_PWM_INITIAL_COMPARE_TICKS;
    TIM1->CCR2 = TIM1_PWM_INITIAL_COMPARE_TICKS;
    TIM1->CCR3 = TIM1_PWM_INITIAL_COMPARE_TICKS;

    /* Default CCxP/CCxNP polarity is active-high for both gate-driver inputs. */
    TIM1->CCER = TIM_CCER_CC1E | TIM_CCER_CC1NE |
                 TIM_CCER_CC2E | TIM_CCER_CC2NE |
                 TIM_CCER_CC3E | TIM_CCER_CC3NE;
}

static void tim1_pwm_configure_bottom_peak_marker_channel(void)
{
    /* REQ 1: TODO 5 - Tạo OC4REF marker tại Bottom Peak. */
    /*
     * Khối sampling marker: CH4 dùng PWM Mode 2 với CCR4 = 0 và không xuất GPIO.
     * CH4 độc lập với CH1-CH3; mode của marker không thay đổi mode power PWM.
     * ASSUMPTION: OC4REF tạo cạnh lên tại Bottom Peak để route sang TIM1_TRGO2.
     */
    TIM1->CCMR2 |=
        TIM_CCMR2_OC4PE |
        (TIM1_PWM_BOTTOM_PEAK_OUTPUT_COMPARE_MODE_2 <<
         TIM_CCMR2_OC4M_Pos);
    TIM1->CCR4 = TIM1_PWM_BOTTOM_PEAK_COMPARE_TICKS;
}

static void tim1_pwm_configure_dead_time(void)
{
    /* REQ 1: TODO 3 - Nạp Dead-time Generator vào BDTR. */
    /*
     * DTG[7:6] = 10 chọn vùng 2; DTG[5:0] = 38 nên DTG = 0xA6.
     * Công thức vùng này là (64 + 38) x 2 x tDTS = 204 timer ticks.
     * Với tDTS = 1/170 MHz, dead-time giữa high-side và low-side là 1.2 us.
     */
    TIM1->BDTR = (TIM1_PWM_DEAD_TIME_DTG & TIM_BDTR_DTG) | TIM_BDTR_OSSI;
}

static void tim1_pwm_configure_break_input(void)
{
    /* REQ 1: TODO 4 - Cấu hình BKIN ngắt PWM bằng hardware. */
    /*
     * Điểm neo safe state: gate-driver input active-high nên LOW nghĩa là MOSFET OFF.
     * TIM1 đã reset với OISx/OISxN = 0; OSSI giữ các output ở idle LOW khi MOE = 0.
     * BKIN clear MOE bằng hardware; AOE = 0 buộc software chủ động restart sau fault.
     */
    TIM1->BDTR |= TIM_BDTR_BKE |
                  TIM1_PWM_BREAK_POLARITY_ACTIVE_HIGH |
                  TIM1_PWM_BREAK_FILTER_NONE;
    TIM1->BDTR &= ~TIM_BDTR_AOE;
}

static void tim1_pwm_configure_bottom_peak_trigger(void)
{
    /* REQ 1: TODO 5 - Route Bottom Peak marker sang TIM1_TRGO2. */
    /*
     * Project decision: CH4 chỉ làm marker nội bộ, không xuất ra GPIO.
     * Register chain theo RM0440: MMS2 route OC4REF sang TIM1_TRGO2, còn Injected ADC
     * chọn TIM1_TRGO2 và cạnh lên trong JSQR.
     * ASSUMPTION: PWM Mode 2 với CCR4 = 0 được dùng làm marker tại Bottom Peak.
     * Đây là lựa chọn minh họa cố định; sampling window tối ưu còn phụ thuộc power stage thực.
     * EGR.UG được tạo trước khi ADC được arm, nên initialization không tạo ADC conversion ngoài ý muốn.
     */
    TIM1->CR2 = (TIM1->CR2 & ~TIM_CR2_MMS2) | TIM1_PWM_TRGO2_OC4REF;
}

static bool tim1_pwm_compare_ticks_are_valid(
    const tim1_pwm_compare_ticks_t *compare_ticks)
{
    return (compare_ticks != NULL) &&
           (compare_ticks->phase_a_compare_ticks <= TIM1_PWM_PERIOD_TICKS) &&
           (compare_ticks->phase_b_compare_ticks <= TIM1_PWM_PERIOD_TICKS) &&
           (compare_ticks->phase_c_compare_ticks <= TIM1_PWM_PERIOD_TICKS);
}

static uint16_t tim1_pwm_duty_to_compare_ticks(float duty)
{
    return (uint16_t)(duty * (float)TIM1_PWM_PERIOD_TICKS);
}

void tim1_pwm_init(void)
{
    tim1_pwm_enable_and_reset_peripheral();

    TIM1->CR1 = 0UL;
    TIM1->CR2 = 0UL;
    TIM1->SMCR = 0UL;
    TIM1->DIER = 0UL;
    TIM1->CCER = 0UL;
    TIM1->BDTR = 0UL;

    tim1_pwm_configure_time_base();
    tim1_pwm_configure_power_pwm_channels();
    tim1_pwm_configure_bottom_peak_marker_channel();
    tim1_pwm_configure_dead_time();
    tim1_pwm_configure_break_input();

    /*
     * Transfer PSC, ARR và CCR preload trong khi MOE vẫn bằng 0 nên PWM chưa ra gate driver.
     * TRGO2 được cấu hình sau UG, đồng thời ADC chưa được arm ở thời điểm này.
     * Nhờ đó initialization load không bị nhầm thành Bottom Peak sampling trigger.
     */
    TIM1->EGR = TIM_EGR_UG;
    TIM1->SR = 0UL;
    tim1_pwm_configure_bottom_peak_trigger();

    tim1_pwm_state = TIM1_PWM_STATE_STOPPED;
}

bool tim1_pwm_set_compare_ticks(
    const tim1_pwm_compare_ticks_t *compare_ticks)
{
    uint32_t control_register_1;

    if ((tim1_pwm_state == TIM1_PWM_STATE_UNINITIALIZED) ||
        !tim1_pwm_compare_ticks_are_valid(compare_ticks))
    {
        return false;
    }

    /*
     * UDIS chặn Update Event tạm thời để không transfer một phần A/B/C preload set.
     * Sau khi ghi đủ ba CCR, CR1 được khôi phục và timer chờ Update Event tự nhiên kế tiếp.
     * Nhờ đó ba duty mới cùng có hiệu lực tại một boundary, không lệch nhau một chu kỳ.
     */
    control_register_1 = TIM1->CR1;
    TIM1->CR1 = control_register_1 | TIM_CR1_UDIS;

    TIM1->CCR1 = compare_ticks->phase_a_compare_ticks;
    TIM1->CCR2 = compare_ticks->phase_b_compare_ticks;
    TIM1->CCR3 = compare_ticks->phase_c_compare_ticks;

    TIM1->CR1 = control_register_1;

    return true;
}

bool tim1_pwm_set_duty_cycle(const motor_control_duty_cycle_t *duty_cycle)
{
    tim1_pwm_compare_ticks_t compare_ticks;

    if ((duty_cycle == NULL) || (duty_cycle->phase_a < 0.0f) ||
        (duty_cycle->phase_a > 1.0f) || (duty_cycle->phase_b < 0.0f) ||
        (duty_cycle->phase_b > 1.0f) || (duty_cycle->phase_c < 0.0f) ||
        (duty_cycle->phase_c > 1.0f))
    {
        return false;
    }

    compare_ticks.phase_a_compare_ticks =
        tim1_pwm_duty_to_compare_ticks(duty_cycle->phase_a);
    compare_ticks.phase_b_compare_ticks =
        tim1_pwm_duty_to_compare_ticks(duty_cycle->phase_b);
    compare_ticks.phase_c_compare_ticks =
        tim1_pwm_duty_to_compare_ticks(duty_cycle->phase_c);

    return tim1_pwm_set_compare_ticks(&compare_ticks);
}

uint16_t tim1_pwm_get_period_ticks(void)
{
    return (uint16_t)TIM1_PWM_PERIOD_TICKS;
}

bool tim1_pwm_fault_is_active(void)
{
    return (TIM1->SR & TIM_SR_BIF) != 0UL;
}

bool tim1_pwm_start(void)
{
    if (tim1_pwm_state != TIM1_PWM_STATE_STOPPED)
    {
        return false;
    }

    if (tim1_pwm_fault_is_active())
    {
        return false;
    }

    /*
     * Counter bắt đầu khi MOE vẫn bằng 0; điều này giữ sáu PWM outputs inactive lúc setup.
     * MOE là thao tác cuối cùng nên dead-time, BKIN và TRGO2 đã hợp lệ trước khi gate mở.
     * State RUNNING chỉ ghi nhận lệnh start; BKIN vẫn có thể clear MOE độc lập với state này.
     */
    TIM1->CNT = 0UL;
    TIM1->SR = 0UL;
    TIM1->CR1 |= TIM_CR1_CEN;
    TIM1->BDTR |= TIM_BDTR_MOE;

    if (tim1_pwm_fault_is_active() ||
        ((TIM1->CR1 & TIM_CR1_CEN) == 0UL) ||
        ((TIM1->BDTR & TIM_BDTR_MOE) == 0UL))
    {
        TIM1->BDTR &= ~TIM_BDTR_MOE;
        TIM1->CR1 &= ~TIM_CR1_CEN;
        return false;
    }

    tim1_pwm_state = TIM1_PWM_STATE_RUNNING;
    return true;
}

void tim1_pwm_stop(void)
{
    /*
     * MOE được clear trước CEN để output stage tắt trước khi counter dừng.
     * BIF chỉ được clear tại thao tác stop do software yêu cầu sau khi xử lý fault.
     * Nếu comparator vẫn báo fault, hardware sẽ assert lại BIF và start sẽ không bật MOE.
     */
    TIM1->BDTR &= ~TIM_BDTR_MOE;
    TIM1->CR1 &= ~TIM_CR1_CEN;
    TIM1->SR &= ~TIM_SR_BIF;

    tim1_pwm_state = TIM1_PWM_STATE_STOPPED;
}
