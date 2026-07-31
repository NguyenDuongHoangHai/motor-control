# Project Context

File này chỉ cung cấp trạng thái nhanh cho task mới. Nguyên lý, kiến trúc,
unknown và evidence chi tiết được sở hữu bởi các tài liệu liên kết ở cuối file.

## 1. Overview

Đây là firmware prototype viết bằng C cho STM32 MCU, phục vụ việc phân tích
PWM, current sensing, FOC và Field Weakening của một inverter ba pha. Project
ưu tiên khả năng kiểm soát source và hiểu rõ behavior; chưa phải production
firmware sẵn sàng lái power stage.

## 2. Current stage

- Target prototype: `STM32G474RET6`, Cortex-M4F.
- Source truy cập register qua CMSIS, không dùng HAL/LL hoặc code generator.
- REQ1 và REQ2 đã được tích hợp trong firmware prototype.
- REQ3 đã có Field Weakening và Dynamic Current Circle trong control boundary,
  nhưng mặc định chưa enable khi chưa có cấu hình motor hợp lệ.
- Software build/reference-math evidence đã có; chưa có hardware evidence trên
  board, inverter hoặc motor.

## 3. Current project decisions

- Clock model dùng HSI16/PLL để mô hình hóa SYSCLK và TIM1 clock `170 MHz`.
- Board pin contract tham chiếu NUCLEO-G474RE; custom power stage vẫn là
  hardware dependency.
- Source do project sở hữu nằm trong `Firmware/Inc` và `Firmware/Src`;
  `Firmware/Vendor` phải giữ nguyên provenance.
- `platform`, `tim1_pwm`, `adc_current`, `foc_current_loop` và
  `motor_control_app` giữ các boundary được định nghĩa trong tài liệu kiến trúc.
- `AOE = 0`: Break không tự restart PWM. Recovery yêu cầu caller loại bỏ fault
  source, gọi explicit fault acknowledge rồi gọi start riêng.
- REQ3 dùng voltage demand chu kỳ trước để tránh algebraic loop và chỉ được bật
  sau khi caller cung cấp gain, voltage margin, `Id_min` và `Imax`.

## 4. Capability status

| Phạm vi | Trạng thái cấp cao |
| --- | --- |
| REQ1 | TIM1 PWM, dead-time, BKIN, Bottom Peak trigger và Injected ADC prototype |
| REQ2 | Dynamic current sampling, Clarke/Park, PI d/q, voltage limit và SVPWM |
| REQ3 | Field Weakening và Current Circle đã có control math; chưa cấu hình theo motor thật |

REQ1 baseline cố định ADC1/Phase A và ADC2/Phase B khác với prototype tích hợp
có dynamic phase scheduling. Không trình bày hai phạm vi này như cùng một
behavior.

## 5. Canonical references

| Cần biết | Source of truth |
| --- | --- |
| Vì sao PWM, ADC, FOC và Field Weakening tồn tại | [`../docs/project-overview.md`](../docs/project-overview.md) |
| Source tree, module ownership, runtime và API | [`../docs/firmware-architecture.md`](../docs/firmware-architecture.md) |
| Unknown, assumption và hardware dependency | [`open-items.md`](open-items.md) |
| Build/test/hardware evidence hiện có | [`../docs/verification-plan.md`](../docs/verification-plan.md) |

Nothan-OS chỉ là mẫu tổ chức tài liệu và rule cho AI; technical fact, naming và
implementation của Nothan-OS không có giá trị kỹ thuật đối với project này.

Khi current stage hoặc project decision thay đổi, phải cập nhật file này sau
approval. Chi tiết kỹ thuật chỉ cập nhật trong tài liệu sở hữu tương ứng.
