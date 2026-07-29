# Project Context

## Overview

Đây là project thử nghiệm firmware cho vi điều khiển STM32. Project ưu tiên khả
năng kiểm soát source code, hiểu rõ behavior và làm rõ bài toán trước khi viết
implementation.

- Ngôn ngữ: C.
- Môi trường mục tiêu: STM32 MCU.
- Project được tạo thủ công, không phụ thuộc vào code generator.
- Cấu trúc và coding convention dành cho firmware MCU, không theo Linux.

## Current Stage

Project đã có firmware prototype tích hợp REQ1 và REQ2, compile/link được cho
STM32G474RET6; chưa được chạy và đo trên board.

### Current Project Decisions

- Target prototype: `STM32G474RET6`, Cortex-M4F.
- Clock model: HSI16/PLL tạo SYSCLK và TIM1 clock `170 MHz`.
- Board pin contract tham chiếu: NUCLEO-G474RE; custom power stage vẫn là
  hardware dependency.
- Source C truy cập register qua CMSIS, không dùng HAL/LL hoặc code generator.
- Source do project sở hữu được gom trong `Firmware/Inc` và `Firmware/Src`.
- REQ1 cung cấp PWM, ADC timing và Break protection; REQ2 cung cấp current-loop
  FOC và SVPWM.

### Current Implementation

REQ1 được giữ trong hai peripheral module:

- `tim1_pwm`: Center-aligned PWM 20 kHz, ba complementary pair, dead-time
  1,2 us, BKIN với `AOE = 0`, CH4/TRGO2 làm Bottom Peak marker và cập nhật đồng
  bộ `CCR1..3`.
- `adc_current`: ADC1/ADC2 Injected conversion từ TIM1_TRGO2, JEOS status, raw
  sample và lập lịch channel cho trigger kế tiếp.

REQ2 và luồng tích hợp được tổ chức như sau:

- `foc_current_loop`: CORDIC sin/cos, Clarke/Park, PI d/q, anti-windup, voltage
  saturation, Inverse Park và SVPWM.
- `motor_control_app`: lifecycle, ADC JEOS ISR, sampling policy, offset/scale
  minh họa, chọn hai phase và phục hồi phase còn lại từ
  `I_A + I_B + I_C = 0`.
- `platform`: clock/GPIO prototype và DWT cycle instrumentation.
- `main`: initialization và main-loop fault processing.

REQ1 baseline ban đầu minh họa ADC1 đo Phase A, ADC2 đo Phase B và tính Phase C.
Prototype tích hợp hiện tại có thể lập lịch động hai phase theo duty của chu kỳ
trước. Đây là hai phạm vi khác nhau, không được trình bày như cùng một behavior.

### Available Evidence

- Full source đã compile/link bằng Arm GNU Toolchain `15.2.1` cho
  STM32G474RET6 với `-Wall -Wextra -Werror`.
- ELF, BIN và MAP được sinh từ startup CMSIS chính thức cùng linker script của
  target.
- Host reference test cho control math đã pass.
- Các evidence trên chỉ xác nhận build/reference math, không xác nhận waveform,
  analog accuracy, ISR deadline hoặc khả năng điều khiển motor.

### Not Yet Verified

- Clock 170 MHz và pin mapping chưa được đo trên target.
- PWM polarity, dead-time, Bottom Peak marker và safe output state chưa được
  quan sát bằng oscilloscope.
- Comparator polarity, threshold và BKIN latency chưa được fault-inject.
- Current-sense offset/gain, settling, minimum sampling window và bootstrap
  refresh time chưa có schematic/measurement.
- JSQR update timing, CORDIC convention và JEOS ISR dưới 12 us chưa được xác
  nhận trên MCU.
- Motor parameter, electrical-angle contract, Vbus scale và PI tuning chưa có
  dữ liệu phần cứng.

Chi tiết từng dependency và điều kiện đóng nằm trong `reference/open-items.md`;
checklist evidence nằm trong `docs/verification-plan.md`.

Khi chuyển giai đoạn, AI phải giải thích nội dung thay đổi và được người dùng
phê duyệt trước khi cập nhật file này.

## Role of Nothan-OS

Nothan-OS chỉ là tài liệu mẫu để học cách:

- Tạo file điều phối AI.
- Tổ chức index và reference.
- Phân biệt hard rule với tài liệu giải thích chi tiết.
- Dẫn AI đến đúng tài liệu theo từng task.

Mọi kiến trúc kernel, driver, hardware fact, naming hoặc implementation của
Nothan-OS không có giá trị kỹ thuật đối với project này.

## Current Source Structure

Toàn bộ source do project sở hữu được gom dưới `Firmware` để review theo một
luồng. Các ranh giới Platform/Application/Control/Driver vẫn tồn tại qua API và
tên module, không được nhân thành nhiều thư mục ngang cấp.

```text
Firmware/
├── Inc/          # Header của project
├── Src/          # Main, App, Control, peripheral và Platform
├── Vendor/
│   └── CMSIS/    # Vendor dependency giữ nguyên
├── Support/      # Makefile, linker, test và local toolchain
└── Build/        # ELF, BIN và MAP được sinh ra
```

Startup và system source chính thức được build trực tiếp từ
`Firmware/Vendor/CMSIS`, không copy hoặc sửa vendor source.
