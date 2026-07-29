#ifndef FIRMWARE_FOC_CURRENT_LOOP_H
#define FIRMWARE_FOC_CURRENT_LOOP_H

#include <stdbool.h>
#include <stdint.h>

#include "motor_control_types.h"

typedef struct
{
    float proportional_gain;
    float integral_gain;
    float sample_period_seconds;
    float integrator;
    float output_minimum;
    float output_maximum;
} foc_current_pi_t;

typedef struct
{
    foc_current_pi_t d_axis;
    foc_current_pi_t q_axis;
    float id_reference;
    float iq_reference;
    float dc_bus_voltage;
    float pwm_period_seconds;
    uint32_t current_loop_count;
    uint32_t invalid_sample_count;
    uint32_t last_algorithm_cycles;
    uint32_t worst_algorithm_cycles;
} foc_current_loop_t;

void foc_current_loop_init(foc_current_loop_t *loop);
void foc_current_loop_reset(foc_current_loop_t *loop);
void foc_current_loop_set_current_reference(foc_current_loop_t *loop,
                                            float id_reference,
                                            float iq_reference);
bool foc_current_loop_run(foc_current_loop_t *loop,
                          const motor_control_current_sample_t *sample,
                          float electrical_angle_radians,
                          motor_control_duty_cycle_t *duty_cycle);
void foc_current_loop_record_execution_cycles(foc_current_loop_t *loop,
                                              uint32_t elapsed_cycles);

#endif
