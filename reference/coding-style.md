# Coding Style

## 1. Phạm vi

Project sử dụng coding rule mức nhẹ. Mục tiêu là code C dễ đọc, dễ kiểm soát và
phù hợp firmware STM32; chưa áp dụng một profile MISRA hoặc CERT đầy đủ.

## 2. Ngôn ngữ và format

- Chỉ sử dụng C.
- Sử dụng formatter của STM32CubeIDE.
- Không áp dụng Linux coding style hoặc Linux kernel convention.
- Khi formatter profile của project chưa được lưu, giữ style nhất quán với file
  đang chỉnh sửa và không format lại phần không liên quan.

## 3. Naming

Không áp đặt một naming template cứng cho mọi module. Tên phải mô tả chức năng
thực tế và dễ hiểu tại nơi gọi.

- Abbreviation trong identifier do project tự viết dùng chữ thường:
  `irq_enable()`, `gpio_read_pin()`.
- Symbol bắt buộc bởi CMSIS, startup file hoặc vector table phải giữ nguyên
  chính xác, ví dụ `SysTick_Handler()`.
- Hàm con phải mô tả hành vi cụ thể, ví dụ `record_system_fault()` thay vì
  `handle_event()`.
- Tránh tên thiếu ngữ cảnh như `temp`, `data`, `process()`, `handle()` hoặc
  `do_task()`.
- Tên có thể khác nhau giữa các module nếu điều đó làm chức năng rõ hơn, nhưng
  phải nhất quán trong cùng một module.

## 4. Tổ chức source

- `main.c` chỉ thực hiện system initialization, gọi module initialization và
  điều phối main loop.
- Chi tiết cấu hình hoặc xử lý của một chức năng nằm trong module tương ứng.
- Không đưa toàn bộ implementation vào `main.c` chỉ vì project là bản thử.
- Không tạo abstraction hoặc layer chưa có nhu cầu thực tế.

## 5. Comment

Mặc định ưu tiên tên rõ nghĩa thay cho comment.

Chỉ viết comment khi cần giải thích:

- Lý do của một quyết định.
- Hardware constraint không hiển nhiên.
- Trình tự bắt buộc.
- Invariant hoặc side effect khó nhận ra.
- Nguồn của một technical fact hoặc register sequence.

Không viết comment chỉ để lặp lại điều code đang thể hiện.

## 6. Open-source và vendor source

- Chỉ đưa vào repository những file thực sự cần.
- File open-source hoặc vendor source được chọn phải giữ nguyên nội dung,
  copyright, license và thông tin nguồn.
- Không copy từng đoạn source rồi đổi tên làm mất provenance.
- Customization ưu tiên đặt trong wrapper hoặc source riêng của project.
- Nếu bắt buộc sửa trực tiếp source của bên thứ ba, AI phải giải thích lý do,
  phạm vi thay đổi và chờ người dùng phê duyệt.
- Source tham khảo có thể dùng để hiểu ý tưởng; implementation của project
  không mặc nhiên được phép sao chép từ source đó.
