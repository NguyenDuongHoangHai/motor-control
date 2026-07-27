# STM32 Motor Control

Đây là bài triển khai C mức thanh ghi cho đề phỏng vấn điều khiển động cơ ba
pha, sử dụng STM32G474 làm mô hình vi điều khiển.

Repository tập trung vào sáu yêu cầu liên quan đến peripheral:

- TIM1 tạo Center-aligned PWM 20 kHz.
- Ba cặp Complementary PWM cho các pha A, B và C.
- Chèn dead-time bằng TIM1 BDTR.
- Tắt PWM bằng phần cứng khi over-current thông qua TIM1 BKIN.
- Dùng TIM1 TRGO2 làm marker đồng bộ ADC tại Bottom Peak.
- Hai Injected ADC conversion và tính lại dòng điện pha thứ ba.

## Cấu trúc source

```text
Drivers/
├── Inc/
│   ├── adc_current.h
│   └── tim1_pwm.h
├── Src/
│   ├── adc_current.c
│   └── tim1_pwm.c
└── CMSIS/
```

Project truy cập trực tiếp register thông qua CMSIS, không phụ thuộc STM32 HAL
hoặc LL. CMSIS Core và STM32G4 device package được tham chiếu dưới dạng Git
submodule từ repository chính thức. Clone đầy đủ project bằng lệnh:

```text
git clone --recurse-submodules <repository-url>
```

## Mapping requirement với source

| Requirement | Source thực hiện |
| --- | --- |
| TIM1 time base và Center-aligned PWM | `Drivers/Src/tim1_pwm.c` |
| Ba cặp Complementary PWM | `Drivers/Src/tim1_pwm.c` |
| Dead-time | `Drivers/Src/tim1_pwm.c` |
| Bảo vệ phần cứng bằng BKIN | `Drivers/Src/tim1_pwm.c` |
| Bottom Peak trigger thông qua TRGO2 | `Drivers/Src/tim1_pwm.c` |
| Lấy mẫu dòng điện bằng Injected ADC | `Drivers/Src/adc_current.c` |

Đọc [`requirement/README.md`](requirement/README.md) để xem tóm tắt requirement
và [`docs/project-overview.md`](docs/project-overview.md) để xem giải thích kỹ
thuật.

## Kiểm tra compile-only

Hai module đã được kiểm tra bằng Arm GNU Toolchain 15.2.1:

```text
arm-none-eabi-gcc
-std=c11 -mcpu=cortex-m4 -mthumb
-Wall -Wextra -Werror -fsyntax-only
```

Kết quả này chứng minh source vượt qua các compiler check đã nêu. Nó không
chứng minh timing của waveform, độ chính xác ADC, thời gian ổn định của mạch đo
dòng hoặc BKIN latency trên phần cứng thật.

## Giới hạn hiện tại

- Chưa cấu hình GPIO hoặc clock tree cụ thể của board.
- Chưa có startup code, linker script hoặc application `main`.
- Chưa có thuật toán điều khiển FOC hoặc SVPWM.
- Các cấu hình phụ thuộc phần cứng vẫn được ghi rõ là assumption.
