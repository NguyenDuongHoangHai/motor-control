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
| Control math | Clarke/Park, PI anti-windup, SVPWM, reconstruction, Field Weakening và current circle | Host reference test đã pass |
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
| Field Weakening response | Voltage demand, `Id_ref`, `Iq_ref` và current-circle trace | Chưa cấu hình/chạy trên target |
| REQ3 current/thermal limit | Motor current, temperature và demagnetization data | Chưa có hardware contract |

## 3. Boundary của kết luận

Compile, link, host test và source review không đóng các open item cần schematic,
datasheet hoặc measurement. Phạm vi claim bị chặn được định tuyến như sau:

| Nhóm claim | Open item chi phối |
| --- | --- |
| Clock, PWM waveform, dead-time và Break | `CLK-01`, `HW-01`, `HW-02`, `PWM-01`, `TIME-01` |
| ADC channel, settling và sampling window | `HW-03`, `ADC-01`, `ADC-02`, `ADC-03`, `HW-04`, `PWR-01` |
| FOC angle, PI, Vbus và ISR deadline | `MC-01`, `MC-02`, `MC-03`, `SYS-01`, `TIME-02` |
| Field Weakening, thermal và high-speed safety | `FW-01`, `SYS-02`, `THERM-01`, `SAFE-01`, `TIME-03` |

Nội dung và điều kiện đóng của từng ID chỉ được cập nhật trong
[`open-items.md`](../reference/open-items.md). Quyền xác nhận hoàn thành tuân
theo [`verification.md`](../reference/verification.md).
