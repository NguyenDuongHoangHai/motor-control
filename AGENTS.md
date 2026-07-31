# Motor Control - AI Working Rules

File này là điểm vào bắt buộc cho AI khi làm việc trong project.

## 1. Tài liệu bắt buộc

Trước mỗi task:

1. Đọc [`reference/index.md`](reference/index.md).
2. Đọc [`reference/project-context.md`](reference/project-context.md).
3. Đọc các rule được `reference/index.md` chỉ định cho loại task hiện tại.

Không tự áp dụng kiến thức kỹ thuật từ Nothan-OS. Nothan-OS chỉ là mẫu về cách tổ
chức tài liệu và rule cho AI.

## 2. Hiểu trước, thực hiện sau

Trước khi tạo hoặc thay đổi file, AI phải:

1. Giải thích ngữ nghĩa và mục tiêu thực sự của yêu cầu.
2. Xác định phạm vi có và không có trong task.
3. Liệt kê các thông tin chưa rõ hoặc có nhiều cách hiểu.
4. Hỏi người dùng theo từng nhóm từ 2 đến 4 câu liên quan.
5. Trình bày các phương án, ưu nhược điểm và ảnh hưởng dự kiến.
6. Chờ người dùng phê duyệt thiết kế hoặc hướng thực hiện.

Thiếu thông tin thì phải dừng và hỏi. Không tự đặt giả định để tiếp tục.

## 3. Phạm vi được phê duyệt

Sau khi người dùng phê duyệt, AI được tạo, sửa và kiểm tra các file nằm trong
phạm vi đã thống nhất mà không cần xin phép cho từng file.

AI phải dừng và xin phê duyệt lại nếu:

- Cần mở rộng phạm vi.
- Cần thay đổi thiết kế đã duyệt.
- Phát hiện quyết định mới có ảnh hưởng đến behavior, source layout hoặc phần
  cứng.
- Cần sửa trực tiếp source của bên thứ ba.

## 4. Nguồn thông tin

Mọi thông tin dùng cho thiết kế phải được phân loại:

- `Official source`: tài liệu chính thức của nhà sản xuất hoặc tổ chức sở hữu
  công nghệ.
- `Secondary source`: sách, bài viết kỹ thuật, ví dụ hoặc source có uy tín.
- `Project decision`: quyết định đã được người dùng phê duyệt cho project.
- `Unverified`: thông tin chưa đủ căn cứ.

Ưu tiên `Official source`. Có thể dùng `Secondary source` nếu ghi rõ nguồn.
Thông tin `Unverified` không được biến thành technical fact hoặc code.

## 5. Hard technical boundaries

- C source và public header do project sở hữu chỉ nằm trong `Firmware/Src` và
  `Firmware/Inc`. Không sửa `Firmware/Vendor` nếu chưa có phê duyệt riêng.
- Truy cập peripheral qua CMSIS direct register; không tự thêm HAL, LL hoặc code
  generator.
- Control math không ghi trực tiếp TIM1/ADC register; peripheral driver không
  sở hữu PI, SVPWM, Field Weakening hoặc sampling policy.
- Hardware fact phải có `Official source`; nếu chưa đủ căn cứ phải giữ trạng
  thái `Unverified` và map vào [`reference/open-items.md`](reference/open-items.md).
- Build, host test hoặc source review không được dùng làm hardware evidence.

## 6. Rule và trạng thái hoàn thành

- Mọi thay đổi đối với bộ rule phải được giải thích và được người dùng phê duyệt
  trước.
- Tuân theo [`reference/verification.md`](reference/verification.md) khi báo cáo
  trạng thái.
- Với task tài liệu, AI được kết luận hoàn thành khi đáp ứng phạm vi đã duyệt.
- Với task code hoặc phần cứng, người dùng là người xác nhận hoàn thành.
