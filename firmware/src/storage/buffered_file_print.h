#pragma once

#include <Arduino.h>
#include <FS.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

/**
 * Buffers byte-by-byte Print writes (e.g. ArduinoJson serializeJson) into
 * block writes so LittleFS does not pay per-byte VFS and SPI-flash overhead.
 */
template <size_t Capacity = 1024>
class BufferedFilePrint final : public Print {
public:
    explicit BufferedFilePrint(File& file) : file_(file) {}

    size_t write(uint8_t b) override {
        return write(&b, 1);
    }

    size_t write(const uint8_t* data, size_t size) override {
        if (!data || size == 0) {
            return 0;
        }
        attempted_ += size;
        if (writeFailed_) {
            return 0;
        }

        size_t offset = 0;
        while (offset < size) {
            const size_t space = Capacity - len_;
            const size_t chunk = std::min(space, size - offset);
            std::memcpy(buf_ + len_, data + offset, chunk);
            len_ += chunk;
            offset += chunk;
            if (len_ == Capacity && !flushBuffer()) {
                return 0;
            }
        }
        return size;
    }

    bool flushBuffer() {
        if (writeFailed_) {
            return false;
        }
        if (len_ > 0) {
            const size_t written = file_.write(buf_, len_);
            flushed_ += written;
            if (written != len_ || file_.getWriteError() != 0) {
                writeFailed_ = true;
                len_ = 0;
                return false;
            }
            len_ = 0;
        }
        return true;
    }

    bool ok() const {
        return !writeFailed_ && len_ == 0 && flushed_ == attempted_ && attempted_ > 0;
    }

    size_t bytesAttempted() const { return attempted_; }
    size_t bytesFlushed() const { return flushed_; }

private:
    File& file_;
    uint8_t buf_[Capacity]{};
    size_t len_ = 0;
    size_t attempted_ = 0;
    size_t flushed_ = 0;
    bool writeFailed_ = false;
};
