# Reference Index

Thư mục `reference/` chứa rule và context phục vụ AI-assisted development.
Phần giải thích kỹ thuật tổng quan được đặt trong `docs/project-overview.md`;
implementation do project sở hữu nằm trong `Firmware/Inc` và `Firmware/Src`;
`Firmware/Vendor/CMSIS` chỉ chứa dependency chính thức của ARM/ST.

## Documents

| File | Nội dung | Khi cần đọc |
| --- | --- | --- |
| [`project-context.md`](project-context.md) | Mục tiêu, phạm vi và trạng thái project | Mọi task |
| [`coding-style.md`](coding-style.md) | Rule viết C, tổ chức source, naming và comment | Task tạo hoặc sửa code |
| [`development-workflow.md`](development-workflow.md) | Quy trình hỏi, phê duyệt và thực hiện | Mọi task có thay đổi file |
| [`verification.md`](verification.md) | Evidence và quyền xác nhận hoàn thành | Trước khi báo cáo kết quả |
| [`../docs/project-overview.md`](../docs/project-overview.md) | Bài toán vật lý, mental model REQ1/REQ2 và giới hạn kỹ thuật | Khi cần hiểu project trước khi đọc source |
| [`open-items.md`](open-items.md) | Unknown, assumption và hardware dependency còn mở | Khi thiết kế hoặc review source có ràng buộc hardware |
| [`../docs/firmware-architecture.md`](../docs/firmware-architecture.md) | Source tree, boundary, runtime flow và public API | Khi đọc, review hoặc mở rộng source |
| [`../docs/verification-plan.md`](../docs/verification-plan.md) | Evidence phần mềm, hardware checklist và giới hạn kết luận | Trước khi báo cáo verification |

## Reading Order

### Analysis or Discussion Task

1. `AGENTS.md`
2. `reference/index.md`
3. `reference/project-context.md`

### Documentation Task

1. Các file của task phân tích.
2. `reference/development-workflow.md`
3. `reference/verification.md`

### Code Task

1. Các file của task tạo tài liệu.
2. `reference/coding-style.md`
3. Tài liệu kỹ thuật liên quan sau khi chúng được tạo và thêm vào index.

### REQ1 Task - PWM, ADC and BKIN Peripherals

1. `AGENTS.md`
2. `reference/index.md`
3. `reference/project-context.md`
4. Phần II trong `docs/project-overview.md`.
5. `docs/firmware-architecture.md`.
6. `reference/open-items.md`.
7. Header/source của `tim1_pwm`, `adc_current` hoặc `platform` theo phạm vi.
8. RM0440 và STM32G474 datasheet cho register đang review.
9. `reference/coding-style.md` và `reference/verification.md` nếu thay đổi code.

### REQ2 Task - FOC, PI and SVPWM

1. `AGENTS.md`
2. `reference/index.md`
3. `reference/project-context.md`
4. Phần III trong `docs/project-overview.md`.
5. `docs/firmware-architecture.md`.
6. `reference/open-items.md`, đặc biệt nhóm `MC`, `SYS` và `TIME`.
7. Header/source của `foc_current_loop`.
8. RM0440 cho CORDIC và official motor/control source nếu cần technical fact.
9. `reference/coding-style.md` và `reference/verification.md` nếu thay đổi code.

### Integration Task - JEOS ISR, Sampling and PWM Update

1. Các tài liệu của task REQ1 và REQ2.
2. `motor_control_app.h/.c`.
3. `adc_current.h/.c` và `tim1_pwm.h/.c`.
4. Các mục `ADC-02`, `ADC-03`, `HW-04`, `PWR-01` và `TIME-02` trong
   `reference/open-items.md`.
5. `docs/verification-plan.md`.

### Verification Task

1. `AGENTS.md`
2. `reference/index.md`
3. `reference/project-context.md`
4. `reference/verification.md`.
5. `docs/verification-plan.md`.
6. `reference/open-items.md`.
7. Build output, host test hoặc hardware evidence đúng với claim đang review.

## Extension Rules

Chỉ thêm tài liệu mới khi project thực sự cần. Mỗi file mới phải có mục đích rõ
ràng và được thêm vào index này. Không sao chép cấu trúc lớn của Nothan-OS vào
project thử nghiệm.
