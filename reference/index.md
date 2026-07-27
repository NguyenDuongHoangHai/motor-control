# Reference Index

Thư mục `reference/` chứa rule và context phục vụ AI-assisted development.
Phần giải thích kỹ thuật tổng quan được đặt trong `docs/project-overview.md`;
implementation nằm trực tiếp trong `Drivers/Inc` và `Drivers/Src`.

## Tài liệu

| File | Nội dung | Khi cần đọc |
| --- | --- | --- |
| [`project-context.md`](project-context.md) | Mục tiêu, phạm vi và trạng thái project | Mọi task |
| [`coding-style.md`](coding-style.md) | Rule viết C, tổ chức source, naming và comment | Task tạo hoặc sửa code |
| [`development-workflow.md`](development-workflow.md) | Quy trình hỏi, phê duyệt và thực hiện | Mọi task có thay đổi file |
| [`verification.md`](verification.md) | Evidence và quyền xác nhận hoàn thành | Trước khi báo cáo kết quả |
| [`../docs/project-overview.md`](../docs/project-overview.md) | Giải thích bối cảnh, luồng MCU và mapping requirement sang source | Khi cần hiểu dự án trước khi đọc code |

## Thứ tự đọc

### Task phân tích hoặc thảo luận

1. `AGENTS.md`
2. `reference/index.md`
3. `reference/project-context.md`

### Task tạo hoặc sửa tài liệu

1. Các file của task phân tích.
2. `reference/development-workflow.md`
3. `reference/verification.md`

### Task tạo hoặc sửa code

1. Các file của task tạo tài liệu.
2. `reference/coding-style.md`
3. Tài liệu kỹ thuật liên quan sau khi chúng được tạo và thêm vào index.

### Task Phase 1 - TIM1 PWM

1. `AGENTS.md`
2. `reference/index.md`
3. `reference/project-context.md`
4. `docs/project-overview.md`.
5. Source và header của module `tim1_pwm`.
6. RM0440 và STM32G474 datasheet cho register đang review.

### Task hoàn thành TODO 1-6

1. Các tài liệu của task Phase 1.
2. Source và header của module `adc_current`.
3. RM0440 và datasheet STM32G474 cho register/channel đang triển khai.
4. `reference/coding-style.md`.
5. `reference/verification.md`.

## Nguyên tắc mở rộng

Chỉ thêm tài liệu mới khi project thực sự cần. Mỗi file mới phải có mục đích rõ
ràng và được thêm vào index này. Không sao chép cấu trúc lớn của Nothan-OS vào
project thử nghiệm.
