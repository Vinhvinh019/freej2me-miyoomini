# Architecture: Audio & Playback System (SDL2_mixer & JNI)

## 1. Tổng quan (Overview)
Hệ thống âm thanh trong `freej2me-miyoomini` xử lý phát các định dạng đa phương tiện chuẩn J2ME (MIDI cho nhạc nền BGM, WAV/MP3 cho hiệu ứng âm thanh SFX) thông qua thư viện native `libaudio.so` (SDL2 & SDL2_mixer) kết nối với tầng Java qua JNI.

## 2. Kiến trúc các thành phần (Components Architecture)

```
+-------------------------------------------------------------+
|                     J2ME Game (MIDlet)                      |
|           Manager.createPlayer(...) / Player.start()        |
+-------------------------------------------------------------+
                              |
                              v
+-------------------------------------------------------------+
|                 PlatformPlayer (Java Wrapper)               |
|  - sdlPlayer (MIDI / BGM)       - sdlWavPlayer (SFX / WAV)  |
|  - Controls (Volume, MIDI...)   - ThreadPool / Event Queue  |
+-------------------------------------------------------------+
                              |
                              v JNI (Native Calls)
+-------------------------------------------------------------+
|               SdlMixerManager & sdl_mixer_jni               |
|  - Mix_OpenAudio, Mix_LoadMUS, Mix_LoadWAV                  |
|  - Mix_PlayMusic, Mix_PlayChannel                           |
+-------------------------------------------------------------+
                              |
                              v
+-------------------------------------------------------------+
|                  SDL2_mixer & SDL Audio Engine              |
|  - Background Audio Thread / Mixer Callback                 |
+-------------------------------------------------------------+
```

### Chi tiết các lớp và tệp nguồn:
1. **`javax.microedition.media.Manager`**:
   - Điểm vào chuẩn của J2ME Media API (MMAPI).
   - Gọi `createPlayer(InputStream, type)` để khởi tạo `PlatformPlayer`.
2. **`org.recompile.mobile.PlatformPlayer`**:
   - Triển khai interface `javax.microedition.media.Player`.
   - `sdlPlayer`: Phụ trách nhạc nền MIDI (dùng `Mix_Music`).
   - `sdlWavPlayer`: Phụ trách hiệu ứng âm thanh WAV/SFX (dùng `Mix_Chunk`).
   - Quản lý trạng thái (`state`: `UNREALIZED`, `REALIZED`, `PREFETCHED`, `STARTED`, `CLOSED`).
   - Quản lý `PlayerListener` và gửi các sự kiện `STARTED`, `STOPPED`, `END_OF_MEDIA`, `CLOSED`.
3. **`org.recompile.mobile.SdlMixerManager`**:
   - Cầu nối JNI Java với các hàm native `sdlMixer*`.
4. **`cpp/native/sdlmixer/sdl_mixer_jni.cpp`**:
   - Mã nguồn native C++ tương tác với `SDL2` và `SDL2_mixer`.
   - Quản lý `Mix_Music`, `Mix_Chunk`, `Mix_HookMusicFinished`.

## 3. Quy ước và Luồng hoạt động (Conventions & Workflow)

### 3.1. Số lần lặp (Loop Count Specification)
- **J2ME MMAPI**:
  - Mặc định: `count = 1` (phát 1 lần duy nhất).
  - Lặp vô hạn: `count = -1`.
  - Lặp N lần: `count = N` (với $N \ge 1$).
- **SDL2_mixer Native Mapping**:
  - `Mix_PlayMusic(music, loops)`:
    - `loops = 1`: Phát 1 lần.
    - `loops = -1`: Lặp vô tận.
    - `loops = N`: Phát N lần.
    - `loops = 0`: Không phát / kết thúc ngay.
  - `Mix_PlayChannel(channel, chunk, loops)`:
    - `loops = 0`: Phát 1 lần (0 lần lặp lại).
    - `loops = -1`: Lặp vô tận.
    - `loops = N`: Lặp N lần sau lần phát đầu (tổng $N + 1$ lần).

### 3.2. Xử lý sự kiện kết thúc phát (End-of-Media Callback) và Chống Deadlock
- **Cảnh báo từ SDL_mixer**: `Mix_HookMusicFinished` được gọi từ luồng audio mixer của SDL trong khi đang giữ Audio Lock. Tuyệt đối KHÔNG được gọi các hàm SDL_mixer (`Mix_PlayMusic`, `Mix_HaltMusic`...) hoặc thực thi mã Java đồng bộ chặn luồng từ callback này vì sẽ gây **Deadlock toàn cục**.
- **Giải pháp**:
  - Tầng Native gọi hàm callback `onPlaybackComplete()` lên Java.
  - Tầng Java sử dụng `ExecutorService` (async dispatch) để chuyển việc gọi `notifyListeners(PlayerListener.END_OF_MEDIA, ...)` sang luồng xử lý riêng biệt (Audio Event Thread). Nhờ đó, nếu MIDlet gọi lại `player.start()` hoặc `player.stop()` trong listener, luồng audio của SDL không bao giờ bị khóa hoặc xung đột.

## 4. Quản lý vòng đời và Bộ nhớ (Lifecycle & Resource Management)
- Khi `PlatformPlayer.close()` được gọi:
  - Phải dừng phát (`stop()`).
  - Phải giải phóng tài nguyên native (`deallocate()`, gọi `Mix_FreeMusic` / `Mix_FreeChunk` và xóa `GlobalRef` trong JNI context map).
- `ownerPlatform.players`: Sử dụng cấu trúc luồng an toàn (như `CopyOnWriteArrayList`) để tránh lỗi `ConcurrentModificationException` khi dừng/phục hồi âm thanh lúc chuyển đổi ứng dụng hoặc mở menu hệ thống.
