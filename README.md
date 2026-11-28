# SmartFarm -- Hệ thống giám sát độ ẩm đất và điều khiển đầu ra IoT

## 1. Giới thiệu

SmartFarm là mô hình IoT phục vụ giám sát độ ẩm đất tại nhiều khu vực
(Zone01--Zone04). Hệ thống sử dụng ESP32 để thu thập dữ liệu cảm biến,
truyền dữ liệu qua MQTT đến Node-RED và hiển thị thông tin trên
Dashboard.

Trong mô hình hiện tại, **LED kết hợp điện trở được sử dụng để minh họa
tín hiệu đầu ra**. LED không phải máy bơm và mô hình không triển khai
module relay, máy bơm hoặc hệ thống ống tưới thực tế.

## 2. Chức năng chính

-   Thu thập dữ liệu độ ẩm đất từ cảm biến.
-   Chuyển đổi dữ liệu cảm biến thành giá trị độ ẩm phần trăm.
-   Giám sát độc lập bốn khu vực Zone01, Zone02, Zone03 và Zone04.
-   Hỗ trợ Zone02 sử dụng ba cảm biến và tính giá trị độ ẩm trung bình.
-   Truyền dữ liệu và nhận lệnh điều khiển thông qua MQTT.
-   Hỗ trợ chế độ AUTO và MANUAL.
-   Điều khiển LED để minh họa trạng thái đầu ra.
-   Hỗ trợ Emergency Stop và Emergency Reset.
-   Giám sát kết nối thiết bị bằng Heartbeat/Keep Alive.
-   Hiển thị dữ liệu và trạng thái trên Node-RED Dashboard.
-   Lưu lịch sử độ ẩm bằng SQLite (nếu đã cấu hình trong flow Node-RED).

## 3. Cấu hình các Zone

  -------------------------------------------------------------------------
  Khu vực                        ESP32       Cảm biến độ ẩm Đầu ra minh họa
  --------------- -------------------- -------------------- ---------------
  Zone01                             1                    1 LED + điện trở

  Zone02                             1                    3 LED + điện trở

  Zone03                             1                    1 LED + điện trở

  Zone04                             1                    1 LED + điện trở

  **Tổng cộng**                  **4**                **6** **4 đầu ra LED
                                                            (theo cấu hình
                                                            mô hình)**
  -------------------------------------------------------------------------

Zone01, Zone03 và Zone04 sử dụng cấu hình cảm biến tiêu chuẩn. Zone02 có
thêm hai cảm biến để theo dõi độ ẩm tại ba vị trí trong cùng khu vực.

Giá trị độ ẩm trung bình Zone02 được tính theo công thức:

\[ H\_{TB} = `\frac{H_1 + H_2 + H_3}{3}`{=tex} \]

Trong đó, (H_1), (H_2), (H_3) lần lượt là giá trị độ ẩm của ba cảm biến.

## 4. Công nghệ sử dụng

-   **ESP32:** bộ điều khiển tại từng Zone.
-   **Wokwi:** mô phỏng mạch điện và hoạt động của ESP32.
-   **Visual Studio Code:** môi trường làm việc.
-   **PlatformIO:** quản lý và biên dịch firmware.
-   **Arduino Framework:** nền tảng lập trình ESP32.
-   **MQTT:** giao thức truyền nhận dữ liệu và lệnh điều khiển.
-   **HiveMQ Cloud:** MQTT Broker.
-   **Node-RED:** xử lý dữ liệu, điều phối luồng và xây dựng Dashboard.
-   **SQLite:** lưu trữ lịch sử dữ liệu (nếu được bật trong cấu hình dự
    án).

## 5. Cấu trúc dự án tham khảo

``` text
SmartFarm/
├── Zone01/
│   ├── platformio.ini
│   └── src/
│       └── main.cpp
├── Zone02/
│   ├── platformio.ini
│   └── src/
│       └── main.cpp
├── Zone03/
│   ├── platformio.ini
│   └── src/
│       └── main.cpp
├── Zone04/
│   ├── platformio.ini
│   └── src/
│       └── main.cpp
├── Node-RED/
│   └── flows.json
└── README.md
```

Tên thư mục và vị trí các tệp có thể khác tùy theo cấu trúc thực tế của
bộ mã nguồn.

## 6. Phần cứng mô phỏng

### 6.1. Zone tiêu chuẩn (Zone01, Zone03, Zone04)

  Linh kiện                  Kết nối tham khảo              Chức năng
  -------------------------- ------------------------------ --------------------------
  Cảm biến độ ẩm -- VCC      VIN/nguồn phù hợp              Cấp nguồn cảm biến
  Cảm biến độ ẩm -- GND      GND                            Nối đất chung
  Cảm biến độ ẩm -- SIG/AO   GPIO34 (ADC)                   Đọc tín hiệu analog
  LED                        GPIO25 qua điện trở nối tiếp   Minh họa tín hiệu đầu ra

### 6.2. Zone02 -- Multi Sensor

Zone02 sử dụng ba cảm biến độ ẩm. Theo cấu hình mô phỏng được mô tả
trong báo cáo, cảm biến thứ nhất kết nối GPIO34, hai cảm biến còn lại
kết nối GPIO35 và GPIO32. Cần đối chiếu lại sơ đồ Wokwi và mã nguồn của
Zone02 trước khi đấu nối hoặc thay đổi chân.

**Lưu ý:** Chân GPIO và nguồn cấp phải được kiểm tra theo đúng sơ đồ
wiring và firmware của từng Zone. Không mặc định mọi dự án có cùng cấu
hình chân nếu mã nguồn thực tế khác nhau.

## 7. Cài đặt và chạy firmware

1.  Cài đặt Visual Studio Code.
2.  Cài đặt extension PlatformIO IDE.
3.  Mở thư mục Zone cần chạy bằng Visual Studio Code.
4.  Kiểm tra tệp `platformio.ini` để xác nhận cấu hình board, framework
    và thư viện.
5.  Mở tệp `src/main.cpp`.
6.  Cập nhật thông tin Wi-Fi và MQTT Broker theo cấu hình môi trường của
    bạn.
7.  Biên dịch bằng chức năng **Build** của PlatformIO.
8.  Nếu chạy trên phần cứng, kết nối ESP32 và sử dụng **Upload**.
9.  Nếu chạy mô phỏng, mở project tương ứng trên Wokwi và khởi chạy mô
    phỏng theo cấu hình của project.

Lặp lại các bước trên cho Zone01, Zone02, Zone03 và Zone04.

## 8. Cấu hình MQTT

Hệ thống sử dụng MQTT để truyền dữ liệu từ ESP32 lên Broker và nhận lệnh
điều khiển từ hệ thống Node-RED.

Các topic tham khảo theo quy ước đặt tên của hệ thống:

``` text
smartfarm/zone0X/moisture
smartfarm/zone0X/state
smartfarm/zone0X/pump
smartfarm/zone0X/mode
smartfarm/zone0X/status
smartfarm/zone0X/control
smartfarm/zone0X/heartbeat
```

Trong đó `zone0X` được thay bằng `zone01`, `zone02`, `zone03` hoặc
`zone04` theo quy ước thống nhất trong firmware và Node-RED.

**Chú ý:** Các topic có từ `pump` có thể là tên topic kế thừa từ thiết
kế ban đầu. Nếu phần cứng thực tế chỉ dùng LED, cần kiểm tra firmware,
Node-RED và Dashboard để thống nhất ý nghĩa payload: trạng thái đầu ra
minh họa, không phải trạng thái máy bơm thực tế. Không tự ý đổi topic
nếu chưa sửa đồng bộ cả Publisher và Subscriber.

Không đưa mật khẩu Wi-Fi, MQTT username hoặc MQTT password thật lên
GitHub hay chia sẻ công khai. Nên lưu thông tin xác thực trong tệp cấu
hình riêng và loại tệp đó khỏi Git.

## 9. Luồng hoạt động tổng quát

### 9.1. Luồng dữ liệu (Uplink)

``` text
Cảm biến độ ẩm
      |
      v
    ESP32
      |
      v
 MQTT Broker (HiveMQ Cloud)
      |
      v
   Node-RED
      |
      v
   Dashboard
```

### 9.2. Luồng điều khiển (Downlink)

``` text
Dashboard
    |
    v
 Node-RED
    |
    v
MQTT Broker
    |
    v
  ESP32
    |
    v
GPIO điều khiển LED
```

## 10. Lưu trữ dữ liệu

Nếu flow Node-RED đã cấu hình SQLite, bảng dữ liệu lịch sử có các trường
được mô tả như sau:

  -----------------------------------------------------------------------
  Trường                              Ý nghĩa
  ----------------------------------- -----------------------------------
  `ID`                                Mã bản ghi

  `timestamp`                         Thời điểm ghi dữ liệu, ví dụ giá
                                      trị Unix timestamp mili giây

  `Moisture`                          Giá trị độ ẩm

  `Zone`                              Định danh khu vực tưới
  -----------------------------------------------------------------------

Cấu trúc bảng, kiểu dữ liệu và đơn vị timestamp cần được xác nhận theo
câu lệnh tạo bảng và flow Node-RED thực tế.

## 11. Kiểm thử đề xuất

-   Kiểm tra ESP32 đọc được dữ liệu cảm biến.
-   Thay đổi giá trị mô phỏng của cảm biến và kiểm tra dữ liệu độ ẩm.
-   Kiểm tra phép tính trung bình của ba cảm biến Zone02.
-   Kiểm tra Publish/Subscribe MQTT cho từng Zone.
-   Kiểm tra chế độ AUTO và MANUAL.
-   Kiểm tra lệnh bật/tắt LED.
-   Kiểm tra Emergency Stop và Emergency Reset.
-   Ngắt kết nối Wi-Fi hoặc MQTT để kiểm tra cơ chế reconnect.
-   Kiểm tra Heartbeat và trạng thái ONLINE/OFFLINE.
-   Kiểm tra dữ liệu được hiển thị trên Dashboard.
-   Kiểm tra bản ghi lịch sử SQLite nếu chức năng lưu trữ đã được triển
    khai.

## 12. Giới hạn mô hình

Đây là mô hình mô phỏng và kiểm thử chức năng IoT. LED và điện trở chỉ
biểu diễn trạng thái tín hiệu đầu ra của thuật toán. Mô hình không chứng
minh khả năng cấp nước, lưu lượng tưới, áp lực đường ống hoặc vận hành
máy bơm thực tế.

Trước khi triển khai hệ thống tưới ngoài thực tế, cần thiết kế và kiểm
thử riêng mạch công suất, relay/driver, máy bơm, van điện từ, nguồn cấp
và các biện pháp bảo vệ điện -- nước.
