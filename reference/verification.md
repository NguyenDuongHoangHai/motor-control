# Verification

## 1. Status

Mỗi task chỉ có một trong hai trạng thái:

- `Hoàn thành`
- `Chưa hoàn thành`

Không dùng build, test hoặc implementation như trạng thái trung gian. Chúng là
evidence phục vụ đánh giá trạng thái.

## 2. Required Evidence

Khi báo cáo kết quả, AI phải nêu rõ những gì có thể kiểm chứng:

- File đã tạo hoặc thay đổi.
- Kiểm tra nào đã chạy.
- Build đã chạy hay chưa và kết quả.
- Test phần mềm đã chạy hay chưa và kết quả.
- Hardware đã được kiểm tra hay chưa.
- Phần nào chưa được kiểm chứng.

Không được gọi code là "hoạt động đúng" nếu evidence hiện có chỉ chứng minh rằng
code đã được viết hoặc build thành công.

## 3. Completion Authority

### Documentation Tasks

AI được kết luận `Hoàn thành` khi:

- Tất cả deliverable trong phạm vi đã duyệt đã tồn tại.
- Nội dung nhất quán với các quyết định của người dùng.
- Link và cấu trúc tài liệu đã được kiểm tra.
- Không còn công việc bắt buộc trong phạm vi task.

### Code or Hardware Tasks

AI báo cáo implementation và evidence nhưng người dùng là người xác nhận
`Hoàn thành`.

## 4. Test Responsibilities

Trước mỗi task code hoặc phần cứng, AI và người dùng phải thống nhất:

- AI chịu trách nhiệm chạy kiểm tra nào.
- Người dùng chịu trách nhiệm kiểm tra nào.
- Điều kiện chấp nhận kết quả.
- Evidence cần cung cấp lại để phân tích.

Nếu chưa thống nhất, task vẫn là `Chưa hoàn thành`.

## 5. Project-specific Technical Checklist

Rule trong file này quy định cách báo cáo trạng thái và quyền xác nhận. Danh
sách build check, control-math test, register audit và hardware measurement cụ
thể nằm trong [`../docs/verification-plan.md`](../docs/verification-plan.md).

Trước khi đưa ra claim kỹ thuật, phải đối chiếu thêm
[`open-items.md`](open-items.md) để bảo đảm không dùng assumption hoặc hardware
dependency chưa đóng làm evidence.
