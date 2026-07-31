# STM32 Motor Control

Đây là firmware prototype C mức thanh ghi cho điều khiển động cơ ba pha, dùng
STM32G474RET6 làm target và NUCLEO-G474RE làm pin contract tham chiếu. REQ1 cung
cấp PWM/ADC/BKIN; REQ2 bổ sung FOC current loop, SVPWM và chính sách lấy mẫu
low-side 3-shunt; REQ3 bổ sung control math Field Weakening và Dynamic Current
Circle nhưng mặc định chưa enable khi chưa có cấu hình motor hợp lệ.

## Bắt đầu đọc dự án

README là điểm vào; nội dung chi tiết được chia theo câu hỏi mà người đọc muốn
trả lời:

| Muốn biết điều gì? | Tài liệu cần đọc |
| --- | --- |
| Đề bài yêu cầu gì? | [`requirement/README.md`](requirement/README.md) |
| Project làm gì và các khái niệm đến từ REQ nào? | [`docs/project-overview.md`](docs/project-overview.md) |
| Source nằm ở đâu, chạy theo luồng nào và từng API tồn tại để làm gì? | [`docs/firmware-architecture.md`](docs/firmware-architecture.md) |
| Điều gì đã kiểm tra và điều gì vẫn cần hardware evidence? | [`docs/verification-plan.md`](docs/verification-plan.md) |
| Assumption, unknown và hardware dependency nào còn mở? | [`reference/open-items.md`](reference/open-items.md) |
| AI hoặc contributor phải tuân theo rule nào? | [`AGENTS.md`](AGENTS.md) → [`reference/index.md`](reference/index.md) |

Thứ tự đọc khuyến nghị:

```text
requirement/README.md
→ docs/project-overview.md
→ docs/firmware-architecture.md
→ Firmware/Inc và Firmware/Src
→ docs/verification-plan.md
→ reference/open-items.md
```

Nếu chỉ cần hiểu ý tưởng, dừng sau `project-overview.md`. Nếu cần review code,
đọc tiếp `firmware-architecture.md` trước khi mở source.

## Phạm vi REQ1-REQ3

REQ1 tập trung vào sáu yêu cầu peripheral:

- TIM1 tạo Center-aligned PWM 20 kHz.
- Ba cặp Complementary PWM cho các pha A, B và C.
- Chèn dead-time bằng TIM1 BDTR.
- Tắt PWM bằng phần cứng khi over-current thông qua TIM1 BKIN.
- Dùng TIM1 TRGO2 làm marker đồng bộ ADC tại Bottom Peak.
- Hai Injected ADC conversion và tính lại dòng điện pha thứ ba.

REQ2 bổ sung control algorithm chạy trên nền REQ1:

- Clarke/Park và Inverse Park.
- Hai PI current controller với saturation/anti-windup.
- SVPWM tạo `DutyA`, `DutyB`, `DutyC`.
- Dynamic low-side 3-shunt sampling policy.
- Đo execution cycle cho current-loop ISR 20 kHz.

REQ3 mở rộng current-loop control nhưng chưa tự enable trong firmware:

- Theo dõi voltage demand so với voltage margin.
- Tạo phần điều chỉnh `Id` âm cho Field Weakening.
- Giới hạn `Iq` theo Dynamic Current Circle.
- Chỉ cho phép cấu hình bằng giá trị finite và nằm trong range hợp lệ.

## Cấu trúc source

```text
Firmware/
├── Inc/    # Public header của project
├── Src/    # Toàn bộ source do project sở hữu
├── Vendor/
│   └── CMSIS/  # Dependency chính thức của ARM/ST
├── Support/
│   ├── Makefile
│   ├── Linker/
│   ├── Tests/
│   └── Toolchain/  # Local, không đưa lên Git
└── Build/          # Output, không đưa lên Git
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
| TIM1, complementary PWM, dead-time và BKIN | `Firmware/Src/tim1_pwm.c` |
| Injected ADC và hardware trigger | `Firmware/Src/adc_current.c` |
| Current-loop ISR và lifecycle | `Firmware/Src/motor_control_app.c` |
| Dynamic 3-shunt policy | Hàm nội bộ trong `Firmware/Src/motor_control_app.c` |
| Clarke/Park, PI, Field Weakening, Current Circle và SVPWM | `Firmware/Src/foc_current_loop.c` |
| Clock, GPIO và DWT | `Firmware/Src/platform.c` |
| Startup và linker | `Firmware/Vendor/CMSIS/`, `Firmware/Support/Linker/` |

## Build và kiểm tra phần mềm

Toàn bộ target đã được compile và link bằng Arm GNU Toolchain 15.2.1 với C11,
Cortex-M4F và warning-as-error. Chạy Makefile từ project root:

```text
make -f Firmware/Support/Makefile
```

Kiểm tra toán học host:

```text
python Firmware/Support/Tests/control_math_reference_test.py
```

```text
arm-none-eabi-gcc
-std=c11 -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
-Wall -Wextra -Werror -fsyntax-only
```

Kết quả này chứng minh source vượt qua các compiler check đã nêu. Nó không
chứng minh timing của waveform, độ chính xác ADC, thời gian ổn định của mạch đo
dòng hoặc BKIN latency trên phần cứng thật.

## Giới hạn hiện tại

- Prototype chưa được chạy trên board hoặc power stage.
- PI gain, rotor-angle source, Vbus scale, shunt/op-amp, gate-driver polarity và
  timing lấy mẫu vẫn là dependency/assumption, không phải hardware fact.
- Field Weakening chưa enable khi chưa có gain, voltage margin, `Id_min`, `Imax`
  và Vbus feedback phù hợp với motor/power stage thật.
- Chưa có bằng chứng waveform, ADC settling, BKIN dưới 100 ns hoặc current loop
  dưới 12 us. Danh sách đối soát: [`reference/open-items.md`](reference/open-items.md).
