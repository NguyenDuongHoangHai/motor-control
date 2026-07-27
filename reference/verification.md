# Verification

## 1. Trạng thái

Mỗi task chỉ có một trong hai trạng thái:

- `Hoàn thành`
- `Chưa hoàn thành`

Không dùng build, test hoặc implementation như trạng thái trung gian. Chúng là
evidence phục vụ đánh giá trạng thái.

## 2. Evidence bắt buộc

Khi báo cáo kết quả, AI phải nêu rõ những gì có thể kiểm chứng:

- File đã tạo hoặc thay đổi.
- Kiểm tra nào đã chạy.
- Build đã chạy hay chưa và kết quả.
- Test phần mềm đã chạy hay chưa và kết quả.
- Hardware đã được kiểm tra hay chưa.
- Phần nào chưa được kiểm chứng.

Không được gọi code là "hoạt động đúng" nếu evidence hiện có chỉ chứng minh rằng
code đã được viết hoặc build thành công.

## 3. Quyền xác nhận hoàn thành

### Task tài liệu

AI được kết luận `Hoàn thành` khi:

- Tất cả deliverable trong phạm vi đã duyệt đã tồn tại.
- Nội dung nhất quán với các quyết định của người dùng.
- Link và cấu trúc tài liệu đã được kiểm tra.
- Không còn công việc bắt buộc trong phạm vi task.

### Task code hoặc phần cứng

AI báo cáo implementation và evidence nhưng người dùng là người xác nhận
`Hoàn thành`.

## 4. Trách nhiệm kiểm thử

Trước mỗi task code hoặc phần cứng, AI và người dùng phải thống nhất:

- AI chịu trách nhiệm chạy kiểm tra nào.
- Người dùng chịu trách nhiệm kiểm tra nào.
- Điều kiện chấp nhận kết quả.
- Evidence cần cung cấp lại để phân tích.

Nếu chưa thống nhất, task vẫn là `Chưa hoàn thành`.

