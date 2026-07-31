# Dự án Motor Control đang làm gì?

## I. Bối cảnh chung

### A. Bài toán inverter và motor ba pha

Đây là firmware prototype mức thanh ghi cho inverter ba pha điều khiển động cơ.
Tài liệu này chỉ giải thích **vì sao từng peripheral và khối control tồn tại**.
Trạng thái implementation hiện hành nằm trong
[`project-context.md`](../reference/project-context.md); source tree và API nằm
trong [`firmware-architecture.md`](firmware-architecture.md).

### B. Quan hệ giữa MCU, inverter, motor và feedback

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

Các assumption và hardware dependency được tham chiếu bằng ID và chỉ được quản
lý trong [`open-items.md`](../reference/open-items.md).

### C. Chuỗi tác động và phản hồi của hệ thống

- Luồng điều khiển đi từ thuật toán đến duty, PWM, inverter rồi motor.
- Luồng feedback đi từ dòng motor qua shunt, mạch đo và ADC về thuật toán.
- Luồng protection đi từ fault phần cứng qua BKIN để tắt PWM mà không chờ CPU.

Ba luồng cùng tồn tại nhưng có trách nhiệm khác nhau: control quyết định hành vi
mong muốn, feedback cho biết kết quả thực tế, còn protection đưa hệ thống về
trạng thái an toàn khi xuất hiện fault.

## II. REQ1 - Nền peripheral PWM, ADC và bảo vệ

### A. TIM1 tạo sáu PWM từ ba duty cycle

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

### B. Center-aligned PWM và Bottom Peak

TIM1 dùng Center-aligned PWM: `CNT` đếm từ `0` đến `ARR`, sau đó đếm ngược về
`0`. Với clock model `TIM1 = 170 MHz`, `PSC = 0`, `ARR = 4250` (`CLK-01`):

\[
f_{PWM}=\frac{f_{TIM1}}{2\times(PSC+1)\times ARR}=20\,kHz
\]

Điểm `CNT = 0` được gọi là **Bottom Peak** trong tài liệu dự án. Đây là một
mốc thời gian nội bộ của timer, được dùng để đồng bộ việc lấy mẫu ADC; nó không
có nghĩa MCU tự biết dòng điện đã "an toàn" ở mọi board.

### C. Dead-time

`BDTR.DTG[7:0]` là trường mã hóa dead-time của STM32. Trong model hiện tại,
`DTG = 0xA6` giải mã thành `204 × tDTS`; với `tDTS = 1 / 170 MHz`, kết quả là
`1.2 us`. TIM1 tự chèn khoảng này vào giữa high-side và low-side Complementary
PWM, không cần CPU chạy interrupt mỗi cạnh PWM.

### D. ADC feedback và low-side 3-shunt

Power stage có low-side 3-shunt nhưng prototype dùng hai ADC cùng trigger trong
mỗi chu kỳ. Application chọn hai phase có cửa sổ low-side phù hợp theo duty của
chu kỳ trước, lập lịch channel cho ADC1/ADC2 và tính phase còn lại từ:

\[
I_A+I_B+I_C=0
\]

Việc ước lượng cửa sổ low-side hiện là source-level policy dựa trên
`1 - high_side_duty`. Quan hệ duty với conduction window và settling thực được
quản lý bởi `HW-04` và `ADC-02`.

Điều quan trọng: `JDR1` là **ADC code**, chưa phải ampere. Trước khi dùng cho
FOC, raw sample phải được hiệu chỉnh offset và scale theo gain của mạch đo dòng.
Các constant hiện tại chỉ minh họa cho prototype, không phải calibration của
board thật (`ADC-02`).

```mermaid
sequenceDiagram
    participant T as TIM1
    participant A as ADC1 + ADC2 Injected
    participant App as Application
    participant F as FOC

    T->>A: Bottom Peak qua TIM1_TRGO2
    A-->>App: Hai raw sample đã lập lịch
    App->>App: Offset/scale và phục hồi phase thiếu
    App->>F: Ia, Ib, Ic
    F-->>App: DutyA, DutyB, DutyC
    App->>A: Lập lịch hai phase cho chu kỳ kế tiếp
```

### E. BKIN - đường bảo vệ phần cứng

Khi comparator phần cứng phát hiện fault, nó đi trực tiếp vào `TIM1_BKIN`.
TIM1 tắt Main Output Enable (`MOE`) ở output stage. CPU có thể đọc và ghi log
fault sau đó, nhưng CPU không nằm trên đường shutdown chính.

`AOE = 0` nghĩa là PWM không tự bật lại. Caller cần xử lý nguyên nhân fault,
gọi `tim1_pwm_stop()` để clear cờ Break bằng software, rồi mới có thể gọi
`tim1_pwm_start()` khi `BKIN` không còn active. Polarity, safe state và latency
thực được quản lý bởi `HW-01`, `HW-02` và `TIME-01`.

## III. REQ2 - Vòng điều khiển dòng FOC

### A. Chuỗi điều khiển từ dòng đến duty

REQ1 tạo nền timing, feedback và protection. REQ2 dùng nền đó để chạy current
loop FOC:

```text
Ia/Ib/Ic + góc điện + Id/Iq reference
→ Clarke/Park
→ PI d/q
→ Vd/Vq
→ Inverse Park
→ Valpha/Vbeta
→ SVPWM
→ DutyA/DutyB/DutyC
```

MCU trực tiếp ghi duty vào TIM1, nhưng đại lượng thuật toán lựa chọn là vector
điện áp. Ba duty phải thay đổi theo tương quan để inverter tạo đúng điện áp
dây; tăng đồng đều cả ba duty có thể chỉ tạo common-mode và không đồng nghĩa
mô-men tăng.

### B. Clarke/Park - thay đổi hệ tọa độ

Khi không có zero-sequence, ba dòng thỏa `Ia + Ib + Ic = 0` nên chỉ có hai bậc
tự do. Clarke biểu diễn chúng thành vector `alpha-beta`; Park quay hệ tọa độ đó
theo góc điện rotor để thu được `Id/Iq`. Hai phép biến đổi không làm motor thay
đổi, chúng chỉ đổi ngôn ngữ toán học dùng để quan sát cùng một vector dòng.

### C. PI - lựa chọn Vd/Vq

PI so sánh `Id/Iq` với reference và tạo yêu cầu `Vd/Vq`. Khi vector điện áp
chạm giới hạn, prototype scale cả vector về vùng hợp lệ, dùng conditional
integration và tracking để giảm integrator windup. Giá trị gain thực phụ thuộc
`Rs`, `Ld`, `Lq` và bandwidth (`MC-01`).

### D. Inverse Park và SVPWM

Inverse Park đưa `Vd/Vq` về `Valpha/Vbeta`. SVPWM giới hạn vector trong vùng
linear gần `Vbus / sqrt(3)`, tạo ba duty tương đối và tận dụng bus voltage cao
hơn SPWM khoảng 15,5%. Over-modulation nằm ngoài mô hình SVPWM tuyến tính này.

### E. ISR và deadline 20 kHz

Current loop chạy 20 kHz nên mỗi chu kỳ dài 50 us. Mục tiêu dưới 12 us chỉ được
xác nhận bằng DWT hoặc scope trên target (`TIME-02`); compile/link không phải
timing evidence.

## IV. REQ3 - Field Weakening và giới hạn dòng

### A. Vì sao cần Field Weakening

Khi tốc độ tăng, Back-EMF tiến gần giới hạn điện áp mà inverter có thể tạo.
REQ3 dùng độ lớn điện áp yêu cầu của chu kỳ trước để xác định khi nào current
loop đang tiến gần voltage margin:

```text
Vd/Vq demand chu kỳ trước
→ so sánh với voltage margin
→ tạo Id adjustment âm
→ giới hạn lại Iq theo tổng dòng cho phép
→ đưa reference mới vào PI d/q
```

Field Weakening không ghi PWM và không thay thế FOC. Nó chỉ điều chỉnh reference
trước hai current PI đã có.

### B. Current Circle

Khi `Id` âm tăng về độ lớn, phần dòng còn lại dành cho mô-men phải giảm để tổng
dòng không vượt giới hạn:

\[
I_{q,max}=\sqrt{I_{max}^{2}-I_{d,ref}^{2}}
\]

Vì vậy Field Weakening và torque command không thể được giới hạn độc lập. Gain,
voltage margin, `Id_min`, `Imax`, Vbus feedback và execution time được quản lý
bởi `FW-01`, `SYS-02` và `TIME-03`. Mapping từ REQ3 sang function cụ thể nằm
trong [`firmware-architecture.md`](firmware-architecture.md).

### C. Các mở rộng liên quan

Over-modulation/Six-Step, thermal derating, demagnetization protection và Active
Short Circuit là các phạm vi riêng. Dependency an toàn và nhiệt tương ứng được
quản lý bởi `THERM-01` và `SAFE-01`; trạng thái feature hiện tại chỉ được cập
nhật trong [`project-context.md`](../reference/project-context.md).

## V. Cách đọc technical claim

| Loại thông tin | Nơi sở hữu |
| --- | --- |
| Project decision và current stage | [`project-context.md`](../reference/project-context.md) |
| Unknown, Assumption, hardware dependency | [`open-items.md`](../reference/open-items.md) |
| Build, test và hardware evidence | [`verification-plan.md`](verification-plan.md) |
| Source tree, API và mapping requirement | [`firmware-architecture.md`](firmware-architecture.md) |

Một giá trị xuất hiện trong công thức của tài liệu này không tự trở thành
hardware fact. Claim chỉ được nâng mức khi source chính thức hoặc evidence thỏa
điều kiện đóng của open item tương ứng.

## VI. Nguồn kỹ thuật

- Official source: [RM0440 - STM32G4 reference manual](https://www.st.com/resource/en/reference_manual/dm00355726-stm32g4-series-advanced-armbased-32bit-mcus-stmicroelectronics.pdf).
- Official source: [AN5310 - STM32G4 analog features guideline](https://www.st.com/resource/en/application_note/dm00607955-guideline-for-using-analog-features-of-stm32g4-series-versus-stm32f3-series-devices-stmicroelectronics.pdf).
