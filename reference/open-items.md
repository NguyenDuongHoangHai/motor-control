# Open Items

Đây là source of truth duy nhất cho thông tin chưa đủ căn cứ để khóa hardware
behavior. Tài liệu khác chỉ tham chiếu ID, không định nghĩa lại trạng thái hoặc
điều kiện đóng. Các giá trị `ASSUMPTION` trong source phải được đối chiếu với
mục tương ứng ở đây.

| ID | Requirement | Loại | Nội dung | Ảnh hưởng | Mức độ | Source liên quan | Nguồn cần có | Điều kiện đóng |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| CLK-01 | REQ1/REQ2 clock | Unverified | HSI16/PLL tạo SYSCLK và TIM1 clock 170 MHz như clock model | PWM frequency, dead-time, ADC clock và DWT timing | BLOCKER cho timing claim | `platform.c`, `tim1_pwm.c`, `adc_current.c` | RM0440 + clock-tree audit + target measurement | Xác nhận clock tree và đo được timing tương ứng trên target |
| HW-01 | REQ1 BKIN | Hardware dependency | Comparator polarity, threshold và routing tới PB12 | BKP, BKF, shutdown behavior | BLOCKER cho board | `platform.c`, `tim1_pwm.c` | Schematic comparator | Đo được BKIN idle/fault level |
| HW-02 | REQ1 PWM | Hardware dependency | Gate-driver input polarity và enable sequence | CHx/CHxN physical ON/OFF, safe state | BLOCKER cho power stage | `platform.c`, `tim1_pwm.c` | Gate-driver datasheet + schematic | Scope xác nhận sáu input logic |
| HW-03 | REQ1 ADC | Hardware dependency | PA0/PA1/PA2 có nối đúng A/B/C shunt amplifier hay không | Dynamic phase selection | BLOCKER cho board | `platform.c`, `adc_current.c` | Custom board schematic | Pin/channel table được duyệt |
| PWM-01 | REQ1/REQ2 trigger | Assumption | CH4 PWM Mode 2 với `CCR4 = 0` tạo OC4REF/TRGO2 marker đúng tại Bottom Peak | Thời điểm bắt đầu Injected ADC | BLOCKER cho hardware timing claim | `tim1_pwm.c` | RM0440 + scope/ADC trigger trace | Quan sát được marker và conversion bắt đầu tại mốc dự kiến |
| ADC-01 | REQ1/REQ2 | Assumption | ADC12 clock 42,5 MHz và sample time 12,5 cycles | Acquisition/conversion latency | NON-BLOCKING cho compile | `adc_current.c` | Clock tree + analog design | Scope/ADC timing measurement |
| ADC-02 | REQ1/REQ2 3-shunt | Hardware dependency | Op-amp gain, offset, settling, blanking time và calibration | Raw-to-ampere conversion, minimum sampling window | BLOCKER cho closed loop | `adc_current.c`, `motor_control_app.c` | Op-amp/shunt design | Offset/gain calibration and settling evidence |
| ADC-03 | REQ2 dynamic sampling | Assumption | Có thể cập nhật Injected `JSQR` sau JEOS mà không làm sai trigger kế tiếp | Chuyển cặp phase ADC1/ADC2 | BLOCKER cho hardware claim | `adc_current.h/.c`, `motor_control_app.c` | RM0440 + scope/ADC trace | Trigger kế tiếp dùng đúng channel đã lập lịch |
| HW-04 | REQ1/REQ2 PWM sampling | Hardware dependency | Quan hệ giữa PWM Mode 1 duty, low-side conduction window và gate-driver polarity | Dynamic 3-shunt sampling policy và ngưỡng `0.12` | BLOCKER cho closed-loop power-stage test | `motor_control_app.c`, `tim1_pwm.c` | Gate-driver datasheet + scope waveform | Hai cửa sổ lấy mẫu hợp lệ được xác nhận theo sector/duty |
| PWR-01 | REQ2 bootstrap | Hardware dependency | Minimum low-side on-time cần để nạp lại bootstrap capacitor | Maximum duty và duty-clamp policy | BLOCKER cho power-stage test | `motor_control_app.c`, `foc_current_loop.c` | Gate-driver datasheet + schematic | Suy ra giới hạn duty và xác nhận bootstrap voltage trên scope |
| MC-01 | REQ2 PI | Unknown | `Rs`, `Ld`, `Lq` và current-loop bandwidth | PI gain `Kp/Ki` | BLOCKER cho motor tuning | `foc_current_loop.c` | Motor datasheet/measurement | PI gains derived and reviewed |
| MC-02 | REQ2 angle | Unknown | Encoder/Hall type, pole pairs, electrical-angle convention và zero offset | Park transform | BLOCKER cho spinning motor | `motor_control_app.c`, `foc_current_loop.c` | Sensor contract | Angle direction and zero verified |
| MC-03 | REQ2 CORDIC | Unverified | Quy ước góc Q1.31 và thứ tự kết quả cosine/sine trên target | Park/Inverse Park | BLOCKER cho spinning motor | `foc_current_loop.c` | RM0440 + target reference test | So sánh CORDIC với vector tham chiếu ở các góc chuẩn |
| SYS-01 | REQ2 SVPWM | Unknown | DC bus sensing scale và valid voltage range; `48 V` hiện chỉ là minh họa | Vmax/saturation | BLOCKER cho power stage | `foc_current_loop.c` | Vbus divider schematic | Voltage measurement calibrated |
| FW-01 | REQ3 Field Weakening | Unknown | `Kp/Ki`, voltage margin, `Id_min` và `Imax` chưa có dữ liệu motor | Khả năng tạo `Id` âm, ổn định và giới hạn mô-men | BLOCKER cho enable REQ3 | `foc_current_loop.h/.c` | Motor datasheet/measurement + control-bandwidth decision | Cấu hình được suy ra, review và test trên target |
| SYS-02 | REQ3 Vbus feedback | Hardware dependency | Field Weakening hiện dùng `dc_bus_voltage` trong model, chưa có ADC Vbus calibrated | Điểm kích hoạt voltage margin thay đổi theo nguồn thật | BLOCKER cho enable REQ3 | `foc_current_loop.c`, `motor_control_app.c` | Vbus divider schematic + calibration | Vbus runtime được đo và đối chiếu với đồng hồ chuẩn |
| THERM-01 | REQ3 derating | Hardware dependency | Chưa có temperature sensor contract hoặc demagnetization limit của motor | Giới hạn `Id` âm và thời gian vận hành tốc độ cao | BLOCKER cho thermal claim | Chưa có source | Motor/gate temperature data + magnet limit | Derating curve được duyệt và test |
| SAFE-01 | REQ3 high-speed fault | Hardware dependency | High-Z, Active Short Circuit và bus over-voltage path chưa được xác định | Bảo vệ MOSFET/tụ DC bus khi mất điều khiển tốc độ cao | BLOCKER cho ASC claim | Chưa có source | Power-stage schematic + gate-driver behavior + fault analysis | Safe-state strategy được duyệt và fault-inject |
| TIME-01 | REQ1 BKIN | Hardware dependency | BKIN-to-output shutdown latency | Claim dưới 100 ns | BLOCKER cho claim | `tim1_pwm.c` | Oscilloscope measurement | Latency report recorded |
| TIME-02 | REQ2 ISR | Hardware dependency | JEOS ISR worst-case time và sample-to-update latency | Claim dưới 12 us | BLOCKER cho claim | `motor_control_app.c`, `platform.c` | DWT + scope measurement | Worst-cycle evidence recorded |
| TIME-03 | REQ3 execution | Hardware dependency | Field Weakening/current-circle làm tăng fast-path execution khi được enable | ISR deadline 20 kHz | BLOCKER cho timing claim REQ3 | `foc_current_loop.c`, `platform.c` | DWT measurement với REQ3 enabled | Worst-cycle vẫn nằm trong deadline được duyệt |

## Usage Rules

- `BLOCKER` không chặn compile/link prototype, nhưng chặn hardware claim hoặc power-stage test.
- Mọi `ASSUMPTION` hoặc hardcoded calibration/gain/fault polarity trong source
  phải map được tới một ID trong bảng.
- Khi item được đóng, giữ lại nguồn và evidence thay vì xóa lịch sử.
