#include "motor_control_app.h"

#include <stddef.h>
#include <stdint.h>

#include "adc_current.h"
#include "foc_current_loop.h"
#include "platform.h"
#include "tim1_pwm.h"

#define CURRENT_SAMPLING_DEFAULT_OFFSET_COUNTS (2048.0f)
#define CURRENT_SAMPLING_DEFAULT_COUNTS_PER_AMPERE (100.0f)
#define CURRENT_SAMPLING_DEFAULT_MINIMUM_LOW_SIDE_DUTY (0.12f)

typedef struct
{
    float phase_a_offset_counts;
    float phase_b_offset_counts;
    float phase_c_offset_counts;
    float counts_per_ampere;
    float minimum_low_side_duty;
} current_sampling_configuration_t;

typedef struct
{
    motor_control_phase_t adc1_phase;
    motor_control_phase_t adc2_phase;
    motor_control_phase_t reconstructed_phase;
    bool valid;
} current_sampling_plan_t;

static foc_current_loop_t motor_control_current_loop;
static current_sampling_configuration_t motor_control_sampling_configuration;
static current_sampling_plan_t motor_control_active_sampling_plan;
/* Hardware dependency MC-02: replace this value with Encoder or Hall feedback. */
static volatile float motor_control_electrical_angle_radians;
static bool motor_control_is_initialized;
static bool motor_control_is_running;
static bool motor_control_fault_requires_acknowledge;

static float current_sampling_estimate_low_side_window(float high_side_duty)
{
    return 1.0f - high_side_duty;
}

static float current_sampling_offset_for_phase(
    const current_sampling_configuration_t *configuration,
    motor_control_phase_t phase)
{
    switch (phase)
    {
        case MOTOR_CONTROL_PHASE_A:
            return configuration->phase_a_offset_counts;
        case MOTOR_CONTROL_PHASE_B:
            return configuration->phase_b_offset_counts;
        case MOTOR_CONTROL_PHASE_C:
            return configuration->phase_c_offset_counts;
        default:
            return 0.0f;
    }
}

static void current_sampling_store_phase(motor_control_phase_current_t *currents,
                                         motor_control_phase_t phase,
                                         float current)
{
    switch (phase)
    {
        case MOTOR_CONTROL_PHASE_A:
            currents->phase_a = current;
            break;
        case MOTOR_CONTROL_PHASE_B:
            currents->phase_b = current;
            break;
        case MOTOR_CONTROL_PHASE_C:
            currents->phase_c = current;
            break;
        default:
            break;
    }
}

static float current_sampling_read_phase(
    const motor_control_phase_current_t *currents,
    motor_control_phase_t phase)
{
    switch (phase)
    {
        case MOTOR_CONTROL_PHASE_A:
            return currents->phase_a;
        case MOTOR_CONTROL_PHASE_B:
            return currents->phase_b;
        case MOTOR_CONTROL_PHASE_C:
            return currents->phase_c;
        default:
            return 0.0f;
    }
}

static void current_sampling_init_configuration(
    current_sampling_configuration_t *configuration)
{
    if (configuration == NULL)
    {
        return;
    }

    /* ASSUMPTION: current-sense chain is centred at half range with 100 counts/A. */
    configuration->phase_a_offset_counts = CURRENT_SAMPLING_DEFAULT_OFFSET_COUNTS;
    configuration->phase_b_offset_counts = CURRENT_SAMPLING_DEFAULT_OFFSET_COUNTS;
    configuration->phase_c_offset_counts = CURRENT_SAMPLING_DEFAULT_OFFSET_COUNTS;
    configuration->counts_per_ampere = CURRENT_SAMPLING_DEFAULT_COUNTS_PER_AMPERE;
    configuration->minimum_low_side_duty =
        CURRENT_SAMPLING_DEFAULT_MINIMUM_LOW_SIDE_DUTY;
}

static current_sampling_plan_t current_sampling_select_plan(
    const motor_control_duty_cycle_t *high_side_duty,
    const current_sampling_configuration_t *configuration)
{
    float windows[3];
    motor_control_phase_t first = MOTOR_CONTROL_PHASE_NONE;
    motor_control_phase_t second = MOTOR_CONTROL_PHASE_NONE;
    uint32_t index;
    current_sampling_plan_t plan = {
        MOTOR_CONTROL_PHASE_A,
        MOTOR_CONTROL_PHASE_B,
        MOTOR_CONTROL_PHASE_C,
        false
    };

    if ((high_side_duty == NULL) || (configuration == NULL))
    {
        return plan;
    }

    /* ASSUMPTION: high-side duty gives a low-side window of 1 - duty. */
    windows[0] = current_sampling_estimate_low_side_window(high_side_duty->phase_a);
    windows[1] = current_sampling_estimate_low_side_window(high_side_duty->phase_b);
    windows[2] = current_sampling_estimate_low_side_window(high_side_duty->phase_c);

    for (index = 0UL; index < 3UL; index++)
    {
        if (windows[index] < configuration->minimum_low_side_duty)
        {
            continue;
        }

        if ((first == MOTOR_CONTROL_PHASE_NONE) ||
            (windows[index] > windows[(uint32_t)first]))
        {
            second = first;
            first = (motor_control_phase_t)index;
        }
        else if ((second == MOTOR_CONTROL_PHASE_NONE) ||
                 (windows[index] > windows[(uint32_t)second]))
        {
            second = (motor_control_phase_t)index;
        }
    }

    if ((first == MOTOR_CONTROL_PHASE_NONE) || (second == MOTOR_CONTROL_PHASE_NONE))
    {
        return plan;
    }

    plan.adc1_phase = first;
    plan.adc2_phase = second;
    plan.reconstructed_phase = MOTOR_CONTROL_PHASE_A;
    while ((plan.reconstructed_phase == first) ||
           (plan.reconstructed_phase == second))
    {
        plan.reconstructed_phase =
            (motor_control_phase_t)(plan.reconstructed_phase + 1);
    }
    plan.valid = true;
    return plan;
}

static bool current_sampling_decode_raw(
    const adc_current_raw_samples_t *raw_samples,
    const current_sampling_plan_t *plan,
    const current_sampling_configuration_t *configuration,
    motor_control_current_sample_t *sample)
{
    float adc1_current;
    float adc2_current;
    float reconstructed_current;

    if ((raw_samples == NULL) || (plan == NULL) || (configuration == NULL) ||
        (sample == NULL) || !plan->valid ||
        (configuration->counts_per_ampere <= 0.0f))
    {
        return false;
    }

    adc1_current =
        ((float)raw_samples->phase_a_raw -
         current_sampling_offset_for_phase(configuration, plan->adc1_phase)) /
        configuration->counts_per_ampere;
    adc2_current =
        ((float)raw_samples->phase_b_raw -
         current_sampling_offset_for_phase(configuration, plan->adc2_phase)) /
        configuration->counts_per_ampere;

    sample->currents.phase_a = 0.0f;
    sample->currents.phase_b = 0.0f;
    sample->currents.phase_c = 0.0f;
    current_sampling_store_phase(&sample->currents, plan->adc1_phase, adc1_current);
    current_sampling_store_phase(&sample->currents, plan->adc2_phase, adc2_current);
    reconstructed_current =
        -(current_sampling_read_phase(&sample->currents, plan->adc1_phase) +
          current_sampling_read_phase(&sample->currents, plan->adc2_phase));
    current_sampling_store_phase(&sample->currents,
                                 plan->reconstructed_phase,
                                 reconstructed_current);

    sample->adc1_phase = plan->adc1_phase;
    sample->adc2_phase = plan->adc2_phase;
    sample->reconstructed_phase = plan->reconstructed_phase;
    sample->valid = true;
    return true;
}

void motor_control_app_init(void)
{
    motor_control_duty_cycle_t initial_duty = {0.5f, 0.5f, 0.5f};

    tim1_pwm_init();
    adc_current_init();
    adc_current_enable_jeos_interrupt();
    current_sampling_init_configuration(&motor_control_sampling_configuration);
    motor_control_active_sampling_plan = current_sampling_select_plan(
        &initial_duty, &motor_control_sampling_configuration);
    foc_current_loop_init(&motor_control_current_loop);
    motor_control_electrical_angle_radians = 0.0f;
    motor_control_is_initialized = motor_control_active_sampling_plan.valid;
    motor_control_is_running = false;
    motor_control_fault_requires_acknowledge = false;
}

bool motor_control_app_start(void)
{
    if (!motor_control_is_initialized ||
        motor_control_fault_requires_acknowledge)
    {
        return false;
    }

    if (motor_control_is_running)
    {
        if (tim1_pwm_fault_is_active())
        {
            motor_control_fault_requires_acknowledge = true;
            return false;
        }
        return true;
    }

    if (tim1_pwm_fault_is_active())
    {
        motor_control_fault_requires_acknowledge = true;
        return false;
    }

    motor_control_is_running = tim1_pwm_start();
    if (!motor_control_is_running && tim1_pwm_fault_is_active())
    {
        motor_control_fault_requires_acknowledge = true;
    }

    return motor_control_is_running;
}

bool motor_control_app_acknowledge_fault(void)
{
    if (!motor_control_is_initialized ||
        motor_control_is_running ||
        !motor_control_fault_requires_acknowledge)
    {
        return false;
    }

    /*
     * Acknowledge chỉ xóa Break đã latched khi application đang stopped.
     * Nếu fault source vẫn còn active, hardware sẽ set BIF lại và hàm trả false.
     * Caller vẫn phải gọi motor_control_app_start() riêng; AOE = 0 không cho phép
     * thao tác acknowledge tự restart PWM.
     */
    tim1_pwm_stop();
    if (tim1_pwm_fault_is_active())
    {
        return false;
    }

    motor_control_fault_requires_acknowledge = false;
    return true;
}

void motor_control_app_process(void)
{
    if (motor_control_is_running && tim1_pwm_fault_is_active())
    {
        motor_control_fault_requires_acknowledge = true;
        tim1_pwm_stop();
        foc_current_loop_reset(&motor_control_current_loop);
        motor_control_is_running = false;
    }
}

void motor_control_app_adc_jeos_irq(void)
{
    adc_current_raw_samples_t raw_samples;
    motor_control_current_sample_t sample;
    motor_control_duty_cycle_t duty_cycle;
    current_sampling_plan_t next_sampling_plan;
    uint32_t start_cycle;

    if (!adc_current_jeos_is_ready())
    {
        return;
    }

    start_cycle = timing_instrumentation_begin();
    if (!adc_current_read_raw_samples(&raw_samples) ||
        !current_sampling_decode_raw(&raw_samples, &motor_control_active_sampling_plan,
                                     &motor_control_sampling_configuration, &sample))
    {
        return;
    }

    if (motor_control_is_running &&
        foc_current_loop_run(&motor_control_current_loop, &sample,
                             motor_control_electrical_angle_radians, &duty_cycle))
    {
        /* REQ 2: TODO 2 - Nạp ba duty vào TIM1 qua driver boundary. */
        (void)tim1_pwm_set_duty_cycle(&duty_cycle);
        next_sampling_plan = current_sampling_select_plan(&duty_cycle,
                                                           &motor_control_sampling_configuration);
        if (next_sampling_plan.valid &&
            adc_current_schedule_next_pair(next_sampling_plan.adc1_phase,
                                           next_sampling_plan.adc2_phase))
        {
            motor_control_active_sampling_plan = next_sampling_plan;
        }
    }

    foc_current_loop_record_execution_cycles(
        &motor_control_current_loop,
        timing_instrumentation_elapsed_cycles(start_cycle));
}

void motor_control_app_set_electrical_angle_for_prototype(float angle_radians)
{
    motor_control_electrical_angle_radians = angle_radians;
}

void ADC1_2_IRQHandler(void)
{
    motor_control_app_adc_jeos_irq();
}
