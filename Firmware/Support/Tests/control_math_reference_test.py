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


def field_weakening_step(integrator, previous_voltage_magnitude, id_command,
                         iq_command, proportional_gain, integral_gain,
                         sample_period, voltage_margin, minimum_id_reference,
                         maximum_current):
    voltage_error = previous_voltage_magnitude - voltage_margin
    base_id_reference = max(minimum_id_reference,
                            min(maximum_current, id_command))
    minimum_adjustment = minimum_id_reference - base_id_reference
    integrator = max(minimum_adjustment, min(0.0, integrator))
    integrator_delta = -integral_gain * sample_period * voltage_error
    candidate_integrator = integrator + integrator_delta
    unsaturated_adjustment = (
        -proportional_gain * voltage_error + candidate_integrator)
    adjustment = max(minimum_adjustment,
                     min(0.0, unsaturated_adjustment))
    if (unsaturated_adjustment >= minimum_adjustment or
            integrator_delta > 0.0):
        integrator = max(minimum_adjustment,
                         min(0.0, candidate_integrator))

    limited_id = base_id_reference + adjustment
    iq_limit = sqrt(max(0.0, maximum_current * maximum_current -
                        limited_id * limited_id))
    limited_iq = max(-iq_limit, min(iq_limit, iq_command))
    return integrator, limited_id, limited_iq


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


def test_field_weakening_and_current_circle():
    # REQ 3: TODO 1-3 - Voltage error, negative Id and current-circle limit.
    integrator, id_reference, iq_reference = field_weakening_step(
        integrator=0.0,
        previous_voltage_magnitude=30.0,
        id_command=0.0,
        iq_command=20.0,
        proportional_gain=1.0,
        integral_gain=10.0,
        sample_period=0.001,
        voltage_margin=25.0,
        minimum_id_reference=-10.0,
        maximum_current=20.0,
    )
    assert integrator < 0.0
    assert id_reference < 0.0
    assert id_reference * id_reference + iq_reference * iq_reference <= 400.0

    recovered_integrator, recovered_id, recovered_iq = field_weakening_step(
        integrator=integrator,
        previous_voltage_magnitude=20.0,
        id_command=0.0,
        iq_command=20.0,
        proportional_gain=1.0,
        integral_gain=10.0,
        sample_period=0.001,
        voltage_margin=25.0,
        minimum_id_reference=-10.0,
        maximum_current=20.0,
    )
    assert recovered_integrator > integrator
    assert recovered_id > id_reference
    assert recovered_iq >= iq_reference

    _, minimum_id, boundary_iq = field_weakening_step(
        integrator=0.0,
        previous_voltage_magnitude=30.0,
        id_command=-8.0,
        iq_command=20.0,
        proportional_gain=1.0,
        integral_gain=10.0,
        sample_period=0.001,
        voltage_margin=25.0,
        minimum_id_reference=-10.0,
        maximum_current=20.0,
    )
    assert minimum_id == -10.0
    boundary_current_squared = minimum_id * minimum_id + boundary_iq * boundary_iq
    assert boundary_current_squared <= 400.0 or isclose(
        boundary_current_squared, 400.0, rel_tol=1e-9)

    anti_windup_integrator, saturated_id, _ = field_weakening_step(
        integrator=0.0,
        previous_voltage_magnitude=30.0,
        id_command=-8.0,
        iq_command=0.0,
        proportional_gain=1.0,
        integral_gain=10.0,
        sample_period=0.001,
        voltage_margin=25.0,
        minimum_id_reference=-10.0,
        maximum_current=20.0,
    )
    assert anti_windup_integrator == 0.0
    assert saturated_id == -10.0

    _, positive_base_minimum_id, _ = field_weakening_step(
        integrator=0.0,
        previous_voltage_magnitude=30.0,
        id_command=5.0,
        iq_command=0.0,
        proportional_gain=3.0,
        integral_gain=0.0,
        sample_period=0.001,
        voltage_margin=25.0,
        minimum_id_reference=-10.0,
        maximum_current=20.0,
    )
    assert positive_base_minimum_id == -10.0

    _, near_circle_id, near_circle_iq = field_weakening_step(
        integrator=0.0,
        previous_voltage_magnitude=25.0,
        id_command=-19.999999,
        iq_command=20.0,
        proportional_gain=0.0,
        integral_gain=0.0,
        sample_period=0.001,
        voltage_margin=25.0,
        minimum_id_reference=-20.0,
        maximum_current=20.0,
    )
    near_circle_current_squared = (
        near_circle_id * near_circle_id + near_circle_iq * near_circle_iq)
    assert near_circle_current_squared <= 400.0 or isclose(
        near_circle_current_squared, 400.0, rel_tol=1e-9)


if __name__ == "__main__":
    test_clarke_park_round_trip()
    test_svpwm_zero_and_saturation()
    test_current_reconstruction_and_sampling_policy()
    test_pi_conditional_integration()
    test_field_weakening_and_current_circle()
    print("control math reference tests: PASS")
