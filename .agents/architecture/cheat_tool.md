# Kiến trúc: Công cụ Cheat (Canvas Int Inspector & Editor)

Tài liệu này mô tả chi tiết kiến trúc, giao thức IPC, định dạng trao đổi dữ liệu và luồng hoạt động giữa C++ SDL2 UI và Java Core cho tính năng Công cụ Cheat trong FreeJ2ME.

---

## 1. Tổng quan & Luồng hoạt động

```
[MENU CHÍNH (C++ SDL2)]
          │
          └──> [MỤC: CÔNG CỤ CHEAT ➔]
                 │
                 ├── 1. Mở Cheat ──> C++ gửi CMD_CHEAT_GET_FIELDS (0x16)
                 │                   Java quét biến int của màn hình hiện tại -> /tmp/freej2me_cheat_fields
                 │                   C++ đọc file và hiển thị [MENU_LEVEL_CHEAT]
                 │
                 └── 2. Áp dụng  ──> Người dùng chỉnh sửa giá trị và nhấn [A]
                                     C++ ghi dữ liệu -> /tmp/freej2me_cheat_set
                                     C++ gửi CMD_CHEAT_SET_FIELD (0x17)
                                     Java gán giá trị mới vào game & hiển thị Toast thông báo
```

---

## 2. Giao thức IPC & Mã lệnh

| Mã lệnh | Tên lệnh | Hướng | Mô tả |
| :--- | :--- | :---: | :--- |
| `0x16` | `CMD_CHEAT_GET_FIELDS` | C++ ➔ Java | Yêu cầu Java dùng Reflection trích xuất tất cả các biến kiểu `int` của màn hình (`Displayable`/`Canvas`) đang hoạt động. |
| `0x17` | `CMD_CHEAT_SET_FIELD` | C++ ➔ Java | Yêu cầu Java gán giá trị mới cho một biến cụ thể từ file chỉ định. |

---

## 3. Định dạng tệp trung gian trao đổi (/tmp/)

### 3.1. Danh sách biến: `/tmp/freej2me_cheat_fields`
Được Java ghi ra sau khi nhận lệnh `0x16`:
* **Dòng 1**: Tên class của màn hình (ví dụ: `com.gameloft.GameCanvas`).
* **Các dòng tiếp theo**: Mỗi dòng biểu diễn 1 biến theo cú pháp:  
  `<fieldName>|<currentValue>|<isStatic>`
  * `fieldName`: Tên biến (ví dụ: `score`, `hp`, hoặc tên bị obfuscate `a`, `b`).
  * `currentValue`: Giá trị số nguyên hiện tại (`int`).
  * `isStatic`: `1` nếu là biến tĩnh (`static`), `0` nếu là biến instance.

Ví dụ:
```
com.gameloft.GameCanvas
gold|15000|0
hp|100|0
maxHp|100|0
stage|2|0
soundEnabled|1|1
```

### 3.2. Cập nhật biến: `/tmp/freej2me_cheat_set`
Được C++ ghi ra trước khi gửi lệnh `0x17`:
* Cú pháp: `<fieldName>|<newValue>`

Ví dụ:
```
gold|99999
```

---

## 4. Cơ chế phía Java (`Anbu.java`)

1. **Khi nhận `0x16` (`CMD_CHEAT_GET_FIELDS`)**:
   * Lấy `Displayable cur = Mobile.getActiveDisplay().getCurrent()`.
   * Lấy `Class<?> clazz = cur.getClass()`. Duyệt ngược lên `clazz.getSuperclass()` (dừng lại khi gặp các class nền tảng `javax.microedition.*`).
   * Duyệt qua `clazz.getDeclaredFields()`. Lọc `field.getType() == int.class`.
   * Mở quyền truy cập `field.setAccessible(true)`.
   * Lấy giá trị qua `field.getInt(cur)` hoặc `field.getInt(null)` nếu là `static`.
   * Ghi nội dung vào `/tmp/freej2me_cheat_fields`.

2. **Khi nhận `0x17` (`CMD_CHEAT_SET_FIELD`)**:
   * Đọc `/tmp/freej2me_cheat_set`. Tách `fieldName` và `newValue`.
   * Tìm field tương ứng trong `cur.getClass()`.
   * Gán giá trị mới: `field.setInt(cur, newValue)`.
   * Gọi `OverlayText.show("Cheat: " + fieldName + " = " + newValue)`.
   * Gọi `forceRepaint()` để kích hoạt cập nhật màn hình game ngay tức thì.

---

## 5. Cơ chế phía C++ (`sdl2_core.cpp`)

1. **Hiển thị danh sách (`MENU_LEVEL_CHEAT`)**:
   * Đọc `/tmp/freej2me_cheat_fields`.
   * Hỗ trợ phân trang/cuộn mượt nếu danh sách vượt quá 7 dòng.
   * Hiển thị chỉ báo `< giá trị >` cho biến đang được chọn.
   * Tô màu cảnh báo (Vàng/Cam) nếu giá trị đã được người dùng chỉnh sửa khác với giá trị ban đầu khi quét.

2. **Xử lý phím điều khiển**:
   * **D-Pad Lên / Xuống**: Di chuyển giữa các biến.
   * **D-Pad Trái / Phải**: Giảm / Tăng `1` đơn vị.
   * **L1 / R1**: Giảm / Tăng nhanh `100` đơn vị.
   * **X / Y**: Giảm / Tăng nhanh `1000` đơn vị.
   * **Phím A**: Ghi file `/tmp/freej2me_cheat_set` và gửi lệnh `0x17`.
   * **Phím B**: Quay lại `MENU_LEVEL_MAIN`.
