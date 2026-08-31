# Kiến trúc: Sao lưu & Phục hồi dữ liệu RecordStore (RMS Backup & Restore)

Tài liệu này mô tả chi tiết kiến trúc, định dạng nhị phân, quy trình xuất/nhập (Backup/Restore/Clear) dữ liệu RecordStore (RMS) và luồng tương tác giữa C++ SDL2 UI và Java Core trong FreeJ2ME.

---

## 1. Tổng quan & Luồng hoạt động

```
[MENU CHÍNH (C++ SDL2)]
          │
          └──> [MỤC 5: LƯU/TẢI DỮ LIỆU ➔] (MENU_LEVEL_RMS)
                 ├── 1. Tạo file lưu  ──> C++ gửi CMD_RMS_BACKUP (0x13) ──> Java đóng gói RMS -> file timestamp
                 ├── 2. Đọc file lưu ──> [MENU_LEVEL_RMS_LIST] ──> Chọn file ──> Java nạp RMS & restartSession()
                 └── 3. Xóa dữ liệu  ──> [CONFIRM_CLEAR_RMS]   ──> Xác nhận ──> Java xóa RMS & restartSession()
```

---

## 2. Định dạng tệp nhị phân RMS Backup (`RMS\0`)

Tệp backup đóng gói toàn bộ các RecordStore của game thành một file nhị phân Big-Endian duy nhất:

### 2.1. File Header (8 bytes)
- `Magic` (4 bytes): `52 4d 53 00` (`"RMS\0"`).
- `StoreCount` (4 bytes `int`): Tổng số RecordStore có trong file.

### 2.2. Khối từng RecordStore
- `Name Length` (2 bytes `unsigned short`): Độ dài tên RecordStore (`writeUTF`).
- `Name` (N bytes `UTF-8`): Tên định danh của RecordStore.
- `NextRecordId` (4 bytes `int`): ID bản ghi tiếp theo (`lastRecordId + 1`).
- `Records`: Lặp qua `(NextRecordId - 1)` bản ghi:
  - `RecordId` (4 bytes `int`): ID bản ghi (1, 2, 3...).
  - `Marker / Auth` (2 bytes): `0x00 0x2B` (ký tự `'+'`).
  - `Data Length` (4 bytes `int`): Kích thước dữ liệu bản ghi.
  - `Data Bytes` (N bytes): Dữ liệu nhị phân của bản ghi.

---

## 3. Đường dẫn lưu trữ theo Game (Game-Isolated Storage)

Đường dẫn lưu trữ được cấu trúc cục bộ theo thư mục chứa file `.jar`:
```
<Thư_Mục_Chứa_JAR>/
   ├── Game_A.jar
   ├── Game_B.jar
   └── .rms/
        ├── Game_A/
        │    ├── 2026-08-31 21-30.rms
        │    └── 2026-09-01 10-15.rms
        └── Game_B/
             └── 2026-08-31 22-00.rms
```

---

## 4. Cơ chế đồng bộ C++ & Java

1. **Tạo file lưu (`CMD_RMS_BACKUP` - `0x13`)**:
   - C++ gửi lệnh sang Java.
   - Java trích xuất toàn bộ `.rsh` và `.rsr` trong `./rms/<suiteName>/`, đóng gói thành file `yyyy-MM-dd HH-mm.rms` trong thư mục `<jarDir>/.rms/<gameName>/`.
   - Hiển thị Toast Notification: *"Đã lưu dữ liệu: yyyy-MM-dd HH-mm"*.

2. **Đọc file lưu (`CMD_RMS_RESTORE` - `0x14`)**:
   - C++ quét thư mục `<jarDir>/.rms/<gameName>/` và hiển thị danh sách dạng thẻ trực quan.
   - Khi người dùng nhấn [A] chọn 1 file: C++ ghi đường dẫn file vào `/tmp/freej2me_rms_target` và gửi lệnh `0x14`.
   - Java đọc file backup, giải nén ghi đè vào `./rms/<suiteName>/`, làm mới bộ nhớ cache RMS và gọi `Mobile.restartSession(activeSessionIndex)`.
   - Menu đóng lại, game khởi động lại ngay với dữ liệu save mới.

3. **Xóa dữ liệu (`CMD_RMS_CLEAR` - `0x15`)**:
   - C++ hiển thị hộp thoại xác nhận `CONFIRM_CLEAR_RMS`.
   - Khi xác nhận: C++ gửi lệnh `0x15`.
   - Java xóa toàn bộ file trong `./rms/<suiteName>/`, làm mới cache và gọi `Mobile.restartSession(activeSessionIndex)`.
   - Game khởi động lại từ đầu như trạng thái mới cài đặt.
