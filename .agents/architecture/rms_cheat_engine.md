# Kiến trúc & Mô tả kỹ thuật: Công cụ Cheat RMS (RecordStore Cheat Engine)

Tài liệu này mô tả chi tiết toàn bộ kiến trúc, giao thức IPC, cấu trúc nhị phân, thuật toán quét/lọc, ánh xạ phím điều khiển và cơ chế đồng bộ dữ liệu giữa C++ SDL2 UI và Java Core trong FreeJ2ME cho tính năng **Cheat RMS**.

---

## 1. Tổng quan & Cấu trúc phân tầng

Tính năng Cheat RMS được thiết kế theo mô hình Client-Server cục bộ giữa giao diện C++ (Front-end UI & Search Engine) và máy ảo Java (Back-end RecordStore Manager).

```
+-----------------------------------------------------------------------------------+
|                            C++ SDL2 UI (Front-end)                                |
|  - system_menu.h: Điều phối menu cấp độ MENU_LEVEL_RMS_CHEAT                      |
|  - rms_cheat_engine.h: Thuật toán quét (First/Next/Fuzzy), lưu ứng viên, UI render|
+-----------------------------------------┬-----------------------------------------+
                                          │ IPC (Socket / Pipe)
                                          │ 0x18 (GET) / 0x19 (SET)
                                          ▼
+-----------------------------------------------------------------------------------+
|                            Java Core (Back-end)                                   |
|  - Anbu.java: Nhận byte lệnh IPC, điều phối luồng bất đồng bộ                     |
|  - AndroidRecordStoreManager.java: Quét file .rsr & RAM cache, parse byte, apply  |
|  - RecordStoreImpl.java: Quản lý cache RAM records trong quá trình game chạy      |
+-----------------------------------------------------------------------------------+
```

### Điều hướng Menu
```
[MENU CHÍNH (C++ SDL2)]
          │
          └──> [MỤC 5: LƯU/TẢI DỮ LIỆU ➔] (MENU_LEVEL_RMS)
                 ├── 1. Tạo file lưu  ──> CMD_RMS_BACKUP (0x13)
                 ├── 2. Đọc file lưu ──> CMD_RMS_RESTORE (0x14)
                 ├── 3. Xóa dữ liệu  ──> CMD_RMS_CLEAR (0x15)
                 └── 4. 🔍 Cheat RMS ──> [MENU_LEVEL_RMS_CHEAT]
                                                ├── Lần quét 1 (First Scan / Fuzzy Init)
                                                ├── Chơi tiếp & Lưu mới trong game
                                                ├── Lọc tiếp (Next Scan: =, +, -, ≠, =)
                                                └── Chỉnh sửa & Ghi đè (Apply to Disk + RAM)
```

---

## 2. Giao thức IPC & Định dạng dữ liệu trao đổi

### 2.1. Bảng mã lệnh IPC
| Mã lệnh | Tên lệnh | Hướng | File trung gian | Mô tả |
| :---: | :--- | :---: | :--- | :--- |
| `0x18` | `CMD_RMS_CHEAT_GET_FIELDS` | C++ ➔ Java | `/tmp/freej2me_rms_fields` | Yêu cầu Java trích xuất toàn bộ các giá trị nhị phân từ tất cả các RecordStore của game |
| `0x19` | `CMD_RMS_CHEAT_SET_FIELD` | C++ ➔ Java | `/tmp/freej2me_rms_set` | Yêu cầu Java ghi đè giá trị mới vào file `.rsr` và cập nhật trực tiếp cache RAM |

### 2.2. Chi tiết quy trình lệnh `0x18` (`CMD_RMS_CHEAT_GET_FIELDS`)
1. **C++**: Xóa các file cũ `/tmp/freej2me_rms_fields` và `.tmp`, sau đó gửi byte lệnh `0x18`.
2. **C++**: Đợi file xuất hiện (thời gian chờ tối đa 1200ms với chu kỳ kiểm tra 25ms).
3. **Java (`Anbu.java` -> `AndroidRecordStoreManager.dumpRmsCheatFields()`)**:
   - Chạy trên một `Thread` riêng biệt để không block game loop.
   - Quét đồng thời 2 nguồn:
     - Bộ nhớ RAM: `suiteRecordStores.get(suiteName)` -> các `RecordStoreImpl.records`.
     - Ổ đĩa: Thư mục `./rms/<suiteName>/` quét các file khớp mẫu `<storeName>.<recordId>.rsr`.
   - Đọc mảng byte và phân tích thành các trường giá trị.
   - Ghi dữ liệu ra `/tmp/freej2me_rms_fields.tmp`, sau đó atomic rename sang `/tmp/freej2me_rms_fields`.

#### Định dạng tệp `/tmp/freej2me_rms_fields`:
* **Dòng 1**: Tổng số trường giá trị trích xuất được.
* **Các dòng tiếp theo**: `<StoreName>#<RecordId>@<ByteOffset>|<Giá_trị>|<Loại_dữ_liệu>`
  * `StoreName`: Tên của RecordStore (ví dụ: `SaveData`, `Config`).
  * `RecordId`: ID của bản ghi (bắt đầu từ 1).
  * `ByteOffset`: Vị trí offset trong mảng dữ liệu (tính từ byte 0 của payload, bỏ qua header 12 bytes).
  * `Giá_trị`: Giá trị số nguyên đọc được.
  * `Loại_dữ_liệu`: `1b` (1 Byte), `2be` (2B Big-Endian), `2le` (2B Little-Endian), `4be` (4B Big-Endian), `4le` (4B Little-Endian).

*Ví dụ:*
```text
350
SaveData#1@16|1000|4be
SaveData#1@20|50|2be
Settings#1@4|1|1b
```

### 2.3. Chi tiết quy trình lệnh `0x19` (`CMD_RMS_CHEAT_SET_FIELD`)
1. **C++**: Khi người dùng nhấn phím **[A]** tại mục cần lưu, C++ ghi thông số vào `/tmp/freej2me_rms_set` theo định dạng:
   ```text
   <StoreName>#<RecordId>@<ByteOffset>|<Giá_trị_mới>|<Loại_dữ_liệu>
   ```
2. **C++**: Gửi byte lệnh `0x19` sang Java.
3. **Java (`Anbu.java` -> `AndroidRecordStoreManager.setRmsCheatField()`)**:
   - Parse các trường từ `/tmp/freej2me_rms_set`.
   - Tìm payload hiện tại từ file hoặc RAM cache của `RecordStoreImpl`.
   - Encode giá trị số mới thành bytes và ghi đè vào payload tại vị trí `ByteOffset`.
   - Ghi ngược payload cùng header 12 bytes vào file `.rsr` trên đĩa.
   - Cập nhật mảng byte trong cache RAM `rsi.records.put(recId, buf)`.

---

## 3. Cấu trúc nhị phân RecordStore (.rsr) & Thuật toán trích xuất

### 3.1. Cấu trúc file nhị phân `.rsr`
Mỗi bản ghi trong thư mục RMS được lưu dưới dạng file nhị phân:
```
+---------------+---------------+---------------+---------------------------------------+
|  recordId(4B) |    tag (4B)   |  dataLen (4B) |        Payload Data (dataLen Bytes)   |
|   (Big-Endian)|  (Big-Endian) |  (Big-Endian) |                                       |
+---------------+---------------+---------------+---------------------------------------+
0               4               8               12                                   12 + len
```
* **Offset 0..11 (Header 12 bytes)**:
  * `recordId`: ID của bản ghi (int32).
  * `tag`: Tag nội bộ (int32).
  * `dataLen`: Kích thước thực của mảng dữ liệu (int32).
* **Offset 12 trở đi (Payload)**: Toàn bộ dữ liệu thực tế do game lưu vào. `ByteOffset` trong công cụ cheat tính bắt đầu từ byte đầu tiên của Payload này.

### 3.2. Thuật toán trích xuất dữ liệu (`dumpRmsCheatFields`)
Với mỗi bản ghi có chiều dài `len`:
1. **1 Byte (`1b`)**:
   Duyệt `i` từ `0` đến `len - 1`:
   - $val = buf[i] \ \& \ 0xFF$
2. **2 Bytes (`2be` / `2le`)**:
   Duyệt `i` từ `0` đến `len - 2`:
   - Big-Endian: $valBE = ((buf[i] \ \& \ 0xFF) \ll 8) \ | \ (buf[i + 1] \ \& \ 0xFF)$
   - Little-Endian: $valLE = (buf[i] \ \& \ 0xFF) \ | \ ((buf[i + 1] \ \& \ 0xFF) \ll 8)$
   - *Tối ưu*: Nếu $valLE == valBE$ (2 byte giống nhau), chỉ ghi nhận `2be` để loại bỏ trùng lặp.
3. **4 Bytes (`4be` / `4le`)**:
   Duyệt `i` từ `0` đến `len - 4`:
   - Big-Endian: Đọc 32-bit theo thứ tự byte $0, 1, 2, 3$.
   - Little-Endian: Đọc 32-bit theo thứ tự byte $3, 2, 1, 0$.
   - *Tối ưu*: Nếu $valLE == valBE$, chỉ ghi nhận `4be`.

---

## 4. Cơ chế Tìm kiếm & Lọc (Search Engine)

Engine phía C++ (`cpp/sdl2/rms_cheat_engine.h`) quản lý trạng thái qua các cấu trúc:
* `c_allRmsCheatFields`: Toàn bộ các biến đọc từ snapshot RMS mới nhất.
* `c_rmsCheatCandidates`: Danh sách các biến thỏa mãn điều kiện lọc.
* `c_rmsCheatScanCount`: Số lần quét (`0`: First Scan, `>= 1`: Next Scan).

### 4.1. Lần quét đầu tiên (First Scan)
Hỗ trợ 2 chế độ quét ban đầu:
1. **Quét giá trị cụ thể (`c_rmsCheatScanMode = 0`)**:
   - So khớp chính xác: `item.value == target_val`.
   - Kết hợp bộ lọc loại biến (`TypeFilter`):
     - `0`: Tất cả (1 - 4 Bytes).
     - `1`: 4 Bytes (`4be`, `4le` - Int32).
     - `2`: 2 Bytes (`2be`, `2le` - Int16 Short).
     - `3`: 1 Byte (`1b` - Int8 / Byte).
2. **Quét mờ toàn bộ RMS / Fuzzy Init (`c_rmsCheatScanMode = 5`)**:
   - Lưu toàn bộ các vị trí biến hiện tại vào `c_rmsCheatCandidates` làm mốc so sánh ban đầu (baseline snapshot).

### 4.2. Các lần lọc tiếp theo (Next Scan)
Sau khi game phát sinh thay đổi và lưu mới, người dùng chọn **🔍 Lọc tiếp**:
1. C++ gọi `fetch_rms_from_java()` để nạp snapshot RMS mới nhất.
2. Ánh xạ các vị trí `full_id` cũ sang giá trị mới (`current_val`) và so sánh với giá trị trước đó (`prev_val`):
   * **Bằng giá trị cụ thể (`mode = 0`)**: `current_val == target_val`.
   * **▲ Đã tăng (`mode = 1`)**: `current_val > prev_val`.
   * **▼ Đã giảm (`mode = 2`)**: `current_val < prev_val`.
   * **✦ Đã thay đổi (`mode = 3`)**: `current_val != prev_val`.
   * **〓 Không đổi (`mode = 4`)**: `current_val == prev_val`.
3. Cập nhật `orig_value = current_val` và giảm tập ứng viên `c_rmsCheatCandidates`.

---

## 5. Bản đồ phím điều khiển (Key Mappings & UX)

Giao diện hỗ trợ đầy đủ các phím gamepad cầm tay (RG35XX H / Miyoo Mini):

### 5.1. Màn hình Quét lần 1 (First Scan)
* **D-Pad Lên / Xuống**: Chuyển đổi giữa Chế độ nhập số cụ thể và Quét mờ toàn bộ RMS.
* **D-Pad Trái / Phải**: Tăng / Giảm giá trị cần tìm `±1`.
* **Phím Y / X**: Tăng / Giảm nhanh giá trị `±10,000`.
* **Phím L1 / R1**: Chuyển bộ lọc kích thước dữ liệu (`Tất cả` ➔ `4 Bytes` ➔ `2 Bytes` ➔ `1 Byte`).
* **Phím A**: Bắt đầu quét dữ liệu RMS.
* **Phím B**: Quay lại menu `Lưu/Tải Dữ Liệu`.

### 5.2. Màn hình Kết quả & Danh sách ứng viên
* **Khi duyệt danh sách kết quả (`c_rmsCheatSelectedIndex >= 0`)**:
  * **D-Pad Lên / Xuống**: Cuộn chọn giữa các vị trí byte (hỗ trợ cuộn mượt và hiển thị tối đa 100 kết quả đầu tiên).
  * **D-Pad Trái / Phải**: Tăng / Giảm giá trị của biến đang chọn `±1`.
  * **Phím L1 / R1**: Tăng / Giảm giá trị `±100`.
  * **Phím Y / X**: Tăng / Giảm nhanh giá trị `±10,000`.
  * **Phím A**: **Áp dụng (Apply)** - Ghi giá trị mới vào file RMS và cập nhật RAM.
  * **D-Pad Lên** (khi ở đầu danh sách): Di chuyển lên các nút chức năng trên thanh header (`🔍 Lọc tiếp` / `🔄 Quét mới`).
  * **Phím B**: Quay lại menu cấp trước.

* **Khi chọn nút trên thanh header**:
  * **D-Pad Trái / Phải**: Chọn giữa nút `🔍 Lọc tiếp` và `🔄 Quét mới`.
  * **D-Pad Xuống**: Quay lại danh sách kết quả.
  * **Phím A**:
    * Tại `🔍 Lọc tiếp`: Kích hoạt chế độ thiết lập điều kiện lọc tiếp theo (`c_rmsCheatFilterEditing = true`).
    * Tại `🔄 Quét mới`: Đặt lại tìm kiếm (Reset về First Scan).

* **Khi đang thiết lập điều kiện Lọc tiếp (`c_rmsCheatFilterEditing = true`)**:
  * **D-Pad Lên / Xuống**: Chọn kiểu lọc (`=`, `▲ Đã tăng`, `▼ Đã giảm`, `✦ Đã đổi`, `〓 Không đổi`).
  * **D-Pad Trái / Phải / L1 / R1 / Y / X**: Chỉnh giá trị số cần lọc (nếu chọn chế độ `=`).
  * **Phím A**: Bắt đầu thực hiện lọc tiếp.
  * **Phím B**: Hủy bỏ, quay lại duyệt danh sách.

---

## 6. Quy trình phối hợp người dùng (Full Workflow Example)

1. **Bước 1 (Lưu game ban đầu)**:
   - Vào game J2ME, thực hiện lưu game (ví dụ tiền đang là `500`).
2. **Bước 2 (Quét lần 1)**:
   - Nhấn phím `Menu` ➔ Chọn `Lưu/Tải Dữ Liệu` ➔ Chọn `🔍 Cheat RMS`.
   - Chọn loại biến `4 Bytes (Int32)` (hoặc để `Tất cả`).
   - Nhập giá trị `500` ➔ Nhấn `[A]` để quét (ví dụ tìm được 45 vị trí).
3. **Bước 3 (Tạo biến động & Lưu mới)**:
   - Nhấn `[B]` ra lại game, đánh quái hoặc mua đồ để tiền tăng lên `650`.
   - Thực hiện lưu game lần nữa trong menu trò chơi.
4. **Bước 4 (Lọc tiếp)**:
   - Vào lại `🔍 Cheat RMS` ➔ Chọn nút `🔍 Lọc tiếp` ➔ Nhấn `[A]`.
   - Chọn kiểu lọc `= 650` (hoặc chọn `▲ Đã tăng (+)` nếu không nhớ rõ số tiền) ➔ Nhấn `[A]`.
   - Danh sách thu hẹp lại còn 1 vị trí chính xác (ví dụ: `SaveGame#1@32`).
5. **Bước 5 (Ghi đè & Nhận kết quả)**:
   - Dùng phím `X` hoặc `Trái/Phải` tăng tiền lên `99999`.
   - Nhấn `[A]` để ghi trực tiếp vào RMS.
   - Quay lại game và nạp lại save (Load Game) để nhận ngay 99,999 vàng.
