"""Reference tests for the equations implemented by the C control modules.

These tests run on the host without MCU registers. They validate mathematical invariants,
not the generated ARM binary or CORDIC peripheral timing.
"""

from math import isclose, sqrt

INV_SQRT_3 = 0.57735026919
SQRT_3_OVER_2 = 0.86602540378


def clarke(ia, ib, ic):
    del ic
    return ia, (ia + 2.0 * ib) * INV_SQRT_3


def park(alpha, beta, sine, cosine):
    return alpha * cosine + beta * sine, -alpha * sine + beta * cosine


def inverse_park(d_axis, q_axis, sine, cosine):
    return d_axis * cosine - q_axis * sine, d_axis * sine + q_axis * cosine


def svpwm(alpha, beta, vbus):
    limit = vbus * INV_SQRT_3
    magnitude = sqrt(alpha * alpha + beta * beta)
    if magnitude > limit:
        scale = limit / magnitude
        alpha *= scale
        beta *= scale
    va = alpha
    vb = -0.5 * alpha + SQRT_3_OVER_2 * beta
    vc = -0.5 * alpha - SQRT_3_OVER_2 * beta
    common = -0.5 * (max(va, vb, vc) + min(va, vb, vc))
    return tuple(0.5 + (value + common) / vbus for value in (va, vb, vc))


def select_two_phases(high_side_duty, minimum_low_side_duty):
    candidates = sorted(
        ((1.0 - duty, index) for index, duty in enumerate(high_side_duty)
         if 1.0 - duty >= minimum_low_side_duty),
        reverse=True,
    )
    return tuple(index for _, index in candidates[:2])


def pi_step(integrator, error, proportional_gain, integral_gain, sample_period,
            output_minimum, output_maximum):
    proportional = proportional_gain * error
    candidate = integrator + integral_gain * sample_period * error
    unsaturated = proportional + candidate
    output = max(output_minimum, min(output_maximum, unsaturated))
    if (unsaturated == output or
            (unsaturated > output_maximum and error < 0.0) or
            (unsaturated < output_minimum and error > 0.0)):
        integrator = candidate
    return output, integrator


def test_clarke_park_round_trip():
    alpha, beta = clarke(1.0, -0.5, -0.5)
    assert isclose(alpha, 1.0, abs_tol=1e-6)
    assert isclose(beta, 0.0, abs_tol=1e-6)
    d_axis, q_axis = park(alpha, beta, 0.0, 1.0)
    assert isclose(d_axis, alpha, abs_tol=1e-6)
    assert isclose(q_axis, beta, abs_tol=1e-6)
    restored_alpha, restored_beta = inverse_park(d_axis, q_axis, 0.0, 1.0)
    assert isclose(restored_alpha, alpha, abs_tol=1e-6)
    assert isclose(restored_beta, beta, abs_tol=1e-6)


def test_svpwm_zero_and_saturation():
    assert svpwm(0.0, 0.0, 48.0) == (0.5, 0.5, 0.5)
    duty = svpwm(100.0, -100.0, 48.0)
    assert all(0.0 <= value <= 1.0 for value in duty)


def test_current_reconstruction_and_sampling_policy():
    ia = 2.0
    ib = -0.75
    ic = -(ia + ib)
    assert isclose(ia + ib + ic, 0.0, abs_tol=1e-6)
    # Phase A has too little low-side window; policy must choose B and C.
    assert select_two_phases((0.95, 0.40, 0.50), 0.12) == (1, 2)


def test_pi_conditional_integration():
    output, integrator = pi_step(0.0, 10.0, 1.0, 10.0, 0.1, -1.0, 1.0)
    assert output == 1.0
    assert integrator == 0.0

    output, integrator = pi_step(integrator, -0.5, 1.0, 10.0, 0.1, -1.0, 1.0)
    assert output < 0.0
    assert integrator < 0.0


if __name__ == "__main__":
    test_clarke_park_round_trip()
    test_svpwm_zero_and_saturation()
    test_current_reconstruction_and_sampling_policy()
    test_pi_conditional_integration()
    print("control math reference tests: PASS")
