# Development Workflow

## 1. Standard Workflow

Mọi task có thay đổi file đi theo trình tự:

```text
Đọc context
→ Giải thích ngữ nghĩa và mục tiêu
→ Xác định phạm vi
→ Liệt kê điểm chưa rõ
→ Hỏi theo từng nhóm
→ Đề xuất phương án và ảnh hưởng
→ Chờ người dùng phê duyệt
→ Thực hiện trong phạm vi đã duyệt
→ Kiểm tra theo thỏa thuận của task
→ Báo cáo kết quả và evidence
```

## 2. Interaction Guidelines

- Mỗi lượt hỏi từ 2 đến 4 câu có liên quan.
- Giải thích ý nghĩa của lựa chọn trước khi yêu cầu người dùng quyết định.
- Có thể đưa ra khuyến nghị nhưng không tự chọn thay người dùng.
- Nếu câu trả lời tạo ra mâu thuẫn với quyết định trước, phải chỉ rõ mâu thuẫn
  và hỏi lại.
- Tiếp tục hỏi cho đến khi không còn điểm mơ hồ ảnh hưởng đến kết quả.

## 3. Approval Gate

Trước khi thực hiện, AI phải trình bày:

- Bài toán được hiểu như thế nào.
- Deliverable dự kiến.
- File hoặc phạm vi dự kiến thay đổi.
- Những điều chủ động không thực hiện.
- Rủi ro hoặc quyết định quan trọng.

Sau khi được phê duyệt, AI được tự thực hiện và kiểm tra trong phạm vi đó.
Mọi thay đổi thiết kế hoặc mở rộng phạm vi cần một approval gate mới.

## 4. Source Research

- Ưu tiên official documentation.
- Secondary source phải được ghi rõ và không được trình bày như official fact.
- Khi các nguồn mâu thuẫn, không tự chọn nguồn thuận tiện; phải trình bày mâu
  thuẫn và hỏi người dùng hoặc tìm nguồn chính thức cao hơn.
- Thông tin chưa kiểm chứng phải giữ trạng thái `Unverified`.

## 5. Testing

Trách nhiệm build, static check, test phần mềm và kiểm thử phần cứng được thống
nhất riêng trong từng task. AI không tự suy diễn rằng một loại kiểm thử đã được
miễn bỏ.

## 6. Git Policy

Đây là policy tạm thời đã được project chốt:

- AI phải hỏi trước khi commit, amend, rebase, tag hoặc push.
- Không tự tạo lịch sử Git thay mặt người dùng.
- Các thao tác chỉ đọc như `status`, `diff` và `log` được phép khi cần kiểm tra
  task.
- Không thêm `Co-authored-by`, chữ ký “Codex generated”, “AI-generated” hoặc
  metadata tương tự vào source, tài liệu hay commit.
- Không đưa PDF requirement, phần trả lời riêng hoặc file bị loại khỏi phạm vi
  repository lên Git nếu chưa có approval mới.

## 7. Rule Changes

AI không tự sửa rule. Khi phát hiện rule thiếu, mâu thuẫn hoặc không còn phù
hợp, AI phải:

1. Giải thích vấn đề.
2. Đề xuất nội dung thay đổi.
3. Nêu ảnh hưởng đến workflow hiện tại.
4. Chờ người dùng phê duyệt rồi mới sửa.
