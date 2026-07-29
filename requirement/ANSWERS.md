# Đáp án tổng hợp Motor Control

- [REQ1 - PWM, ADC và BKIN](#req1)
- [REQ2 - FOC, PI và SVPWM](#req2)

---

<a id="req1"></a>

## REQ1 - PWM, ADC và BKIN

### Câu 1 — Tính toán Dead-time Register (DTG)

Với `f_CLK = 170 MHz` được dùng làm timer clock cho `TIM1` và `CKD = DIV1`:

\[
t_{DTS}=\frac{1}{170\,MHz}=5.88235\,ns
\]

Các vùng giải mã `DTG[7:0]`:

\[
\begin{aligned}
0xx &: DT=DTG[7:0]\times t_{DTS}\\
10x &: DT=(64+DTG[5:0])\times2\times t_{DTS}\\
110 &: DT=(32+DTG[4:0])\times8\times t_{DTS}\\
111 &: DT=(32+DTG[4:0])\times16\times t_{DTS}
\end{aligned}
\]

Dead-time yêu cầu tương ứng:

\[
N=\frac{1.2\,\mu s}{5.88235\,ns}=204\,t_{DTS}
\]

Giá trị 204 thuộc vùng `10x`:

\[
(64+DTG[5:0])\times2=204
\]

\[
DTG[5:0]=38=0b100110
\]

Ghép với `DTG[7:6]=10`:

\[
DTG[7:0]=0b10\,100110=\boxed{0xA6}
\]

Kiểm tra ngược:

\[
(64+38)\times2\times5.88235\,ns=1.2\,\mu s
\]

Vì vậy cần ghi `0xA6` vào trường `DTG[7:0]` của thanh ghi
`TIM1->BDTR`.

### Câu 2 — Dạng sóng PWM và bù dead-time

Quy ước `I_phase > 0` là dòng đi từ inverter vào động cơ. Trong dead-time,
high-side và low-side cùng OFF nhưng dòng cuộn dây vẫn tiếp tục do tính cảm của
động cơ. Khi `I_phase > 0`, diode low-side dẫn làm điện áp thực tế cấp cho cuộn
dây động cơ thấp hơn giá trị do thuật toán FOC tính toán, vì vậy FOC chạy trên
MCU phải tăng duty cycle để bù. Khi `I_phase < 0`, diode high-side dẫn làm điện
áp thực tế cao hơn giá trị do thuật toán FOC tính toán, vì vậy FOC phải giảm
duty cycle để bù. `TIM1` chỉ tạo complementary PWM và chèn dead-time; việc bù
dead-time do FOC thực hiện dựa trên chiều dòng `I_phase`.

### Câu 3 — Thời điểm Trigger ADC

ADC không đo trực tiếp dòng pha mà đo điện áp trên điện trở shunt đặt dưới
low-side MOSFET. Tại Bottom Peak, low-side MOSFET đang mở nên dòng pha đi qua
shunt; đồng thời các MOSFET đã chuyển trạng thái xong và tín hiệu đo đã ổn định.
Tại Top Peak, high-side MOSFET đang mở còn low-side đóng, khiến dòng pha bỏ qua
low-side shunt; vì vậy giá trị ADC không đại diện đúng cho dòng pha. Do đó Bottom
Peak được chọn vì dòng pha vừa đi qua shunt vừa nằm trong khoảng tín hiệu ổn
định, không đơn thuần vì timer có `CNT = 0`.

Khi `T_on < 1.5 us`, khoảng low-side mở có thể không đủ vì dead-time `1.2 us` đã
chiếm phần lớn thời gian, phần còn lại còn phải dành cho quá trình chuyển mạch,
tín hiệu shunt ổn định và ADC lấy mẫu. ADC vẫn có thể hoàn thành conversion
nhưng sample có thể không hợp lệ. Khi đó driver không sử dụng dòng của phase có
khoảng đo quá ngắn mà chọn hai phase còn lại có tín hiệu hợp lệ, sau đó tính
phase bị thiếu từ quan hệ \(I_A+I_B+I_C=0\). Nếu không còn đủ hai phase hợp lệ,
driver phải giới hạn duty hoặc modulation để duy trì khoảng lấy mẫu tối thiểu.

### Câu 4 — Hardware Break và Software Interrupt

BKIN được dùng vì tín hiệu từ comparator tác động trực tiếp lên Break logic của
TIM1, hardware tự clear `MOE` và đưa toàn bộ PWM về trạng thái an toàn mà không
cần CPU. Nếu dùng EXTI, fault phải đi qua NVIC, phân xử priority, interrupt
masking, lưu context, chạy ISR rồi ghi register để tắt PWM, nên latency dài hơn
và có jitter. Với Cortex-M4 170 MHz, riêng thời gian vào ISR lý tưởng khoảng 12
cycle, tương đương `70.6 ns`, chưa tính EXTI và thời gian thực thi lệnh, nên
không thể bảo đảm yêu cầu shutdown dưới `100 ns`. Vì vậy BKIN đảm nhiệm shutdown
khẩn cấp, còn ISR chỉ dùng để ghi nhận fault và quản lý recovery.

---

<a id="req2"></a>

## REQ2 - FOC, PI và SVPWM

### Câu 1 - Ngân sách Thời gian Real-Time và FPU Optimization

#### 1. Ảnh hưởng khi vòng FOC mất 35 us

Vòng điều khiển 20 kHz có chu kỳ `50 us`. Nếu `FOC_RunCurrentLoop()` mất
`35 us` thì tải CPU của riêng vòng FOC là:

\[
CPU_{FOC}=\frac{35}{50}\times100\%=70\%
\]

```text
Một chu kỳ 50 us
┌─────────────────────────────────────────────┐
│        FOC: 35 us        │ Còn lại: 15 us  │
│           70%            │       30%        │
└─────────────────────────────────────────────┘
```

Trong 70% thời gian FOC ISR chạy, main loop và các tác vụ có priority thấp hơn
phải chờ. CAN vẫn có thể nhận frame bằng hardware nhưng CPU xử lý chậm làm tăng
latency và có nguy cơ đầy FIFO; đọc tay ga và State Machine cũng bị trễ hoặc
xuất hiện jitter. Nếu interrupt priority cao hơn chen vào, thời gian hoàn thành
FOC còn tăng thêm; khi tổng thời gian vượt một chu kỳ, vòng tiếp theo bị pending
và thời điểm cập nhật PWM không còn ổn định.

FOC mất `35 us` có thể vẫn kết thúc trước deadline `50 us` trong điều kiện lý
tưởng nên hệ thống chưa lỗi ngay. Tuy nhiên, nó chiếm 70% CPU, vi phạm mục tiêu
dưới `12 us` và không để lại timing margin an toàn cho các tác vụ khác cũng như
tình huống worst-case.

#### 2. Kỹ thuật đưa thời gian thực thi xuống dưới 10 us

Để giảm thời gian FOC ISR xuống dưới `10 us`, trên STM32G4 tôi chọn `float32`
thực thi bằng FPU phần cứng cho Clarke, Park, PI, Inverse Park và SVPWM; CORDIC
được dùng cho Sin/Cos vì FPU không xử lý trực tiếp hàm lượng giác. Các hàm nhỏ
được inline, còn hệ số cố định và giá trị nghịch đảo được tính trước.

```text
Phép toán float ───────────────→ FPU ───────────────┐
Sin/Cos ───────────────────────→ CORDIC ────────────┼→ Giảm số lệnh CPU
Hàm nhỏ và phép tính lặp ──────→ Inline/Precompute ─┘   Mục tiêu ISR < 10 us
```

Nếu MCU không có CORDIC, LUT Sin/Cos có thể thay thế với sự đánh đổi giữa bộ nhớ
và độ chính xác. Q15 không được ưu tiên trên Cortex-M4F vì phải quản lý thêm
thang đo, tràn số và giới hạn giá trị, trong khi MCU đã có FPU phần cứng.

### Câu 2 - Cân chỉnh PI Dòng điện và Khống chế Bão hòa

#### 1. Tính giá trị khởi tạo cho Kp và Ki

Tôi xem quan hệ giữa điện áp và dòng điện trên mỗi trục d, q như một tải R-L.
Điện cảm làm dòng điện không thể thay đổi tức thời, còn điện trở tạo ra sụt áp.
Vì vậy, tôi chọn tỷ lệ giữa `Ki` và `Kp` theo `Rs/L` để bộ PI bù lại đặc tính
R-L của cuộn dây, đồng thời dùng bandwidth dòng điện `omega_c` để xác định tốc
độ đáp ứng mong muốn:

\[
\frac{K_i}{K_p}=\frac{R_s}{L}
\]

Từ đó, giá trị khởi tạo cho hai bộ PI được tính như sau:

\[
K_{pd}=L_d\omega_c,\qquad K_{id}=R_s\omega_c
\]

\[
K_{pq}=L_q\omega_c,\qquad K_{iq}=R_s\omega_c
\]

`Kp` phụ thuộc vào điện cảm nên `Kp_d` và `Kp_q` có thể khác nhau khi `Ld` khác
`Lq`. `Ki` phụ thuộc vào điện trở `Rs`, vì vậy hai trục có cùng `Ki` khi sử dụng
cùng bandwidth. Bandwidth càng lớn thì vòng dòng đáp ứng càng nhanh.

#### 2. Chống tích lũy khâu I khi Vq bão hòa

Khâu I lưu lại sai lệch dòng điện được cộng dồn qua các chu kỳ. Khi PI yêu cầu
điện áp vượt quá khả năng của inverter, điện áp đầu ra bị giới hạn tại `Vmax`,
nhưng khâu I vẫn có thể tiếp tục tăng. Khi giảm ga, phần tích lũy còn lớn khiến
điện áp tiếp tục bão hòa, làm dòng và mô-men giảm chậm hoặc gây giật.

\[
V_{q,sat}=clamp(K_p e_q+V_{q,integrator},-V_{max},V_{max})
\]

`Vq_unsat` là điện áp mà PI mong muốn tạo ra, nhưng inverter chỉ có thể đáp ứng
trong khoảng từ `-Vmax` đến `Vmax`. Vì vậy, khi `Vq_unsat` đã lớn hơn `Vmax`,
điện áp thực tế không thể tăng thêm nữa. Nếu lúc này `error_q` vẫn dương, tiếp
tục cộng sai lệch vào integrator chỉ làm giá trị yêu cầu tăng cao hơn mà không
làm thay đổi điện áp thực tế, nên tôi tạm dừng cập nhật khâu I.

Ngược lại, khi `error_q` đổi sang âm, nó đang giúp kéo điện áp yêu cầu trở lại
vùng cho phép nên integrator được cập nhật lại. Trường hợp bão hòa ở giới hạn âm
được xử lý tương tự. Từ lập luận này, điều kiện trong code được viết như sau:

```c
Vq_unsat = Kp * error_q + Vq_integrator;
Vq_sat = clamp(Vq_unsat, -Vmax, Vmax);

if (!((Vq_unsat > Vmax && error_q > 0.0f) ||
      (Vq_unsat < -Vmax && error_q < 0.0f)))
{
    Vq_integrator += Ki * error_q * Ts;
}
```

Như vậy, integrator chỉ bị dừng khi nó làm trạng thái bão hòa nặng hơn. Khi sai
lệch giúp điện áp thoát khỏi giới hạn, integrator tiếp tục được cập nhật.

### Câu 3 - Bão hòa SVPWM và giới hạn điện áp

#### 1. Khả năng tận dụng điện áp Bus DC

Trong vùng điều chế tuyến tính, SPWM sử dụng được biên độ điện áp tối đa bằng
`Vbus / 2`, còn SVPWM sử dụng được đến `Vbus / sqrt(3)`. So sánh hai giới hạn:

\[
\frac{V_{max,SVPWM}}{V_{max,SPWM}}
=\frac{V_{bus}/\sqrt{3}}{V_{bus}/2}
=\frac{2}{\sqrt{3}}
\approx1.1547
\]

Giá trị `1.1547` nghĩa là với cùng một điện áp Bus DC, SVPWM tận dụng được điện
áp cao hơn SPWM khoảng `15.47%`, có thể làm tròn thành `15.5%`.

#### 2. Giới hạn Valpha và Vbeta khi vượt Vmax

`Valpha` và `Vbeta` là hai thành phần của cùng một vector điện áp. Độ lớn của
vector được tính từ:

\[
V_s=\sqrt{V_{\alpha}^{2}+V_{\beta}^{2}},
\qquad V_{max}=\frac{V_{bus}}{\sqrt{3}}
\]

Khi xe cần tốc độ cao, PI có thể yêu cầu `Vs` lớn hơn khả năng mà inverter tạo
ra. Lúc này tôi tính một hệ số đưa độ lớn của vector trở về `Vmax`, rồi nhân cả
`Valpha` và `Vbeta` với cùng hệ số đó:

```c
Vs = sqrtf((Valpha * Valpha) + (Vbeta * Vbeta));
Vmax = Vbus / sqrtf(3.0f);

if (Vs > Vmax)
{
    scale = Vmax / Vs;
    Valpha *= scale;
    Vbeta *= scale;
}
```

Vì hai thành phần được nhân với cùng một hệ số, hướng của vector điện áp được
giữ nguyên và chỉ có biên độ giảm xuống. Cách này tránh làm thay đổi hướng
vector như khi giới hạn riêng từng thành phần.

Trong bài này, tôi giữ vector trong vùng điều chế tuyến tính thay vì tiếp tục đi
vào over-modulation. Sau khi được giới hạn, `Valpha` và `Vbeta` mới được đưa vào
SVPWM để tính ba duty cycle.
