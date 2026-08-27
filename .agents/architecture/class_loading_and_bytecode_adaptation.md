# Kiến Trúc Nạp Lớp & Chuyển Đổi Bytecode (Class Loading & Bytecode Adaptation)

## 1. Tổng quan
Hệ thống nạp lớp của FreeJ2ME chịu trách nhiệm đọc các file `.class` từ file JAR game MIDP/CLDC, thực hiện chuyển đổi bytecode (instrumentation/adaptation) bằng thư viện ASM, và nạp các lớp vào JVM Runtime (`defineClass`).

## 2. Luồng hoạt động (Workflow)

```
[MIDlet JAR]
    │
    ▼
[MIDletLoader.loadClass(name)]
    │
    ├── System / Platform Classes (java.*, javax.*, com.nokia.*, ...)
    │     └── Delegate to standard ClassLoader
    │
    └── Game Classes (*.class)
          │
          ▼
    [MIDletLoader.getMIDletResourceAsByteArray()]
          │
          ▼
    [MyProducer.instrument(byte[])]
          │
          ├── [ClassReader(classData)]
          │     - Parse class bytecode
          │     - Flags: SKIP_DEBUG | SKIP_FRAMES
          │       (Bỏ qua StackMap/StackMapTable cũ của CLDC preverifier để tránh lỗi index/format do mod/obfuscation)
          │
          ├── [MyClassVisitor & MyMethodVisitor]
          │     - Ánh xạ Timer sang custom Timer
          │     - Chuyển hướng System.currentTimeMillis, nanoTime, gc sang Mobile.*
          │     - Chuyển hướng Thread.sleep, yield, start sang Mobile.*
          │     - Xử lý String encoding, Math, Sound, etc.
          │
          └── [ClassWriter(COMPUTE_MAXS)]
                - Sinh lại bytecode đã được tinh chỉnh cho Java SE JVM
          │
          ▼
    [MIDletLoader.defineClass(name, code, 0, code.length)]
          │
          ▼
    [Class<?> in JVM]
```

## 3. Các thành phần chính

- **`MIDletLoader`**: ClassLoader tùy biến của FreeJ2ME. Quản lý việc đọc tài nguyên từ JAR, cache class và xử lý các ngoại lệ khi nạp lớp.
- **`MyProducer`**: Lớp tiện ích gọi ASM để biến đổi bytecode đầu vào.
- **`MyClassVisitor` & `MyMethodVisitor`**: Các bộ duyệt AST bytecode để can thiệp vào các phương thức, thuộc tính đặc thù của J2ME sang triển khai của FreeJ2ME.
- **`org.objectweb.asm.*`**: Thư viện thao tác bytecode tích hợp sẵn trong mã nguồn.

## 4. Xử lý sự cố thường gặp
- **`NoClassDefFoundError` do `Error Adapting Class`**:
  - Nguyên nhân: File class trong JAR (đặc biệt là game Việt hóa, mod, crack hoặc bị obfuscate lỗi) chứa bảng `StackMap` / `StackMapTable` có offset hoặc frame bị lỗi (vượt quá chiều dài bytecode). Khi `ClassReader` đọc mà không có cờ `SKIP_FRAMES`, ASM ném ngoại lệ (`ArrayIndexOutOfBoundsException`), dẫn đến `defineClass` bị bỏ qua và trả về `null`.
  - Giải pháp: Sử dụng cờ `ClassReader.SKIP_DEBUG | ClassReader.SKIP_FRAMES` trong `MyProducer.instrument`. Bytecode sau đó được `ClassWriter` tự động tính toán lại mà không phụ thuộc vào `StackMap` cũ của J2ME.
