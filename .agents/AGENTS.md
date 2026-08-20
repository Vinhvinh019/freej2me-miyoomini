# Project Rules

## Build Guidelines
- Khi chỉ chỉnh sửa/cập nhật các file C++ (`cpp/sdl2/`), KHÔNG chạy lệnh `ant` (build Java). Chỉ cần chạy lệnh biên dịch C++ qua WSL.
- Khi cần build Java, chạy lệnh `ant` trực tiếp trên hệ điều hành (PowerShell/CMD), KHÔNG chạy qua WSL.

## Feature Implementation Guidelines
- Khi thêm một tính năng mới, hãy phán đoán xem nên làm chức năng toàn cục (`freej2me`) hay chạy độc lập theo từng game (`phone`). Nếu phân vân hoặc không chắc chắn, hãy hỏi lại người dùng trước khi triển khai.

## Code Modification & Bug Fixing Guidelines
- **Kiểm tra kiến trúc trước khi sửa**: Khi có yêu cầu sửa chữa/khắc phục lỗi, hãy kiểm tra file mô tả kiến trúc chức năng liên quan (ví dụ trong `.agents/architecture/`). Nếu chưa có, hãy phân tích kỹ luồng hoạt động/kiến trúc chức năng đó và lưu lại file tài liệu kiến trúc trước.
- **Xử lý theo kiến trúc & Tinh gọn mã nguồn**: Dựa vào kiến trúc đã xác định để xử lý lỗi tận gốc. Ưu tiên **tinh gọn mã nguồn** (cập nhật, chuẩn hóa và tái cấu trúc mã cũ) thay vì viết thêm nhiều mã điều kiện chắp vá để bọc lỗi.
- **Đánh giá hiệu năng**: Khi sửa chữa hoặc bổ sung tính năng, hãy phán đoán trước xem cách làm đó có ảnh hưởng tới hiệu năng không. Nếu ảnh hưởng không đáng kể, hãy thực hiện. Nếu ảnh hưởng nhiều tới hiệu năng, hãy hỏi lại người dùng để cùng quyết định phương án tối ưu.

## Performance Monitoring
- Cài đặt các công cụ theo dõi hiệu năng để phát hiện sớm và xử lý các điểm nghẽn (bottlenecks).
- Sử dụng các công cụ profiling để phân tích nguyên nhân gây chậm, lag hoặc lỗi hiển thị.
- Ưu tiên tối ưu hóa code, đặc biệt là các phần xử lý đồ họa và luồng dữ liệu giữa Java và C++.
