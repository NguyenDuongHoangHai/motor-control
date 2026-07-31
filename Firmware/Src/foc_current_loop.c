#include "foc_current_loop.h"

#include <math.h>
#include <stddef.h>

#include "stm32g474xx.h"

#define FOC_SAMPLE_PERIOD_SECONDS (0.00005f)
#define FOC_PWM_PERIOD_SECONDS (0.00005f)
#define FOC_DC_BUS_VOLTAGE (48.0f)
#define FOC_INVERSE_SQRT_3 (0.57735026919f)
#define FOC_SQRT_3_OVER_2 (0.86602540378f)
#define FOC_PI (3.14159265359f)
#define FOC_Q31_SCALE (2147483647.0f)
#define FOC_CORDIC_COSINE_FUNCTION (0UL)
#define FOC_CORDIC_PRECISION_24_CYCLES (6UL << CORDIC_CSR_PRECISION_Pos)

typedef struct
{
    float alpha;
    float beta;
} foc_alpha_beta_t;

typedef struct
{
    float d;
    float q;
} foc_dq_t;

typedef struct
{
    uint8_t sector;
    float active_vector_1_seconds;
    float active_vector_2_seconds;
    float zero_vector_seconds;
    bool saturated;
} foc_svpwm_status_t;

static float foc_clamp(float value, float minimum, float maximum)
{
    if (value < minimum)
    {
        return minimum;
    }
    if (value > maximum)
    {
        return maximum;
    }
    return value;
}

static void foc_current_pi_init(foc_current_pi_t *controller,
                                float proportional_gain,
                                float integral_gain,
                                float sample_period_seconds,
                                float output_minimum,
                                float output_maximum)
{
    controller->proportional_gain = proportional_gain;
    controller->integral_gain = integral_gain;
    controller->sample_period_seconds = sample_period_seconds;
    controller->integrator = 0.0f;
    controller->output_minimum = output_minimum;
    controller->output_maximum = output_maximum;
}

static float foc_current_pi_step(foc_current_pi_t *controller, float error)
{
    float proportional = controller->proportional_gain * error;
    float candidate_integrator = controller->integrator +
                                 (controller->integral_gain *
                                  controller->sample_period_seconds * error);
    float unsaturated = proportional + candidate_integrator;
    float output = foc_clamp(unsaturated,
                             controller->output_minimum,
                             controller->output_maximum);

    if ((unsaturated == output) ||
        ((unsaturated > controller->output_maximum) && (error < 0.0f)) ||
        ((unsaturated < controller->output_minimum) && (error > 0.0f)))
    {
        controller->integrator = candidate_integrator;
    }
    return output;
}

static void foc_current_pi_apply_tracking(foc_current_pi_t *controller,
                                          float applied_minus_requested)
{
    controller->integrator = foc_clamp(controller->integrator + applied_minus_requested,
                                       controller->output_minimum,
                                       controller->output_maximum);
}

static bool foc_sin_cos(float electrical_angle_radians,
                        float *sin_theta,
                        float *cos_theta)
{
    float normalized_angle;
    int32_t cordic_argument;
    int32_t cordic_cosine;
    int32_t cordic_sine;

    if ((sin_theta == NULL) || (cos_theta == NULL))
    {
        return false;
    }

    normalized_angle = electrical_angle_radians;
    while (normalized_angle > FOC_PI)
    {
        normalized_angle -= 2.0f * FOC_PI;
    }
    while (normalized_angle < -FOC_PI)
    {
        normalized_angle += 2.0f * FOC_PI;
    }

    /* ASSUMPTION MC-03: Q1.31 phase input returns cosine then sine. */
    cordic_argument = (int32_t)((normalized_angle / FOC_PI) * FOC_Q31_SCALE);
    CORDIC->CSR = FOC_CORDIC_COSINE_FUNCTION |
                  FOC_CORDIC_PRECISION_24_CYCLES |
                  CORDIC_CSR_NRES;
    CORDIC->WDATA = (uint32_t)cordic_argument;
    while ((CORDIC->CSR & CORDIC_CSR_RRDY) == 0UL)
    {
    }

    cordic_cosine = (int32_t)CORDIC->RDATA;
    cordic_sine = (int32_t)CORDIC->RDATA;
    *cos_theta = (float)cordic_cosine / FOC_Q31_SCALE;
    *sin_theta = (float)cordic_sine / FOC_Q31_SCALE;
    return true;
}

static foc_alpha_beta_t foc_clarke_transform(
    const motor_control_phase_current_t *currents)
{
    /* REQ 2: TODO 3 - Biến đổi Clarke từ dòng ba pha sang alpha-beta. */
    foc_alpha_beta_t result;

    result.alpha = currents->phase_a;
    result.beta = (currents->phase_a + (2.0f * currents->phase_b)) *
                  FOC_INVERSE_SQRT_3;
    return result;
}

static foc_dq_t foc_park_transform(foc_alpha_beta_t alpha_beta,
                                   float sin_theta,
                                   float cos_theta)
{
    /* REQ 2: TODO 3 - Biến đổi Park từ alpha-beta sang d-q. */
    foc_dq_t result;

    result.d = (alpha_beta.alpha * cos_theta) + (alpha_beta.beta * sin_theta);
    result.q = (-alpha_beta.alpha * sin_theta) + (alpha_beta.beta * cos_theta);
    return result;
}

static foc_alpha_beta_t foc_inverse_park_transform(foc_dq_t dq,
                                                   float sin_theta,
                                                   float cos_theta)
{
    foc_alpha_beta_t result;

    result.alpha = (dq.d * cos_theta) - (dq.q * sin_theta);
    result.beta = (dq.d * sin_theta) + (dq.q * cos_theta);
    return result;
}

static uint8_t foc_svpwm_determine_sector(foc_alpha_beta_t voltage)
{
    /* REQ 2: TODO 4 - Xác định sector SVPWM. */
    float x = voltage.beta;
    float y = (FOC_SQRT_3_OVER_2 * voltage.alpha) - (0.5f * voltage.beta);
    float z = (-FOC_SQRT_3_OVER_2 * voltage.alpha) - (0.5f * voltage.beta);
    uint8_t code = ((x >= 0.0f) ? 4U : 0U) |
                   ((y >= 0.0f) ? 2U : 0U) |
                   ((z >= 0.0f) ? 1U : 0U);

    switch (code)
    {
        case 6U:
            return 1U;
        case 4U:
            return 2U;
        case 5U:
            return 3U;
        case 1U:
            return 4U;
        case 3U:
            return 5U;
        case 2U:
            return 6U;
        default:
            return 0U;
    }
}

static bool foc_svpwm_generate(foc_alpha_beta_t voltage_alpha_beta,
                               float dc_bus_voltage,
                               float pwm_period_seconds,
                               motor_control_duty_cycle_t *duty_cycle,
                               foc_svpwm_status_t *status)
{
    /* REQ 2: TODO 4 - Tính T1, T2, T0 và duty ba pha. */
    float voltage_magnitude;
    float voltage_limit;
    float scale = 1.0f;
    float phase_a;
    float phase_b;
    float phase_c;
    float maximum;
    float minimum;
    float middle;
    float common_mode;
    float duty_minimum;
    float duty_middle;
    float duty_maximum;

    if ((duty_cycle == NULL) || (status == NULL) || (dc_bus_voltage <= 0.0f) ||
        (pwm_period_seconds <= 0.0f))
    {
        return false;
    }

    voltage_limit = dc_bus_voltage * FOC_INVERSE_SQRT_3;
    voltage_magnitude = sqrtf(
        (voltage_alpha_beta.alpha * voltage_alpha_beta.alpha) +
        (voltage_alpha_beta.beta * voltage_alpha_beta.beta));
    status->saturated = voltage_magnitude > voltage_limit;
    if (status->saturated)
    {
        scale = voltage_limit / voltage_magnitude;
        voltage_alpha_beta.alpha *= scale;
        voltage_alpha_beta.beta *= scale;
    }

    phase_a = voltage_alpha_beta.alpha;
    phase_b = (-0.5f * voltage_alpha_beta.alpha) +
              (FOC_SQRT_3_OVER_2 * voltage_alpha_beta.beta);
    phase_c = (-0.5f * voltage_alpha_beta.alpha) -
              (FOC_SQRT_3_OVER_2 * voltage_alpha_beta.beta);

    maximum = phase_a;
    if (phase_b > maximum)
    {
        maximum = phase_b;
    }
    if (phase_c > maximum)
    {
        maximum = phase_c;
    }
    minimum = phase_a;
    if (phase_b < minimum)
    {
        minimum = phase_b;
    }
    if (phase_c < minimum)
    {
        minimum = phase_c;
    }
    middle = phase_a + phase_b + phase_c - maximum - minimum;

    common_mode = -0.5f * (maximum + minimum);
    duty_cycle->phase_a = foc_clamp(
        0.5f + ((phase_a + common_mode) / dc_bus_voltage), 0.0f, 1.0f);
    duty_cycle->phase_b = foc_clamp(
        0.5f + ((phase_b + common_mode) / dc_bus_voltage), 0.0f, 1.0f);
    duty_cycle->phase_c = foc_clamp(
        0.5f + ((phase_c + common_mode) / dc_bus_voltage), 0.0f, 1.0f);

    duty_minimum = 0.5f + ((minimum + common_mode) / dc_bus_voltage);
    duty_middle = 0.5f + ((middle + common_mode) / dc_bus_voltage);
    duty_maximum = 0.5f + ((maximum + common_mode) / dc_bus_voltage);
    status->sector = foc_svpwm_determine_sector(voltage_alpha_beta);
    status->active_vector_1_seconds =
        (duty_middle - duty_minimum) * pwm_period_seconds;
    status->active_vector_2_seconds =
        (duty_maximum - duty_middle) * pwm_period_seconds;
    status->zero_vector_seconds =
        (1.0f - (duty_maximum - duty_minimum)) * pwm_period_seconds;
    return true;
}

static void foc_field_weakening_reset(foc_field_weakening_t *controller,
                                      float id_reference,
                                      float iq_reference)
{
    controller->integrator = 0.0f;
    controller->previous_requested_voltage_magnitude = 0.0f;
    controller->id_adjustment = 0.0f;
    controller->limited_id_reference = id_reference;
    controller->limited_iq_reference = iq_reference;
}

static void foc_field_weakening_step(foc_current_loop_t *loop,
                                     float *limited_id_reference,
                                     float *limited_iq_reference)
{
    foc_field_weakening_t *controller = &loop->field_weakening;
    float voltage_limit;
    float voltage_margin;
    float voltage_error;
    float integrator_delta;
    float candidate_integrator;
    float base_id_reference;
    float minimum_id_adjustment;
    float unsaturated_id_adjustment;
    float id_adjustment;
    float current_limit_squared;
    float id_reference_squared;
    float current_margin_squared;
    float iq_limit;

    *limited_id_reference = loop->id_reference;
    *limited_iq_reference = loop->iq_reference;
    if (!controller->enabled)
    {
        controller->limited_id_reference = *limited_id_reference;
        controller->limited_iq_reference = *limited_iq_reference;
        return;
    }

    voltage_limit = loop->dc_bus_voltage * FOC_INVERSE_SQRT_3;
    voltage_margin =
        voltage_limit * controller->configuration.voltage_margin_ratio;

    /* REQ 3: TODO 1 - Tính sai lệch điện áp so với voltage margin. */
    voltage_error =
        controller->previous_requested_voltage_magnitude - voltage_margin;

    /* REQ 3: TODO 2 - Tạo Id âm và taper về 0 khi hết bão hòa điện áp. */
    base_id_reference = foc_clamp(
        loop->id_reference,
        controller->configuration.minimum_id_reference,
        controller->configuration.maximum_current);
    minimum_id_adjustment =
        controller->configuration.minimum_id_reference - base_id_reference;
    controller->integrator = foc_clamp(
        controller->integrator,
        minimum_id_adjustment,
        0.0f);
    integrator_delta =
        -controller->configuration.integral_gain *
        loop->d_axis.sample_period_seconds * voltage_error;
    candidate_integrator = controller->integrator + integrator_delta;
    unsaturated_id_adjustment =
        (-controller->configuration.proportional_gain * voltage_error) +
        candidate_integrator;
    id_adjustment = foc_clamp(
        unsaturated_id_adjustment,
        minimum_id_adjustment,
        0.0f);
    /*
     * Chặn tích lũy âm khi Id adjustment đã chạm giới hạn dưới.
     * Delta dương luôn được phép vì nó đưa integrator âm trở lại 0.
     */
    if ((unsaturated_id_adjustment >= minimum_id_adjustment) ||
        (integrator_delta > 0.0f))
    {
        controller->integrator = foc_clamp(
            candidate_integrator,
            minimum_id_adjustment,
            0.0f);
    }

    controller->id_adjustment = id_adjustment;
    *limited_id_reference = base_id_reference + id_adjustment;

    /* REQ 3: TODO 3 - Giới hạn Iq theo vòng tròn dòng điện. */
    current_limit_squared =
        controller->configuration.maximum_current *
        controller->configuration.maximum_current;
    id_reference_squared =
        *limited_id_reference * *limited_id_reference;
    current_margin_squared = foc_clamp(
        current_limit_squared - id_reference_squared,
        0.0f,
        current_limit_squared);
    iq_limit = sqrtf(current_margin_squared);
    *limited_iq_reference = foc_clamp(loop->iq_reference, -iq_limit, iq_limit);

    controller->limited_id_reference = *limited_id_reference;
    controller->limited_iq_reference = *limited_iq_reference;
}

void foc_current_loop_init(foc_current_loop_t *loop)
{
    float voltage_limit;

    if (loop == NULL)
    {
        return;
    }

    RCC->AHB1ENR |= RCC_AHB1ENR_CORDICEN;
    (void)RCC->AHB1ENR;

    /* ASSUMPTION: illustrative Vbus and PI gains until MC-01/SYS-01 are closed. */
    loop->dc_bus_voltage = FOC_DC_BUS_VOLTAGE;
    loop->pwm_period_seconds = FOC_PWM_PERIOD_SECONDS;
    voltage_limit = loop->dc_bus_voltage * FOC_INVERSE_SQRT_3;
    foc_current_pi_init(&loop->d_axis, 0.10f, 10.0f, FOC_SAMPLE_PERIOD_SECONDS,
                        -voltage_limit, voltage_limit);
    foc_current_pi_init(&loop->q_axis, 0.10f, 10.0f, FOC_SAMPLE_PERIOD_SECONDS,
                        -voltage_limit, voltage_limit);
    loop->id_reference = 0.0f;
    loop->iq_reference = 0.0f;
    loop->field_weakening.configuration.proportional_gain = 0.0f;
    loop->field_weakening.configuration.integral_gain = 0.0f;
    loop->field_weakening.configuration.voltage_margin_ratio = 0.0f;
    loop->field_weakening.configuration.minimum_id_reference = 0.0f;
    loop->field_weakening.configuration.maximum_current = 0.0f;
    loop->field_weakening.enabled = false;
    foc_field_weakening_reset(&loop->field_weakening,
                              loop->id_reference,
                              loop->iq_reference);
    loop->current_loop_count = 0UL;
    loop->invalid_sample_count = 0UL;
    loop->last_algorithm_cycles = 0UL;
    loop->worst_algorithm_cycles = 0UL;
}

void foc_current_loop_reset(foc_current_loop_t *loop)
{
    if (loop != NULL)
    {
        loop->d_axis.integrator = 0.0f;
        loop->q_axis.integrator = 0.0f;
        foc_field_weakening_reset(&loop->field_weakening,
                                  loop->id_reference,
                                  loop->iq_reference);
    }
}

void foc_current_loop_set_current_reference(foc_current_loop_t *loop,
                                            float id_reference,
                                            float iq_reference)
{
    if (loop != NULL)
    {
        loop->id_reference = id_reference;
        loop->iq_reference = iq_reference;
    }
}

bool foc_current_loop_configure_field_weakening(
    foc_current_loop_t *loop,
    const foc_field_weakening_configuration_t *configuration)
{
    if ((loop == NULL) || (configuration == NULL) ||
        !isfinite(configuration->proportional_gain) ||
        !isfinite(configuration->integral_gain) ||
        !isfinite(configuration->voltage_margin_ratio) ||
        !isfinite(configuration->minimum_id_reference) ||
        !isfinite(configuration->maximum_current) ||
        (configuration->proportional_gain < 0.0f) ||
        (configuration->integral_gain < 0.0f) ||
        (configuration->voltage_margin_ratio <= 0.0f) ||
        (configuration->voltage_margin_ratio > 1.0f) ||
        (configuration->minimum_id_reference > 0.0f) ||
        (configuration->maximum_current <= 0.0f) ||
        (configuration->minimum_id_reference <
         -configuration->maximum_current))
    {
        return false;
    }

    loop->field_weakening.configuration = *configuration;
    loop->field_weakening.enabled = true;
    foc_field_weakening_reset(&loop->field_weakening,
                              loop->id_reference,
                              loop->iq_reference);
    return true;
}

bool foc_current_loop_run(foc_current_loop_t *loop,
                          const motor_control_current_sample_t *sample,
                          float electrical_angle_radians,
                          motor_control_duty_cycle_t *duty_cycle)
{
    float sin_theta;
    float cos_theta;
    float voltage_limit;
    float voltage_magnitude;
    float requested_d;
    float requested_q;
    float applied_d;
    float applied_q;
    float limited_id_reference;
    float limited_iq_reference;
    float scale = 1.0f;
    foc_alpha_beta_t current_alpha_beta;
    foc_alpha_beta_t voltage_alpha_beta;
    foc_dq_t current_dq;
    foc_dq_t voltage_dq;
    foc_svpwm_status_t svpwm_status;

    if ((loop == NULL) || (sample == NULL) || (duty_cycle == NULL) || !sample->valid)
    {
        if (loop != NULL)
        {
            loop->invalid_sample_count++;
        }
        return false;
    }

    if (!foc_sin_cos(electrical_angle_radians, &sin_theta, &cos_theta))
    {
        return false;
    }

    current_alpha_beta = foc_clarke_transform(&sample->currents);
    current_dq = foc_park_transform(current_alpha_beta, sin_theta, cos_theta);
    foc_field_weakening_step(loop,
                             &limited_id_reference,
                             &limited_iq_reference);

    /* REQ 2: TODO 1 - Chạy hai PI current controller cho trục d và q. */
    requested_d = foc_current_pi_step(&loop->d_axis,
                                      limited_id_reference - current_dq.d);
    requested_q = foc_current_pi_step(&loop->q_axis,
                                      limited_iq_reference - current_dq.q);

    voltage_limit = loop->dc_bus_voltage * FOC_INVERSE_SQRT_3;
    voltage_magnitude = sqrtf((requested_d * requested_d) +
                              (requested_q * requested_q));
    loop->field_weakening.previous_requested_voltage_magnitude =
        voltage_magnitude;
    if (voltage_magnitude > voltage_limit)
    {
        scale = voltage_limit / voltage_magnitude;
    }
    applied_d = requested_d * scale;
    applied_q = requested_q * scale;
    foc_current_pi_apply_tracking(&loop->d_axis, applied_d - requested_d);
    foc_current_pi_apply_tracking(&loop->q_axis, applied_q - requested_q);

    voltage_dq.d = applied_d;
    voltage_dq.q = applied_q;
    voltage_alpha_beta = foc_inverse_park_transform(
        voltage_dq, sin_theta, cos_theta);

    /* REQ 2: TODO 2 - Chạy SVPWM để tạo DutyA, DutyB và DutyC. */
    if (!foc_svpwm_generate(voltage_alpha_beta,
                            loop->dc_bus_voltage,
                            loop->pwm_period_seconds,
                            duty_cycle,
                            &svpwm_status))
    {
        return false;
    }

    loop->current_loop_count++;
    return true;
}

void foc_current_loop_record_execution_cycles(foc_current_loop_t *loop,
                                              uint32_t elapsed_cycles)
{
    if (loop != NULL)
    {
        loop->last_algorithm_cycles = elapsed_cycles;
        if (elapsed_cycles > loop->worst_algorithm_cycles)
        {
            loop->worst_algorithm_cycles = elapsed_cycles;
        }
    }
}
