# Kiến trúc & Mô tả kỹ thuật: Công cụ Cheat RAM (Memory Inspector & Editor)

Tài liệu này mô tả chi tiết toàn bộ kiến trúc, giao thức IPC, định dạng trao đổi dữ liệu, thuật toán duyệt đối tượng sâu, bộ lọc tìm kiếm và cơ chế đồng bộ giữa C++ SDL2 UI và Java Core trong FreeJ2ME cho tính năng **Công cụ Cheat RAM**.

---

## 1. Tổng quan & Luồng hoạt động

```
[MENU CHÍNH (C++ SDL2)]
          │
          └──> [MỤC: CÔNG CỤ CHEAT ➔] (MENU_LEVEL_CHEAT)
                 │
                 ├── 1. Mở / Quét ──> C++ gửi CMD_CHEAT_GET_FIELDS (0x16)
                 │                   Java duyệt cây đối tượng (Depth 4, Vector, Hashtable, Array) -> /tmp/freej2me_cheat_fields
                 │                   C++ đọc file, hiển thị danh sách biến hoặc bộ lọc tìm kiếm
                 │
                 ├── 2. Lọc biến ───> Hỗ trợ Exact (=), Tăng (+), Giảm (-), Đổi (≠), Không đổi (=), Quét mờ
                 │
                 └── 3. Áp dụng  ───> Người dùng chỉnh sửa giá trị và nhấn [A]
                                     C++ ghi <FullTarget>|<NewValue> -> /tmp/freej2me_cheat_set
                                     C++ gửi CMD_CHEAT_SET_FIELD (0x17)
                                     Java phân giải đường dẫn (Reflection) & gán giá trị mới vào game
```

---

## 2. Giao thức IPC & Định dạng dữ liệu trao đổi

### 2.1. Bảng mã lệnh IPC
| Mã lệnh | Tên lệnh | Hướng | File trung gian | Mô tả |
| :---: | :--- | :---: | :--- | :--- |
| `0x16` | `CMD_CHEAT_GET_FIELDS` | C++ ➔ Java | `/tmp/freej2me_cheat_fields` | Yêu cầu Java trích xuất toàn bộ các biến số nguyên (`int`, `long`, `short`, `byte`) từ bộ nhớ RAM |
| `0x17` | `CMD_CHEAT_SET_FIELD` | C++ ➔ Java | `/tmp/freej2me_cheat_set` | Yêu cầu Java gán giá trị mới cho biến được chỉ định |

### 2.2. Định dạng tệp danh sách biến `/tmp/freej2me_cheat_fields`
Được Java ghi ra sau khi nhận lệnh `0x16`:
* **Dòng 1**: Tổng số biến trích xuất được.
* **Các dòng tiếp theo**: `<FullTarget>|<Giá_trị>|<Loại_dữ_liệu>`
  * `FullTarget`: Định danh phân cấp của biến, cú pháp `<Path>#<FieldName>` hoặc `<Path>#<ArrayExpr>`
    * Bắt đầu từ màn hình: `Screen#gold`, `Screen.player#hp`, `Screen.players[0].stats#gold`
    * Bắt đầu từ MIDlet: `App.game#score`, `App.inventory[2]#count`
    * Bắt đầu từ Static Class: `com.gameloft.Game#instance`, `com.game.Hero.data[0]#gold`
  * `Giá_trị`: Giá trị số nguyên hiện tại (`int`).
  * `Loại_dữ_liệu`: `i` (`int`), `l` (`long`), `s` (`short`), `b` (`byte`).

*Ví dụ:*
```text
450
Screen.player#gold|15000|i
Screen.player#hp|100|i
Screen.players[0].stats#gold|999|i
App.inventory[0]#itemId|5|s
com.gameloft.GameCanvas#state|2|i
```

### 2.3. Định dạng tệp cập nhật biến `/tmp/freej2me_cheat_set`
Được C++ ghi ra trước khi gửi lệnh `0x17`:
* Cú pháp: `<FullTarget>|<Giá_trị_mới>`

*Ví dụ:*
```text
Screen.players[0].stats#gold|99999
```

---

## 3. Cơ chế duyệt đối tượng trong Java (`Anbu.java`)

### 3.1. Thuật toán duyệt đối tượng sâu (`exploreObject`)
Duyệt từ 3 gốc chính:
1. **Màn hình hiện tại**: `Mobile.getActiveDisplay().getCurrent()` (tiền tố `Screen`).
2. **MIDlet ứng dụng**: `loader.mainInst` (tiền tố `App`).
3. **Các lớp Static trong JAR**: Quét tất cả file `.class` trong JAR, duyệt các biến `public static` non-final.

### 3.2. Tính năng nâng cao & Giới hạn an toàn (Safe Guards)
* **Độ sâu đệ quy tối đa (Depth)**: Cho phép đi sâu tối đa **4 cấp** (`depth <= 4`) để chạm tới các model dữ liệu phức tạp của game RPG (`Canvas -> Game -> PlayerManager -> Hero -> Stats`).
* **Hỗ trợ Java Collections**:
  * `java.util.Vector`: Tự động duyệt tối đa 32 phần tử đầu, đường dẫn sinh dạng `path[k]`.
  * `java.util.Hashtable`: Tự động duyệt tối đa 32 entries đầu theo keys, đường dẫn sinh dạng `path[key]`.
* **Hỗ trợ mảng đa chiều & mảng đối tượng**:
  * Duyệt các mảng đối tượng `Object[]` (như `Actor[]`, `Entity[]`, `int[][]`).
  * Mảng 1 chiều cơ bản (`int[]`, `long[]`, `short[]`, `byte[]`): Quét tối đa 64 phần tử đầu.
* **Chống lặp vô hạn & Tràn bộ nhớ**:
  * Sử dụng `IdentityHashMap` để theo dõi các đối tượng đã duyệt (`visited`).
  * Ngắt dừng an toàn khi số biến đạt ngưỡng **15,000 fields**.

### 3.3. Cơ chế phân giải đường dẫn & Ghi đè (`setCheatField`)
Khi người dùng sửa giá trị một biến:
1. Java tách `Path` và `FieldExpr` qua ký tự `#`.
2. Hàm `resolveObjectFromPath` duyệt từng token qua dấu chấm `.`.
3. Hàm `resolveToken` tự động xử lý chỉ mục ngoặc vuông `[index]`:
   - Nếu đối tượng là `Vector`: Gọi `elementAt(index)`.
   - Nếu đối tượng là mảng (`Array`): Gọi `Array.get(obj, index)`.
   - Nếu đối tượng là `Hashtable`: Gọi `get(key)`.
4. Tìm trường `Field` đích (hỗ trợ cả superclass), mở quyền truy cập và gán giá trị mới theo kiểu tương ứng (`int`, `long`, `short`, `byte`).

---

## 4. Cơ chế phía C++ (`cheat_engine.h`)

### 4.1. Tìm kiếm & Lọc (Search Engine)
Hỗ trợ 2 giai đoạn tìm kiếm:
1. **Lần quét 1 (First Scan)**:
   * Quét giá trị cụ thể (`CHEAT_SCAN_EXACT`).
   * Hoặc quét mờ toàn bộ RAM (`CHEAT_SCAN_FUZZY_INIT`).
2. **Lọc tiếp theo (Next Scan)**:
   * `=`: Bằng giá trị cụ thể mới.
   * `▲`: Đã tăng so với lần quét trước.
   * `▼`: Đã giảm so với lần quét trước.
   * `✦`: Đã thay đổi so với lần quét trước.
   * `〓`: Giữ nguyên không đổi.

### 4.2. Thời gian chờ IPC & Bộ đệm
* Timeout đọc danh sách `/tmp/freej2me_cheat_fields`: Tăng lên **3000ms** (chu kỳ kiểm tra 25ms) để bảo đảm Java hoàn tất quét reflection trên các game nặng mà không bị ngắt quãng.
* Bộ đệm dòng đọc tệp: Mở rộng lên **1024 bytes** để chứa vừa các đường dẫn đối tượng lồng nhiều cấp.

### 4.3. Giao diện Máy tính Nhập số (Calculator Modal)
Được sử dụng đồng nhất cho cả 3 ngữ cảnh nhập số trong Công cụ Cheat:
1. **Tìm mới (`CALC_CTX_FIRST_SCAN`)**: Bấm `[A]` trên thẻ First Scan (chế độ `=`) để mở bàn phím gõ giá trị cần tìm. Bấm `[✔]` hoặc `[Start]` sẽ tự động bắt đầu quét First Scan.
2. **Lọc tiếp (`CALC_CTX_NEXT_SCAN`)**: Bấm `[A]` khi chọn bộ lọc `=` để mở bàn phím gõ giá trị lọc mới. Bấm `[✔]` hoặc `[Start]` sẽ tự động thực thi lọc Next Scan.
3. **Chỉnh sửa biến (`CALC_CTX_EDIT_FIELD`)**: Bấm `[A]` tại biến trong danh sách kết quả để mở bàn phím sửa giá trị và áp dụng trực tiếp vào RAM game qua IPC.

* **Màn hình số LCD**: Hiển thị tiêu đề ngữ cảnh, mô tả chế độ/tên biến và con số đang nhập to rõ.
* **Lưới phím 3x4 (12 phím)**:
  * Hàng 0: `[ ⌫ ]` (Xóa/Backspace) `[ 0 ]` `[ ✔ ]` (Xác nhận/Check)
  * Hàng 1: `[ 1 ]` `[ 2 ]` `[ 3 ]`
  * Hàng 2: `[ 4 ]` `[ 5 ]` `[ 6 ]`
  * Hàng 3: `[ 7 ]` `[ 8 ]` `[ 9 ]`

---

## 5. Bản đồ phím điều khiển (Key Mappings)

### 5.1. Khi ở màn hình Tìm mới (First Scan)
* **D-Pad Lên / Xuống**: Chuyển đổi giữa chế độ `= Giá trị cụ thể` và `✦ Quét mờ toàn bộ RAM`.
* **Phím A**:
  * Nếu là chế độ `=`: Mở Calculator Modal để gõ số và quét ngay khi bấm xác nhận.
  * Nếu là chế độ `✦ Quét mờ`: Chụp và lưu snapshot RAM ban đầu ngay.
* **Phím B**: Quay lại menu trước.

### 5.2. Khi duyệt danh sách kết quả (Candidate List)
* **D-Pad Lên / Xuống**: Di chuyển giữa các biến / nút chức năng trên header (`🔍 Lọc tiếp`, `🔄 Quét mới`).
* **D-Pad Trái / Phải** hoặc **L1 / R1**: Cuộn nhanh 7 dòng / 1 trang.
* **Phím A**: Mở giao diện Calculator Modal để chỉnh sửa số biến.
* **Phím B**: Quay lại menu trước.

### 5.3. Trong giao diện Calculator Modal
* **D-Pad Lên / Xuống / Trái / Phải**: Di chuyển chọn ô trên lưới phím 3x4.
* **Phím A**: Chọn ô đang highlight (gõ số `0-9`, xóa `⌫`, hoặc xác nhận `✔`).
* **Phím B**: Hủy bỏ (Cancel), đóng modal và giữ nguyên giá trị ban đầu.
* **Phím X**: Tăng nhanh giá trị hiện tại lên `+1`.
* **Phím Y**: Giảm nhanh giá trị hiện tại đi `-1`.
* **Phím L1 / R1**: Tăng / Giảm nhanh `100` đơn vị.
* **Phím Start**: Xác nhận nhanh (tương đương nút `✔`) và tự động thực thi quét/lọc/ghi.
