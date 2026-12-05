#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

// Double-buffered POSIX Shared Memory framebuffer for zero-copy Java -> C++ transfer.
// Layout:
//   Slot 0: [0 .. SHM_SLOT_BYTES - 1]
//   Slot 1: [SHM_SLOT_BYTES .. SHM_TOTAL_BYTES - 1]
// Each slot holds raw little-endian 32-bit ARGB8888 pixels (int[] from Java BufferedImage).
class ShmFramebuffer {
public:
    static constexpr size_t SHM_SLOT_BYTES  = 2 * 1024 * 1024; // 2 MB per slot (up to ~724x724 ARGB8888)
    static constexpr size_t SHM_NUM_SLOTS   = 2;
    static constexpr size_t SHM_TOTAL_BYTES = SHM_SLOT_BYTES * SHM_NUM_SLOTS; // 4 MB total

    ShmFramebuffer() = default;
    ~ShmFramebuffer() { destroy(); }

    ShmFramebuffer(const ShmFramebuffer&) = delete;
    ShmFramebuffer& operator=(const ShmFramebuffer&) = delete;

    bool create(const char* prefix = "freej2me_fb") {
        destroy();

        char name_buf[128];
        std::snprintf(name_buf, sizeof(name_buf), "/dev/shm/%s_%d", prefix, (int)getpid());
        path_ = name_buf;

        fd_ = ::open(path_.c_str(), O_CREAT | O_RDWR | O_TRUNC, 0600);
        if (fd_ < 0) {
            // Fallback to /tmp if /dev/shm is unavailable
            std::snprintf(name_buf, sizeof(name_buf), "/tmp/%s_%d", prefix, (int)getpid());
            path_ = name_buf;
            fd_ = ::open(path_.c_str(), O_CREAT | O_RDWR | O_TRUNC, 0600);
            if (fd_ < 0) {
                path_.clear();
                return false;
            }
        }

        if (::ftruncate(fd_, (off_t)SHM_TOTAL_BYTES) != 0) {
            destroy();
            return false;
        }

        void* ptr = ::mmap(nullptr, SHM_TOTAL_BYTES, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
        if (ptr == MAP_FAILED) {
            destroy();
            return false;
        }

        data_ = static_cast<uint8_t*>(ptr);
        std::memset(data_, 0, SHM_TOTAL_BYTES);
        return true;
    }

    void destroy() {
        if (data_ != nullptr) {
            ::munmap(data_, SHM_TOTAL_BYTES);
            data_ = nullptr;
        }
        if (fd_ >= 0) {
            ::close(fd_);
            fd_ = -1;
        }
        if (!path_.empty()) {
            ::unlink(path_.c_str());
            path_.clear();
        }
    }

    bool valid() const { return data_ != nullptr; }
    const std::string& path() const { return path_; }

    const uint8_t* slot_ptr(int slot) const {
        if (!data_) return nullptr;
        size_t idx = (slot & 1);
        return data_ + idx * SHM_SLOT_BYTES;
    }

private:
    int fd_ = -1;
    uint8_t* data_ = nullptr;
    std::string path_;
};
