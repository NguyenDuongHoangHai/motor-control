# Tóm tắt requirement

File này lưu lại phạm vi kỹ thuật được dùng để triển khai source code. PDF đề
bài gốc cùng hai file trả lời làm việc `AWS.md` và `AWS2.md` không được đưa lên
repository; chúng được gửi riêng qua email. Bản trả lời đã tổng hợp để đọc trên
GitHub được lưu tại [`ANSWERS.md`](ANSWERS.md).

## Bối cảnh sản phẩm

Đề bài mô phỏng peripheral layer của bộ inverter ba pha sử dụng STM32. TIM1 tạo
timing điều khiển gate, ngõ vào Break phần cứng bảo vệ power stage và hai ADC
lấy mẫu dòng điện pha tại thời điểm do timer xác định.

## Các yêu cầu đối với source

- Cấu hình TIM1 tạo Center-aligned PWM 20 kHz.
- Tạo ba high-side PWM và ba Complementary PWM tương ứng.
- Chèn dead-time 1,2 microsecond giữa hai lần chuyển trạng thái Complementary.
- Dùng TIM1 BKIN làm đường tắt phần cứng khi xảy ra over-current.
- Tạo marker đồng bộ tại Bottom Peak thông qua TIM1 TRGO2.
- Dùng TIM1 TRGO2 kích hoạt ADC1 và ADC2 Injected conversion, sau đó tính dòng
  điện pha thứ ba theo công thức:

```text
I_C = -(I_A + I_B)
```

## Mô hình triển khai cố định

- MCU được dùng làm mô hình: STM32G474.
- Cách truy cập register: CMSIS direct register.
- Working assumption của TIM1 clock: 170 MHz.
- TIM1 prescaler: `PSC = 0`.
- Giá trị auto-reload của TIM1: `ARR = 4250`.
- Giá trị compare ban đầu: `CCR1 = CCR2 = CCR3 = 2125`.
- Mã dead-time: `DTG = 0xA6`.
- Break automatic output enable: `AOE = 0`.
- Minh họa ADC cố định: ADC1 channel 1 đo raw Phase A và ADC2 channel 2 đo raw
  Phase B.

## Assumption và dependency phần cứng

Source chủ động đánh dấu những giá trị chưa thể xác nhận khi chưa có schematic
và board mục tiêu:

- Cực tính fault của comparator được giả định là active-high.
- Input của gate driver được giả định là active-high.
- ADC12 clock được mô hình hóa ở 42,5 MHz.
- ADC sample time được mô hình hóa là 12,5 cycles.
- TIM1 channel 4, PWM Mode 2 và `CCR4 = 0` được dùng làm Bottom Peak marker cố
  định cho bài thử này.
- GPIO mapping, analog settling, current-sense offset/gain, safe output state
  và Break latency cần được kiểm tra ở mức board.

## Giới hạn kiểm chứng

Source đã vượt qua compile-only check với toàn bộ warning được xem là error.
Source chưa được chạy trên board, quan sát bằng oscilloscope hoặc kiểm chứng với
inverter thực tế.
