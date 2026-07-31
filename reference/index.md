# Reference Index

File này chỉ làm nhiệm vụ định tuyến. Technical fact, trạng thái và rule phải
được cập nhật trong tài liệu sở hữu tương ứng, không định nghĩa lại tại đây.

## 1. Tài liệu và ownership

| File | Ownership |
| --- | --- |
| [`project-context.md`](project-context.md) | Trạng thái hiện tại và project decision cấp cao |
| [`../docs/project-overview.md`](../docs/project-overview.md) | Nguyên lý vật lý và mental model REQ1-REQ3 |
| [`../docs/firmware-architecture.md`](../docs/firmware-architecture.md) | Source tree, module boundary, runtime flow và public API |
| [`open-items.md`](open-items.md) | Source of truth cho Unknown, Assumption và hardware dependency |
| [`../docs/verification-plan.md`](../docs/verification-plan.md) | Kế hoạch kiểm chứng và trạng thái evidence kỹ thuật |
| [`development-workflow.md`](development-workflow.md) | Quy trình phân tích, approval và thay đổi file |
| [`coding-style.md`](coding-style.md) | Rule viết C, naming, comment và source organization |
| [`verification.md`](verification.md) | Rule báo cáo evidence và quyền xác nhận hoàn thành |

Implementation do project sở hữu nằm trong `Firmware/Inc` và `Firmware/Src`.
`Firmware/Vendor` chỉ chứa dependency chính thức và không phải nơi sửa behavior.

## 2. Reading order chung

Mọi task bắt đầu theo thứ tự:

1. `AGENTS.md`.
2. `reference/index.md`.
3. `reference/project-context.md`.
4. Các tài liệu bổ sung trong bảng task routing.

Task có thay đổi file phải đọc `development-workflow.md`. Task sửa code phải đọc
thêm `coding-style.md`. Trước khi báo cáo kết quả phải đọc `verification.md`.

## 3. Task routing

| Task | Đọc thêm |
| --- | --- |
| Phân tích hoặc thảo luận | File trực tiếp liên quan đến câu hỏi |
| Tài liệu | Tài liệu đang sửa và file sở hữu technical fact được tham chiếu |
| REQ1 - PWM, ADC, BKIN | `project-overview.md` phần II; `firmware-architecture.md`; nhóm `CLK`, `HW`, `PWM`, `ADC`, `PWR`, `TIME` trong `open-items.md`; source peripheral liên quan |
| REQ2 - FOC, PI, SVPWM | `project-overview.md` phần III; `firmware-architecture.md`; nhóm `MC`, `SYS`, `TIME` trong `open-items.md`; `foc_current_loop` và `motor_control_app` |
| REQ3 - Field Weakening | `project-overview.md` phần IV; `firmware-architecture.md`; nhóm `FW`, `SYS`, `THERM`, `SAFE`, `TIME` trong `open-items.md`; `foc_current_loop` |
| Integration | `firmware-architecture.md`; `motor_control_app`, `adc_current`, `tim1_pwm`; các mục `ADC-02`, `ADC-03`, `HW-04`, `PWR-01`, `TIME-02` |
| Verification | `verification.md`; `verification-plan.md`; `open-items.md`; evidence đúng với claim đang xét |

Register, bit field và hardware sequence phải được đối chiếu official
documentation tương ứng. Thông số motor hoặc power stage chỉ được khóa khi có
datasheet, schematic hoặc measurement phù hợp.

## 4. Extension rules

Chỉ thêm tài liệu khi chưa có file nào sở hữu nội dung đó. Mỗi file mới phải có
mục đích rõ ràng và được thêm vào bảng ownership. Nothan-OS chỉ là mẫu tổ chức;
không sao chép kiến trúc hoặc technical fact của Nothan-OS vào project này.
