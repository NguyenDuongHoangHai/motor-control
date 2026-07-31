#include "adc_current.h"

#include <stddef.h>

#include "stm32g474xx.h"

/*
 * ASSUMPTION ADC-01: System clock là 170 MHz như working model của TIM1.
 * ADC12 chọn SYSCLK rồi asynchronous prescaler /4, tạo fADC = 42.5 MHz.
 * Giá trị này phải được check lại khi clock tree hoặc datasheet limit của board thật thay đổi.
 */
#define ADC_CURRENT_SYSTEM_CLOCK_HZ (170000000UL)
#define ADC_CURRENT_CLOCK_DIVIDER (4UL)
#define ADC_CURRENT_CLOCK_HZ \
    (ADC_CURRENT_SYSTEM_CLOCK_HZ / ADC_CURRENT_CLOCK_DIVIDER)

/* STM32G474 datasheet tADCVREG_STUP maximum is 20 us. */
#define ADC_CURRENT_REGULATOR_STARTUP_US (20UL)
#define ADC_CURRENT_CALIBRATION_SETTLE_US (1UL)

/*
 * ASSUMPTION: shunt-current analog front end đủ settle trong 12.5 ADC cycles.
 * Cả ADC1_IN1 và ADC2_IN2 là fast channel; conversion 12-bit tổng cộng 25 cycles.
 * Với fADC = 42.5 MHz, conversion model là khoảng 0.588 us và cần check bằng schematic/RC.
 */
#define ADC_CURRENT_SAMPLE_TIME_12_CYCLES_5 (2UL)
#define ADC_CURRENT_PHASE_A_CHANNEL (1UL)
#define ADC_CURRENT_PHASE_B_CHANNEL (2UL)
#define ADC_CURRENT_PHASE_C_CHANNEL (3UL)
#define ADC_CURRENT_INJECTED_TRIGGER_TIM1_TRGO2 (ADC_JSQR_JEXTSEL_3)
#define ADC_CURRENT_INJECTED_TRIGGER_RISING_EDGE (ADC_JSQR_JEXTEN_0)

_Static_assert((ADC_CURRENT_SYSTEM_CLOCK_HZ % ADC_CURRENT_CLOCK_DIVIDER) == 0UL,
               "ADC clock divider must divide the system clock");
_Static_assert(ADC_CURRENT_CLOCK_HZ == 42500000UL,
               "ADC clock assumption must remain 42.5 MHz");

static void adc_current_wait_microseconds(uint32_t microseconds)
{
    volatile uint32_t delay_cycles =
        (ADC_CURRENT_SYSTEM_CLOCK_HZ / 1000000UL) * microseconds;

    while (delay_cycles > 0UL)
    {
        __NOP();
        delay_cycles--;
    }
}

static void adc_current_enable_and_reset_peripheral(void)
{
    /*
     * Khối này bật ADC12 interface clock rồi reset ADC1 và ADC2 về cùng trạng thái.
     * ADC12SEL = SYSCLK là input cho asynchronous prescaler trong ADC12_COMMON->CCR.
     * Output là hai ADC disabled, sẵn sàng cho regulator, calibration và Injected sequence.
     */
    RCC->CCIPR = (RCC->CCIPR & ~RCC_CCIPR_ADC12SEL) |
                 RCC_CCIPR_ADC12SEL_1;
    RCC->AHB2ENR |= RCC_AHB2ENR_ADC12EN;
    (void)RCC->AHB2ENR;

    RCC->AHB2RSTR |= RCC_AHB2RSTR_ADC12RST;
    RCC->AHB2RSTR &= ~RCC_AHB2RSTR_ADC12RST;
}

static void adc_current_configure_common_clock(void)
{
    /*
     * CKMODE = 0 chọn asynchronous clock; PRESC = 0b0010 chọn division by 4.
     * Cả ADC1 và ADC2 dùng cùng ADC12_COMMON nên sampling boundary có cùng fADC model.
     * Clock setting chỉ hợp lệ khi hai ADC đang disabled, vì vậy hàm chạy trước enable.
     */
    ADC12_COMMON->CCR =
        (ADC12_COMMON->CCR & ~(ADC_CCR_CKMODE | ADC_CCR_PRESC)) |
        ADC_CCR_PRESC_1;
}

static void adc_current_prepare_and_calibrate(ADC_TypeDef *adc)
{
    /*
     * ADC thoát DEEPPWD, bật ADVREGEN và chờ regulator ổn định trước calibration.
     * Calibration single-ended chạy khi ADC disabled để current-sense input bắt đầu từ offset model rõ ràng.
     * Sau ADCAL phải có thời gian settle trước ADEN; raw result sau đó vẫn cần board-level offset correction.
     */
    adc->CR &= ~ADC_CR_DEEPPWD;
    adc->CR |= ADC_CR_ADVREGEN;
    adc_current_wait_microseconds(ADC_CURRENT_REGULATOR_STARTUP_US);

    adc->CR &= ~ADC_CR_ADCALDIF;
    adc->CR |= ADC_CR_ADCAL;
    while ((adc->CR & ADC_CR_ADCAL) != 0UL)
    {
    }

    adc_current_wait_microseconds(ADC_CURRENT_CALIBRATION_SETTLE_US);
}

static void adc_current_configure_injected_channel(ADC_TypeDef *adc,
                                                    uint32_t channel,
                                                    uint32_t sample_time_code)
{
    uint32_t sample_time_shift = channel * 3UL;

    /*
     * Mỗi ADC có một Injected rank duy nhất với sample time cho current-sense signal.
     * Trigger được arm sau ADEN vì JEXTSEL/JEXTEN có constraint ADC phải đang enabled.
     * Channel number là assumption MCU-level; GPIO analog và mạch shunt tương ứng vẫn ở board layer.
    */
    adc->DIFSEL = 0UL;
    adc->SMPR1 = (adc->SMPR1 & ~(0x7UL << sample_time_shift)) |
                 (sample_time_code << sample_time_shift);
}

static void adc_current_enable_injected_conversion(ADC_TypeDef *adc)
{
    /*
     * Các cờ cũ được clear trước ADEN để ADRDY phản ánh lần enable hiện tại.
     * ADC được enable nhưng Injected group chưa arm, nên PWM đang chạy vẫn chưa thể tạo conversion.
     * Không bật regular conversion, DMA hay ADC interrupt trong module tối thiểu này.
     */
    adc->ISR = ADC_ISR_ADRDY | ADC_ISR_JEOC | ADC_ISR_JEOS | ADC_ISR_OVR;
    adc->CR |= ADC_CR_ADEN;
    while ((adc->ISR & ADC_ISR_ADRDY) == 0UL)
    {
    }
}

static void adc_current_arm_injected_conversion(ADC_TypeDef *adc,
                                                uint32_t channel)
{
    /* REQ 1: TODO 6 - Arm Injected ADC từ TIM1_TRGO2 rising edge. */
    /*
     * JEXTSEL = TIM1_TRGO2 và JEXTEN = rising edge được ghi sau ADEN, trước JADSTART.
     * JADSTART chỉ arm Injected group; conversion thực sự đợi Bottom Peak hardware event.
     * Vì hai ADC dùng cùng trigger, CPU không phát lệnh conversion mỗi PWM cycle.
     */
    adc->JSQR =
        ADC_CURRENT_INJECTED_TRIGGER_TIM1_TRGO2 |
        ADC_CURRENT_INJECTED_TRIGGER_RISING_EDGE |
        (channel << ADC_JSQR_JSQ1_Pos);
    adc->CR |= ADC_CR_JADSTART;
}

static uint32_t adc_current_phase_to_channel(motor_control_phase_t phase)
{
    switch (phase)
    {
        case MOTOR_CONTROL_PHASE_A:
            return ADC_CURRENT_PHASE_A_CHANNEL;
        case MOTOR_CONTROL_PHASE_B:
            return ADC_CURRENT_PHASE_B_CHANNEL;
        case MOTOR_CONTROL_PHASE_C:
            return ADC_CURRENT_PHASE_C_CHANNEL;
        default:
            return 0UL;
    }
}

void adc_current_init(void)
{
    adc_current_enable_and_reset_peripheral();
    adc_current_configure_common_clock();

    adc_current_prepare_and_calibrate(ADC1);
    adc_current_prepare_and_calibrate(ADC2);

    adc_current_configure_injected_channel(ADC1,
                                           ADC_CURRENT_PHASE_A_CHANNEL,
                                           ADC_CURRENT_SAMPLE_TIME_12_CYCLES_5);
    adc_current_configure_injected_channel(ADC1,
                                           ADC_CURRENT_PHASE_B_CHANNEL,
                                           ADC_CURRENT_SAMPLE_TIME_12_CYCLES_5);
    adc_current_configure_injected_channel(ADC1,
                                           ADC_CURRENT_PHASE_C_CHANNEL,
                                           ADC_CURRENT_SAMPLE_TIME_12_CYCLES_5);
    adc_current_configure_injected_channel(ADC2,
                                           ADC_CURRENT_PHASE_B_CHANNEL,
                                           ADC_CURRENT_SAMPLE_TIME_12_CYCLES_5);
    adc_current_configure_injected_channel(ADC2,
                                           ADC_CURRENT_PHASE_A_CHANNEL,
                                           ADC_CURRENT_SAMPLE_TIME_12_CYCLES_5);
    adc_current_configure_injected_channel(ADC2,
                                           ADC_CURRENT_PHASE_C_CHANNEL,
                                           ADC_CURRENT_SAMPLE_TIME_12_CYCLES_5);

    adc_current_enable_injected_conversion(ADC1);
    adc_current_enable_injected_conversion(ADC2);
    adc_current_arm_injected_conversion(ADC1, ADC_CURRENT_PHASE_A_CHANNEL);
    adc_current_arm_injected_conversion(ADC2, ADC_CURRENT_PHASE_B_CHANNEL);

    ADC1->IER |= ADC_IER_JEOSIE;
    ADC2->IER |= ADC_IER_JEOSIE;
}

void adc_current_enable_jeos_interrupt(void)
{
    NVIC_SetPriority(ADC1_2_IRQn, 0UL);
    NVIC_EnableIRQ(ADC1_2_IRQn);
}

bool adc_current_jeos_is_ready(void)
{
    return ((ADC1->ISR & ADC_ISR_JEOS) != 0UL) &&
           ((ADC2->ISR & ADC_ISR_JEOS) != 0UL);
}

bool adc_current_schedule_next_pair(motor_control_phase_t adc1_phase,
                                    motor_control_phase_t adc2_phase)
{
    uint32_t adc1_channel = adc_current_phase_to_channel(adc1_phase);
    uint32_t adc2_channel = adc_current_phase_to_channel(adc2_phase);

    if ((adc1_channel == 0UL) || (adc2_channel == 0UL))
    {
        return false;
    }

    /* Hardware dependency: verify JSQR refresh timing and injected queue behavior on board. */
    ADC1->JSQR = ADC_CURRENT_INJECTED_TRIGGER_TIM1_TRGO2 |
                 ADC_CURRENT_INJECTED_TRIGGER_RISING_EDGE |
                 (adc1_channel << ADC_JSQR_JSQ1_Pos);
    ADC2->JSQR = ADC_CURRENT_INJECTED_TRIGGER_TIM1_TRGO2 |
                 ADC_CURRENT_INJECTED_TRIGGER_RISING_EDGE |
                 (adc2_channel << ADC_JSQR_JSQ1_Pos);

    return true;
}

bool adc_current_read_raw_samples(adc_current_raw_samples_t *samples)
{
    if ((samples == NULL) || !adc_current_jeos_is_ready())
    {
        return false;
    }

    /*
     * Hai JDR1 được đọc sau khi cả hai Injected sequence kết thúc tại cùng trigger boundary.
     * Cờ JEOC/JEOS được clear sau read để cycle Bottom Peak tiếp theo có trạng thái mới.
     * Giá trị trả về là ADC code; đổi sang ampere thuộc FOC/current-sense layer phía trên.
     */
    samples->phase_a_raw = (uint16_t)ADC1->JDR1;
    samples->phase_b_raw = (uint16_t)ADC2->JDR1;
    ADC1->ISR = ADC_ISR_JEOC | ADC_ISR_JEOS;
    ADC2->ISR = ADC_ISR_JEOC | ADC_ISR_JEOS;

    return true;
}

int32_t adc_current_calculate_phase_c(int32_t phase_a, int32_t phase_b)
{
    return -(phase_a + phase_b);
}
