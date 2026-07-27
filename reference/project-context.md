# Project Context

## Tổng quan

Đây là project thử nghiệm firmware cho vi điều khiển STM32. Project ưu tiên khả
năng kiểm soát source code, hiểu rõ behavior và làm rõ bài toán trước khi viết
implementation.

- Ngôn ngữ: C.
- Môi trường mục tiêu: STM32 MCU.
- Project được tạo thủ công, không phụ thuộc vào code generator.
- Cấu trúc và coding convention dành cho firmware MCU, không theo Linux.

## Giai đoạn hiện tại

Project đã có hai module register-level triển khai sáu TODO trong requirement
ở mức compile-only; chưa tích hợp thành firmware chạy được trên board.

Trong giai đoạn này:

- Bộ rule, workflow và context chung tiếp tục được áp dụng.
- TODO 1-3 đã có implementation register-level trong module `tim1_pwm`.
- Source TODO 1-6 đã compile-check với Arm GNU Toolchain `15.2.1`,
  `-Wall -Wextra -Werror` và CMSIS STM32G474.
- Comment đã làm rõ software lifecycle, safe-state anchor, cập nhật đồng bộ
  ba duty cycle và ranh giới giữa register fact với working assumption.
- STM32G474 với TIM1 clock `170 MHz` được dùng làm working assumption cho học
  tập, không phải hardware fact của board chưa được cung cấp.
- TODO 4-6 đã có implementation register-level: BKIN với `AOE = 0`, TIM1 TRGO2
  tại Bottom Peak và ADC1/ADC2 Injected Channels. Phase C được tính bằng
  `I_C = -(I_A + I_B)` từ hai dòng đã hiệu chỉnh offset/gain.
- Source dùng các working assumption được đánh dấu `ASSUMPTION`: fault
  comparator active-high, ADC12 clock `42.5 MHz`, sample time `12.5 cycles`
  và CH4/PWM Mode 2/CCR4 = 0 làm Bottom Peak marker minh họa cố định.
- Thời gian chờ ADC regulator là `20 us`, theo giá trị lớn nhất
  `tADCVREG_STUP` trong STM32G474 datasheet.
- GPIO analog, BKIN polarity/safe output state, sampling window thực tế và
  Break latency vẫn cần schematic cùng hardware validation.
- Chưa đưa thiết kế peripheral hoặc bảo vệ phần cứng cụ thể vào hard rule.
- Project vẫn không chạy board; waveform, ADC timing và Break latency chưa được
  hardware-validated.

Khi chuyển giai đoạn, AI phải giải thích nội dung thay đổi và được người dùng
phê duyệt trước khi cập nhật file này.

## Vai trò của Nothan-OS

Nothan-OS chỉ là tài liệu mẫu để học cách:

- Tạo file điều phối AI.
- Tổ chức index và reference.
- Phân biệt hard rule với tài liệu giải thích chi tiết.
- Dẫn AI đến đúng tài liệu theo từng task.

Mọi kiến trúc kernel, driver, hardware fact, naming hoặc implementation của
Nothan-OS không có giá trị kỹ thuật đối với project này.

## Cấu trúc source dự kiến

Khi bắt đầu tạo firmware, project dự kiến sử dụng cấu trúc quen thuộc với
STM32CubeIDE nhưng được quản lý thủ công:

```text
Core/       # Startup, system initialization và main
App/        # Application logic
Drivers/    # CMSIS, ST dependencies và driver của project
startup/    # Startup assembly nếu được tách khỏi Core
linker/     # Linker script
```

Đây mới là định hướng bố trí source, không phải phê duyệt để tạo các thư mục
hoặc implementation tương ứng.
