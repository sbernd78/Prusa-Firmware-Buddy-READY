#pragma once

#include <Arduino.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

/**
 * A bounded, non-blocking virtual Marlin serial port.
 *
 * The TCP transport preserves a line boundary between sessions. Marlin carries
 * the session identifier with each queued command so replies from an old
 * connection can never leak into a later terminal session.
 */
class LocalGcodeSerial final : public Stream {
public:
    using Print::write;

    static constexpr size_t buffer_size = 2048;

    int available() override;
    int peek() override;
    int read() override;
    void flush() override;
    void flushTX() { flush(); }

    size_t write(uint8_t value) override;
    size_t write(const uint8_t *data, size_t size) override;

    void begin(unsigned long) {}
    explicit operator bool() const { return active_session_id() != 0; }

    // Called by the TCP transport.
    bool receive_byte(uint8_t value);
    void discard_incomplete_line();
    size_t peek_transmit_bytes(uint8_t *destination, size_t capacity);
    void consume_transmit_bytes(size_t count);
    void discard_transmit_bytes();
    bool take_rx_overflow();
    bool take_tx_overflow();

    int16_t last_read_session_id() const;
    int16_t active_session_id() const;
    void set_active_session_id(int16_t session_id);
    void set_input_session_id(int16_t session_id);

private:
    struct TransmittedByte {
        uint8_t value;
        int16_t session_id;
    };

    template <typename T, size_t Size>
    class RingBuffer {
        static_assert((Size & (Size - 1)) == 0, "Ring buffer size must be a power of two");

    public:
        bool push(const T &value) {
            const uint32_t head_value = head.load(std::memory_order_relaxed);
            const uint32_t tail_value = tail.load(std::memory_order_acquire);
            if (head_value - tail_value >= Size) {
                return false;
            }
            data[head_value & (Size - 1)] = value;
            head.store(head_value + 1, std::memory_order_release);
            return true;
        }

        bool pop(T &value) {
            const uint32_t tail_value = tail.load(std::memory_order_relaxed);
            const uint32_t head_value = head.load(std::memory_order_acquire);
            if (tail_value == head_value) {
                return false;
            }
            value = data[tail_value & (Size - 1)];
            tail.store(tail_value + 1, std::memory_order_release);
            return true;
        }

        bool peek(T &value, size_t offset = 0) const {
            const uint32_t tail_value = tail.load(std::memory_order_relaxed);
            const uint32_t head_value = head.load(std::memory_order_acquire);
            if (offset >= head_value - tail_value) {
                return false;
            }
            value = data[(tail_value + offset) & (Size - 1)];
            return true;
        }

        size_t count() const {
            return head.load(std::memory_order_acquire) - tail.load(std::memory_order_acquire);
        }

    private:
        std::array<T, Size> data {};
        std::atomic<uint32_t> head { 0 };
        std::atomic<uint32_t> tail { 0 };
    };

    RingBuffer<uint8_t, buffer_size> rx;
    RingBuffer<TransmittedByte, buffer_size> tx;
    std::atomic<bool> rx_overflow { false };
    std::atomic<bool> rx_line_abort_marker_pending { false };
    std::atomic<bool> tx_overflow { false };
    std::atomic<int16_t> active_session { 0 };
    std::atomic<int16_t> input_session { 0 };
    std::atomic<int16_t> last_read_session { 0 };
};

extern LocalGcodeSerial LocalGcodeSerialPort;
