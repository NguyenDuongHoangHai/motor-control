# Dự án Motor Control đang làm gì?

## 1. Bắt đầu từ bài toán thật

Đây là source firmware mức thanh ghi cho một bài phỏng vấn Motor Control. Bối
cảnh là inverter ba pha điều khiển động cơ xe điện; phần code hiện tại không
chạy board thật. Mục tiêu là đọc được source và giải thích được **vì sao từng
peripheral tồn tại**, thay vì chỉ điền register để có một skeleton nhìn giống
firmware.

Khi hệ thống chạy thật, phần mềm điều khiển (ví dụ FOC) tính duty cycle mong
muốn cho ba phase. TIM1 biến ba duty cycle đó thành sáu tín hiệu gate PWM; power
stage dùng chúng để cấp năng lượng cho motor. MCU cũng lấy mẫu dòng điện để
feedback cho thuật toán điều khiển, và phải có một đường bảo vệ phần cứng tắt
PWM ngay khi xảy ra fault.

```mermaid
flowchart LR
    control["FOC / control algorithm\n(tính duty cycle)"]
    tim1["TIM1\n6 Complementary PWM\ndead-time + BKIN + TRGO2"]
    gate["Gate driver + inverter\n(phần cứng ngoài MCU)"]
    motor["Motor 3 pha"]
    shunt["Low-side shunt\n+ current-sense circuit"]
    adc["ADC1 + ADC2\nInjected Channels"]

    control -->|"CCR1 / CCR2 / CCR3"| tim1
    tim1 -->|"6 gate signals"| gate
    gate --> motor
    motor --> shunt
    shunt --> adc
    adc -->|"I_A, I_B"| control
    tim1 -->|"Bottom Peak trigger"| adc
```

Sơ đồ trên chỉ mô tả quan hệ chức năng. Nó không thay cho schematic, pinout,
gate-driver datasheet hoặc thông số motor.

## 2. Nhìn dự án theo góc nhìn MCU

### 2.1 TIM1 tạo sáu PWM từ ba duty cycle

TIM1 nhận ba compare value `CCR1`, `CCR2`, `CCR3` từ control algorithm và tạo
ra sáu tín hiệu số PWM tương ứng. Mỗi compare value quyết định duty cycle của
một phase; các output complementary còn lại được TIM1 tạo cùng dead-time. Phần
tính duty cycle thuộc control algorithm, còn TIM1 chỉ chịu trách nhiệm phát
đúng timing ra power stage.

Mỗi phase của inverter cần một high-side switch và một low-side switch. Vì vậy:

| Phase | High-side PWM | Low-side Complementary PWM |
| --- | --- | --- |
| A | `TIM1_CH1` | `TIM1_CH1N` |
| B | `TIM1_CH2` | `TIM1_CH2N` |
| C | `TIM1_CH3` | `TIM1_CH3N` |

Hai switch cùng một phase không được ON đồng thời. TIM1 chèn dead-time để có
một khoảng cả hai cùng OFF khi chuyển trạng thái, giảm rủi ro shoot-through.

### 2.2 Center-aligned PWM là bộ đếm đi lên rồi đi xuống

TIM1 dùng Center-aligned PWM: `CNT` đếm từ `0` đến `ARR`, sau đó đếm ngược về
`0`. Với working assumption `TIM1 = 170 MHz`, `PSC = 0`, `ARR = 4250`:

\[
f_{PWM}=\frac{f_{TIM1}}{2\times(PSC+1)\times ARR}=20\,kHz
\]

Điểm `CNT = 0` được gọi là **Bottom Peak** trong tài liệu dự án. Đây là một
mốc thời gian nội bộ của timer, được dùng để đồng bộ việc lấy mẫu ADC; nó không
có nghĩa MCU tự biết dòng điện đã "an toàn" ở mọi board.

### 2.3 Dead-time là một thời gian, còn DTG là cách ghi thời gian đó vào register

`BDTR.DTG[7:0]` là trường mã hóa dead-time của STM32. Trong model hiện tại,
`DTG = 0xA6` giải mã thành `204 × tDTS`; với `tDTS = 1 / 170 MHz`, kết quả là
`1.2 us`. TIM1 tự chèn khoảng này vào giữa high-side và low-side Complementary
PWM, không cần CPU chạy interrupt mỗi cạnh PWM.

## 3. ADC feedback: MCU nhận lại điều gì?

Power stage có low-side 3-shunt. Trong source tối thiểu này, MCU chỉ dùng hai
ADC cùng trigger:

1. ADC1 đo sample thô của Phase A.
2. ADC2 đo sample thô của Phase B.
3. Control layer hiệu chỉnh offset/gain để biến chúng thành dòng có dấu `I_A`,
   `I_B`.
4. Phase C được tính, không phải đo ADC thứ ba:

\[
I_C=-(I_A+I_B)
\]

Điều quan trọng: `JDR1` là **ADC code**, chưa phải ampere. Muốn dùng cho FOC,
code phía trên phải biết offset của mạch current-sense, gain amplifier và scale
theo điện áp reference.

```mermaid
sequenceDiagram
    participant T as TIM1
    participant A1 as ADC1 Injected
    participant A2 as ADC2 Injected
    participant C as Control code

    T->>T: CNT về Bottom Peak
    T->>A1: TIM1_TRGO2, rising edge
    T->>A2: TIM1_TRGO2, rising edge
    A1-->>C: JDR1: raw Phase A
    A2-->>C: JDR1: raw Phase B
    C->>C: offset/gain correction
    C->>C: I_C = -(I_A + I_B)
```

## 4. BKIN: đường tắt bảo vệ không chờ CPU

Khi comparator phần cứng phát hiện fault, nó đi trực tiếp vào `TIM1_BKIN`.
TIM1 tắt Main Output Enable (`MOE`) ở output stage. CPU có thể đọc và ghi log
fault sau đó, nhưng CPU không nằm trên đường shutdown chính.

`AOE = 0` nghĩa là PWM không tự bật lại. Caller cần xử lý nguyên nhân fault,
gọi `tim1_pwm_stop()` để clear cờ Break bằng software, rồi mới có thể gọi
`tim1_pwm_start()` khi `BKIN` không còn active.

## 5. Mapping requirement sang source

| TODO requirement | Peripheral/register chính | Module owner |
| --- | --- | --- |
| 1. PSC, ARR, Center-aligned PWM | `TIM1.PSC`, `ARR`, `CR1.CMS` | `tim1_pwm` |
| 2. Three complementary pairs | `CCMR1/2`, `CCER`, `CCR1..3` | `tim1_pwm` |
| 3. Dead-time | `BDTR.DTG` | `tim1_pwm` |
| 4. Hardware Break | `BDTR.BKE/BKP/BKF/AOE`, `SR.BIF` | `tim1_pwm` |
| 5. Bottom Peak trigger | `CCR4`, `CR2.MMS2`, `TRGO2` | `tim1_pwm` |
| 6. Injected ADC | `ADC1/ADC2`, `JSQR`, `JDR1` | `adc_current` |

Thứ tự tích hợp dự kiến ở application layer là:

```text
Giữ gate driver disabled
→ tim1_pwm_init()
→ adc_current_init()
→ xác nhận hardware fault không active
→ tim1_pwm_start()
```

Project chưa có `Core/main.c`, nên thứ tự trên được ghi như hợp đồng tích hợp,
chưa có lời gọi thực tế trong application.

## 6. Fact, project decision và assumption

| Loại | Nội dung | Ý nghĩa khi đọc source |
| --- | --- | --- |
| Official source | STM32G474 có TIM1, ADC1/ADC2 và các register CMSIS đang dùng | Có thể tra RM0440/datasheet để kiểm tra bit/register |
| Project decision | CMSIS direct register, 20 kHz Center-aligned PWM, dead-time 1.2 us, `AOE = 0` | Là lựa chọn của bài làm hiện tại |
| Working assumption | TIM1/SYSCLK 170 MHz; ADC12 clock 42.5 MHz; sample time 12.5 cycles | Có nhãn `ASSUMPTION` trong source, phải kiểm tra lại khi có board |
| Hardware dependency | GPIO pin, shunt/RC settling, comparator polarity, gate-driver logic, break latency | Không được suy ra chỉ từ C source |

Các điểm chưa có schematic không được xem là hardware fact. Ví dụ source đang giả
định comparator fault active-high và dùng BKIN không filter; đây là cấu hình để
phục vụ model phỏng vấn, không phải lời khẳng định về mạch thật.

## 7. Đọc source theo thứ tự nào?

1. Đọc `Drivers/Inc/tim1_pwm.h` để biết module hứa điều gì với caller.
2. Đọc `Drivers/Src/tim1_pwm.c` theo các block: clock → time base → PWM →
   dead-time → BKIN → TRGO2 → start/stop.
3. Đọc `Drivers/Inc/adc_current.h`, đặc biệt phân biệt raw ADC sample với signed
   current đã hiệu chỉnh.
4. Đọc `Drivers/Src/adc_current.c`: clock/regulator/calibration → Injected
   channel → trigger → readout.
5. Cuối cùng đối chiếu từng block với RM0440 và datasheet STM32G474.

## 8. Ngoài phạm vi hiện tại

- Không có FOC/SVPWM algorithm hoàn chỉnh.
- Không có GPIO, PLL, startup, linker script hoặc `main.c`.
- Không đo oscilloscope, không đo ADC accuracy và không fault-inject BKIN.
- Không chứng minh Break latency `<100 ns` trên hardware.

Đây là giới hạn có chủ đích: source hiện tại là nền để giải thích tư duy
firmware, không phải firmware production sẵn sàng lái inverter thật.

## 9. Nguồn cần tra khi đi sâu hơn

- Official source: [RM0440 - STM32G4 reference manual](https://www.st.com/resource/en/reference_manual/dm00355726-stm32g4-series-advanced-armbased-32bit-mcus-stmicroelectronics.pdf).
- Official source: [AN5310 - STM32G4 analog features guideline](https://www.st.com/resource/en/application_note/dm00607955-guideline-for-using-analog-features-of-stm32g4-series-versus-stm32f3-series-devices-stmicroelectronics.pdf).
