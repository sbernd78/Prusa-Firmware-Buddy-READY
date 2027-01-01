#pragma once

#include <Arduino.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

/**
 * A bounded, non-blocking virtual Marlin serial port.
 *
 * The TCP transport is the sole producer of RX data and the Marlin G-code
 * loop is its consumer. In the opposite direction Marlin is the sole TX
 * producer and the TCP transport is the consumer.
 *
 * No network calls are made from Marlin's serial write path. A full buffer
 * drops the affected byte and records an overflow for the transport to
 * handle; printer motion/heater tasks must never wait for a network peer.
 */
class LocalGcodeSerial final : public Stream {
public:
    static constexpr size_t buffer_size = 2048;

    int available() override;
    int peek() override;
    int read() override;
    void flush() override;
    void flushTX() { flush(); }

    size_t write(uint8_t value) override;
    size_t write(const uint8_t *data, size_t size) override;

    void begin(unsigned long) {}
    explicit operator bool() const { return true; }

    // Called by the TCP transport.
    bool receive_byte(uint8_t value);
    size_t transmit_bytes(uint8_t *destination, size_t capacity);
    bool take_rx_overflow();
    bool take_tx_overflow();
    void reset();

private:
    template <size_t Size>
    class RingBuffer {
        static_assert((Size & (Size - 1)) == 0, "Ring buffer size must be a power of two");

    public:
        bool push(uint8_t value) {
            const uint32_t head_value = head.load(std::memory_order_relaxed);
            const uint32_t tail_value = tail.load(std::memory_order_acquire);
            if (head_value - tail_value >= Size) {
                return false;
            }
            data[head_value & (Size - 1)] = value;
            head.store(head_value + 1, std::memory_order_release);
            return true;
        }

        bool pop(uint8_t &value) {
            const uint32_t tail_value = tail.load(std::memory_order_relaxed);
            const uint32_t head_value = head.load(std::memory_order_acquire);
            if (tail_value == head_value) {
                return false;
            }
            value = data[tail_value & (Size - 1)];
            tail.store(tail_value + 1, std::memory_order_release);
            return true;
        }

        bool peek(uint8_t &value) const {
            const uint32_t tail_value = tail.load(std::memory_order_relaxed);
            const uint32_t head_value = head.load(std::memory_order_acquire);
            if (tail_value == head_value) {
                return false;
            }
            value = data[tail_value & (Size - 1)];
            return true;
        }

        size_t count() const {
            return head.load(std::memory_order_acquire) - tail.load(std::memory_order_acquire);
        }

        void clear() {
            tail.store(0, std::memory_order_relaxed);
            head.store(0, std::memory_order_relaxed);
        }

    private:
        std::array<uint8_t, Size> data {};
        std::atomic<uint32_t> head { 0 };
        std::atomic<uint32_t> tail { 0 };
    };

    RingBuffer<buffer_size> rx;
    RingBuffer<buffer_size> tx;
    std::atomic<bool> rx_overflow { false };
    std::atomic<bool> tx_overflow { false };
};

extern LocalGcodeSerial LocalGcodeSerialPort;
