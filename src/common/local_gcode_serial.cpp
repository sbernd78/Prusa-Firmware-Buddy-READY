#include "local_gcode_serial.hpp"

#include <algorithm>
#include <limits>

LocalGcodeSerial LocalGcodeSerialPort;

int LocalGcodeSerial::available() {
    return static_cast<int>(std::min(rx.count(), static_cast<size_t>(std::numeric_limits<int>::max())));
}

int LocalGcodeSerial::peek() {
    uint8_t value = 0;
    return rx.peek(value) ? value : -1;
}

int LocalGcodeSerial::read() {
    uint8_t value = 0;
    return rx.pop(value) ? value : -1;
}

void LocalGcodeSerial::flush() {
    // TX is drained asynchronously by the TCP transport.
}

size_t LocalGcodeSerial::write(uint8_t value) {
    if (tx.push(value)) {
        return 1;
    }
    tx_overflow.store(true, std::memory_order_release);
    return 0;
}

size_t LocalGcodeSerial::write(const uint8_t *data, size_t size) {
    size_t written = 0;
    while (written < size && tx.push(data[written])) {
        ++written;
    }
    if (written != size) {
        tx_overflow.store(true, std::memory_order_release);
    }
    return written;
}

bool LocalGcodeSerial::receive_byte(uint8_t value) {
    if (rx.push(value)) {
        return true;
    }
    rx_overflow.store(true, std::memory_order_release);
    return false;
}

size_t LocalGcodeSerial::transmit_bytes(uint8_t *destination, size_t capacity) {
    size_t count = 0;
    while (count < capacity && tx.pop(destination[count])) {
        ++count;
    }
    return count;
}

bool LocalGcodeSerial::take_rx_overflow() {
    return rx_overflow.exchange(false, std::memory_order_acq_rel);
}

bool LocalGcodeSerial::take_tx_overflow() {
    return tx_overflow.exchange(false, std::memory_order_acq_rel);
}

void LocalGcodeSerial::reset() {
    rx.clear();
    tx.clear();
    rx_overflow.store(false, std::memory_order_release);
    tx_overflow.store(false, std::memory_order_release);
}
