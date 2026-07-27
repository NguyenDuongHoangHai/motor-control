# Requirement Summary

This file preserves the technical scope used to implement the source code. The
original assessment PDF and the written interview answers are intentionally
excluded from this repository and are delivered separately by email.

## Product context

The exercise represents the peripheral layer of an STM32-based three-phase
motor inverter. TIM1 generates the gate timing, a hardware Break input protects
the power stage, and two ADCs acquire phase-current feedback at a timer-defined
sampling point.

## Required source tasks

- Configure TIM1 to generate 20 kHz center-aligned PWM.
- Generate three high-side PWM outputs and their three complementary outputs.
- Insert 1.2 microseconds of dead-time between complementary transitions.
- Use TIM1 BKIN as the hardware over-current shutdown path.
- Generate a Bottom Peak synchronization marker through TIM1 TRGO2.
- Trigger ADC1 and ADC2 injected conversions from TIM1 TRGO2 and reconstruct
  the third phase current from:

```text
I_C = -(I_A + I_B)
```

## Fixed implementation model

- MCU model: STM32G474.
- Register access: CMSIS direct register.
- TIM1 clock working assumption: 170 MHz.
- TIM1 prescaler: `PSC = 0`.
- TIM1 auto-reload value: `ARR = 4250`.
- Initial phase compare values: `CCR1 = CCR2 = CCR3 = 2125`.
- Dead-time code: `DTG = 0xA6`.
- Break automatic output enable: `AOE = 0`.
- ADC illustration: ADC1 channel 1 measures raw phase A and ADC2 channel 2
  measures raw phase B.

## Assumptions and hardware dependencies

The source intentionally labels values that cannot be confirmed without the
target schematic and board:

- Comparator fault polarity is assumed active-high.
- Gate-driver inputs are assumed active-high.
- ADC12 clock is modeled as 42.5 MHz.
- ADC sample time is modeled as 12.5 cycles.
- TIM1 channel 4 in PWM Mode 2 with `CCR4 = 0` is used as the fixed Bottom Peak
  marker for this exercise.
- GPIO mappings, analog settling, current-sense offset/gain, safe output state
  and Break latency require board-level verification.

## Verification boundary

The source has passed compile-only checking with warnings treated as errors.
It has not been executed on a board, observed with an oscilloscope or validated
against a production inverter.

