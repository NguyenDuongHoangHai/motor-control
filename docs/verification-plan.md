# Kế hoạch kiểm chứng

Tài liệu này mô tả evidence kỹ thuật của firmware. Nó không thay thế
`reference/verification.md`: file reference quy định cách AI báo cáo trạng thái,
còn file này quy định project phải đo hoặc kiểm tra điều gì.

## 1. Evidence phần mềm

| Kiểm tra | Evidence cần có | Trạng thái hiện tại |
| --- | --- | --- |
| Compile C11 cho Cortex-M4F | Arm GNU Toolchain, `-Wall -Wextra -Werror` | Đã pass |
| Link target STM32G474RET6 | ELF, startup CMSIS và linker script chính thức | Đã pass |
| Binary layout | MAP file, vector table và kích thước Flash/SRAM | MAP/size đã sinh; cần review khi release |
| Control math | Clarke/Park, PI anti-windup, SVPWM boundary và reconstruction | Host reference test đã pass |
| Register ownership | FOC không ghi TIM1/ADC; driver không sở hữu control policy | Đã source-review; chưa phải hardware evidence |

Canonical build:

```text
make -f Firmware/Support/Makefile
```

Host reference test:

```text
python Firmware/Support/Tests/control_math_reference_test.py
```

Build phải được chạy lại sau mọi thay đổi source, Makefile, linker hoặc vendor
revision. Host test chỉ kiểm tra reference math; nó không xác nhận CORDIC,
compiler optimization hoặc ISR timing trên MCU.

## 2. Hardware checklist

| Hạng mục | Evidence cần có | Trạng thái hiện tại |
| --- | --- | --- |
| PWM 20 kHz, center aligned | Scope đo period/symmetry | Chưa kiểm tra |
| Dead-time 1.2 us | Scope đo hai transition | Chưa kiểm tra |
| Bottom Peak marker | CH4 diagnostic pin + ADC trigger | Chưa kiểm tra |
| BKIN shutdown | Cạnh PB12 tới PWM inactive | Chưa kiểm tra |
| ADC settling/accuracy | Current source + scope/ADC capture | Chưa kiểm tra |
| JEOS ISR dưới 12 us | DWT CYCCNT và scope GPIO marker | Chưa kiểm tra |

## 3. Boundary của kết luận

Compile hoặc link pass chỉ chứng minh source phù hợp với compiler/linker đã dùng.
Nó không chứng minh:

- Sáu PWM đúng polarity trên gate driver thật.
- Dead-time và Bottom Peak marker đúng trên chân MCU.
- Hai ADC channel đo đúng phase hoặc đã đủ settling time.
- BKIN shutdown dưới 100 ns.
- Current loop chạy dưới 12 us trong worst case.
- PI gain ổn định với motor thật.

Các dependency cần schematic, datasheet hoặc measurement được quản lý trong
`reference/open-items.md`. Task code chỉ được người dùng xác nhận hoàn thành sau
khi review evidence tương ứng.
