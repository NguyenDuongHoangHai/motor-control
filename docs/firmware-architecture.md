# Kiến trúc và bản đồ source firmware

Tài liệu này trả lời hai câu hỏi: source nằm ở đâu và dữ liệu đi qua những API
nào. Nguyên lý motor control được giải thích trong `project-overview.md`; bằng
chứng build và hardware nằm trong `verification-plan.md`.

## 1. Source tree

Tree dưới đây chỉ liệt kê file do project sở hữu. CMSIS, local toolchain và
build output được thu gọn vì không phải nơi sửa behavior của project.

```text
Firmware/
├── Inc/
│   ├── adc_current.h
│   ├── foc_current_loop.h
│   ├── motor_control_app.h
│   ├── motor_control_types.h
│   ├── platform.h
│   └── tim1_pwm.h
├── Src/
│   ├── adc_current.c
│   ├── foc_current_loop.c
│   ├── main.c
│   ├── motor_control_app.c
│   ├── platform.c
│   └── tim1_pwm.c
├── Support/
│   ├── Linker/
│   ├── Tests/
│   └── Makefile
├── Vendor/CMSIS/
└── Build/
```

Header có thể chỉ chứa type và prototype mà không tự tiêu tốn Flash/RAM. Nó chỉ
nên tồn tại khi là contract được nhiều translation unit sử dụng. Helper chỉ dùng
trong một file phải giữ `static` thay vì tạo thêm public header.

## 2. Boundary

Các boundary là trách nhiệm logic bên trong `Firmware`, không phải những tầng
framework hoặc thư mục ngang cấp:

```text
main
→ platform
→ motor_control_app
   ├── adc_current
   ├── sampling policy nội bộ
   ├── foc_current_loop
   └── tim1_pwm
```

- `platform` sở hữu clock, GPIO và DWT timing instrumentation.
- `adc_current` sở hữu register ADC1/ADC2.
- `tim1_pwm` sở hữu register TIM1.
- `foc_current_loop` sở hữu Clarke/Park, PI, saturation và SVPWM.
- `motor_control_app` sở hữu lifecycle, JEOS ISR và sampling policy.
- `main` chỉ khởi tạo và điều phối main loop.

Control không ghi trực tiếp TIM1/ADC. Driver không quyết định PI, SVPWM hoặc
phase nào tối ưu để đo ở chu kỳ kế tiếp.

## 3. Runtime flow

### 3.1 Initialization

```text
main
→ platform_init()
→ motor_control_app_init()
   → tim1_pwm_init()
   → adc_current_init()
   → enable ADC JEOS IRQ
   → tạo sampling plan ban đầu
   → foc_current_loop_init()
→ motor_control_app_start()
   → kiểm tra Break
   → tim1_pwm_start()
```

Việc `main()` tự gọi start chỉ phục vụ prototype MCU pin waveform. Nó không phải
bằng chứng power stage trên custom board được phép tự enable.

### 3.2 Current loop 20 kHz

TIM1 là nguồn timing; ADC JEOS là thời điểm CPU bắt đầu thuật toán sau khi cả
hai Injected conversion hoàn thành:

```text
TIM1 Bottom Peak
→ TRGO2
→ ADC1/ADC2 Injected conversion
→ ADC1_2_IRQHandler()
→ motor_control_app_adc_jeos_irq()
→ đọc hai raw sample
→ offset/scale và phục hồi phase thiếu
→ foc_current_loop_run()
→ DutyA/DutyB/DutyC
→ tim1_pwm_set_duty_cycle()
→ CCR preload
→ lập lịch hai ADC channel cho chu kỳ kế tiếp
```

### 3.3 Fault lifecycle

BKIN clear `MOE` bằng hardware. Main loop phát hiện fault qua
`motor_control_app_process()`, dừng TIM1 và reset PI. Vì `AOE = 0`, PWM không tự
restart; caller phải xử lý fault rồi gọi start lại.

## 4. Mục đích từng file

| File | Trách nhiệm | Không sở hữu |
| --- | --- | --- |
| `motor_control_types.h` | Type dùng chung cho phase, current sample và duty | Thuật toán hoặc register |
| `platform.h/.c` | Clock 170 MHz prototype, GPIO pin contract và DWT | FOC, TIM1/ADC behavior |
| `adc_current.h/.c` | Injected ADC, JEOS, raw sample và channel scheduling | Offset/gain thật, chọn phase tối ưu |
| `tim1_pwm.h/.c` | PWM, complementary output, dead-time, BKIN, TRGO2 và CCR | FOC hoặc fault recovery policy |
| `foc_current_loop.h/.c` | Clarke/Park, PI, anti-windup, voltage limit và SVPWM | ADC/TIM1 register |
| `motor_control_app.h/.c` | Ghép driver với control, lifecycle, ISR và sampling policy | Clock tree hoặc toán register |
| `main.c` | Thứ tự initialization và main loop | Chi tiết module |
| `Support/Makefile` | Compile/link target | Runtime behavior |
| `Support/Tests/` | Reference test toán học trên host | Hardware evidence |

## 5. Public API

### 5.1 Platform

| Hàm | Mục đích và side effect |
| --- | --- |
| `platform_init()` | Thiết lập clock/GPIO prototype và bật DWT cycle counter |
| `timing_instrumentation_begin()` | Trả về cycle counter tại đầu đoạn đo |
| `timing_instrumentation_elapsed_cycles()` | Tính số cycle đã trôi qua, kể cả counter wrap |

### 5.2 Application

| Hàm | Mục đích và side effect |
| --- | --- |
| `motor_control_app_init()` | Khởi tạo PWM, ADC, sampling state và FOC state |
| `motor_control_app_start()` | Bật PWM nếu initialization hợp lệ và Break không active |
| `motor_control_app_process()` | Xử lý fault lifecycle ngoài fast ISR |
| `motor_control_app_adc_jeos_irq()` | Chạy một vòng sample → FOC → duty trong JEOS IRQ |
| `motor_control_app_set_electrical_angle_for_prototype()` | Cấp góc điện minh họa cho đến khi có Encoder/Hall contract |

`ADC1_2_IRQHandler()` là symbol bắt buộc bởi vector table và chỉ forward vào
application IRQ API.

### 5.3 FOC current loop

| Hàm | Mục đích và side effect |
| --- | --- |
| `foc_current_loop_init()` | Khởi tạo PI, Vbus/PWM model và CORDIC |
| `foc_current_loop_reset()` | Xóa integrator sau stop/fault |
| `foc_current_loop_set_current_reference()` | Cập nhật `Id_ref` và `Iq_ref` |
| `foc_current_loop_run()` | Biến current sample và góc điện thành ba duty |
| `foc_current_loop_record_execution_cycles()` | Lưu cycle gần nhất và worst-case |

### 5.4 ADC current

| Hàm | Mục đích và side effect |
| --- | --- |
| `adc_current_init()` | Cấu hình ADC1/ADC2 Injected conversion từ TIM1_TRGO2 |
| `adc_current_enable_jeos_interrupt()` | Cho phép ADC1_2 IRQ sau khi application path sẵn sàng |
| `adc_current_jeos_is_ready()` | Kiểm tra và xác nhận cả hai ADC đã hoàn thành |
| `adc_current_schedule_next_pair()` | Ghi hai channel cho trigger kế tiếp |
| `adc_current_read_raw_samples()` | Đọc hai JDR raw code; chưa chuyển thành ampere |
| `adc_current_calculate_phase_c()` | Helper REQ1 tính phase C từ hai dòng signed đã hiệu chỉnh |

### 5.5 TIM1 PWM

| Hàm | Mục đích và side effect |
| --- | --- |
| `tim1_pwm_init()` | Cấu hình time base, CH1-CH4, dead-time, BKIN và TRGO2 |
| `tim1_pwm_set_compare_ticks()` | Ghi đồng bộ ba CCR preload bằng timer ticks |
| `tim1_pwm_set_duty_cycle()` | Đổi ba duty chuẩn hóa thành CCR preload |
| `tim1_pwm_get_period_ticks()` | Trả về period model dùng để đổi duty |
| `tim1_pwm_fault_is_active()` | Đọc trạng thái Break từ hardware |
| `tim1_pwm_start()` | Bật counter rồi bật `MOE` nếu không có Break |
| `tim1_pwm_stop()` | Clear `MOE`, dừng counter và clear Break flag bằng software |

## 6. Nhóm helper nội bộ

Không cần lập tài liệu riêng cho từng helper nhỏ. Các hàm `static` được nhóm
theo trách nhiệm:

| File | Nhóm helper |
| --- | --- |
| `motor_control_app.c` | Ước lượng low-side window, chọn hai phase, offset/scale và phục hồi phase thiếu |
| `foc_current_loop.c` | Clamp/sqrt, CORDIC sin-cos, Clarke/Park, PI, vector limit và SVPWM |
| `adc_current.c` | ADC regulator/calibration, JSQR encoding và phase-to-channel mapping |
| `tim1_pwm.c` | Time base, channel mode, dead-time, Break và Bottom Peak marker |
| `platform.c` | Clock tree, GPIO alternate/analog mode và DWT |

Chỉ nâng helper thành public API khi có caller thứ hai hoặc cần một contract độc
lập có thể kiểm thử/thay thế.

## 7. Mapping requirement sang source

| Requirement | Module owner |
| --- | --- |
| REQ1 PWM 20 kHz, complementary pair, dead-time | `tim1_pwm` |
| REQ1 BKIN và software restart | `tim1_pwm` + `motor_control_app` |
| REQ1 Bottom Peak/TRGO2 và Injected ADC | `tim1_pwm` + `adc_current` |
| REQ1/REQ2 current reconstruction | Sampling policy nội bộ của `motor_control_app` |
| REQ2 Clarke/Park/Inverse Park | `foc_current_loop` |
| REQ2 PI d/q và anti-windup | `foc_current_loop` |
| REQ2 voltage limit và SVPWM | `foc_current_loop` |
| REQ2 ISR execution budget | `motor_control_app` + `platform` instrumentation |

## 8. Đọc source theo thứ tự

1. `project-overview.md` để nắm bài toán vật lý và mental model.
2. `motor_control_app.h/.c` để thấy toàn bộ runtime flow.
3. `foc_current_loop.h/.c` để đọc thuật toán REQ2.
4. `tim1_pwm.h/.c` và `adc_current.h/.c` để đọc peripheral REQ1.
5. `platform.h/.c` và `main.c` để đọc startup/lifecycle.
6. `reference/open-items.md` và `verification-plan.md` để biết claim nào chưa
   có hardware evidence.

## 9. Đặt thay đổi mới ở đâu?

- Clock, GPIO hoặc DWT: `platform`.
- TIM1 register hoặc output lifecycle: `tim1_pwm`.
- ADC register hoặc raw sample: `adc_current`.
- Clarke/Park, PI hoặc SVPWM: `foc_current_loop`.
- ISR flow, chọn phase hoặc fault orchestration: `motor_control_app`.
- Type chỉ dùng trong một `.c`: giữ private trong file đó.
- Type thực sự dùng chung từ hai module trở lên: đặt trong
  `motor_control_types.h`.

Không tạo module mới chỉ để chứa một struct hoặc một helper chưa có caller độc
lập.

## 10. Quyết định và giới hạn

- CH1-CH3 dùng PWM Mode 1; CH4 Mode 2 chỉ làm Bottom Peak marker nội bộ.
- `AOE = 0`: Break không tự restart PWM.
- CORDIC là backend sin/cos cho target STM32G474.
- Dynamic 3-shunt scheduling và JSQR update vẫn cần hardware validation.
- Pin mapping, calibration, safe state và timing phụ thuộc
  `reference/open-items.md`.
