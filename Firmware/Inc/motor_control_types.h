#ifndef FIRMWARE_MOTOR_CONTROL_TYPES_H
#define FIRMWARE_MOTOR_CONTROL_TYPES_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    MOTOR_CONTROL_PHASE_A = 0,
    MOTOR_CONTROL_PHASE_B,
    MOTOR_CONTROL_PHASE_C,
    MOTOR_CONTROL_PHASE_NONE
} motor_control_phase_t;

typedef struct
{
    float phase_a;
    float phase_b;
    float phase_c;
} motor_control_phase_current_t;

typedef struct
{
    float phase_a;
    float phase_b;
    float phase_c;
} motor_control_duty_cycle_t;

typedef struct
{
    motor_control_phase_current_t currents;
    motor_control_phase_t adc1_phase;
    motor_control_phase_t adc2_phase;
    motor_control_phase_t reconstructed_phase;
    bool valid;
} motor_control_current_sample_t;

#endif
