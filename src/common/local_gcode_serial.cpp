#include <inc/MarlinConfig.h>
#include "local_gcode_serial.hpp"

#include <algorithm>
#include <limits>

#if defined(PRUSA_LOCAL_GCODE_TCP)
extern int16_t serial_port_index;
#endif

LocalGcodeSerial LocalGcodeSerialPort;

int LocalGcodeSerial::available() {
    return static_cast<int>(std::min(rx.count(), static_cast<size_t>(std::numeric_limits<int>::max())));
}

int LocalGcodeSerial::peek() {
    ReceivedByte value {};
    return rx.peek(value) ? value.value : -1;
}

int LocalGcodeSerial::read() {
    ReceivedByte value {};
    if (!rx.pop(value)) {
        return -1;
    }
    last_read_session.store(value.session_id, std::memory_order_release);
    return value.value;
}

void LocalGcodeSerial::flush() {
    // TX is drained asynchronously by the TCP transport.
}

size_t LocalGcodeSerial::write(uint8_t value) {
#if defined(PRUSA_LOCAL_GCODE_TCP)
    const int16_t output_session = serial_port_index;
    if (output_session != 0x7F && (output_session == 0 || output_session != active_session_id())) {
        return 1; // Output for USB or an expired TCP session is intentionally not copied here.
    }
#endif
    if (tx.push(value)) {
        return 1;
    }
    tx_overflow.store(true, std::memory_order_release);
    return 0;
}

size_t LocalGcodeSerial::write(const uint8_t *data, size_t size) {
#if defined(PRUSA_LOCAL_GCODE_TCP)
    const int16_t output_session = serial_port_index;
    if (output_session != 0x7F && (output_session == 0 || output_session != active_session_id())) {
        return size;
    }
#endif
    size_t written = 0;
    while (written < size && tx.push(data[written])) {
        ++written;
    }
    if (written != size) {
        tx_overflow.store(true, std::memory_order_release);
    }
    return written;
}

bool LocalGcodeSerial::receive_byte(uint8_t value, int16_t session_id) {
    if (rx.push(ReceivedByte { value, session_id })) {
        return true;
    }
    rx_overflow.store(true, std::memory_order_release);
    return false;
}

size_t LocalGcodeSerial::peek_transmit_bytes(uint8_t *destination, size_t capacity) const {
    size_t count = 0;
    while (count < capacity && tx.peek(destination[count], count)) {
        ++count;
    }
    return count;
}

void LocalGcodeSerial::consume_transmit_bytes(size_t count) {
    uint8_t value = 0;
    while (count-- > 0 && tx.pop(value)) {
    }
}

void LocalGcodeSerial::discard_transmit_bytes() {
    uint8_t value = 0;
    while (tx.pop(value)) {
    }
}

bool LocalGcodeSerial::take_rx_overflow() {
    return rx_overflow.exchange(false, std::memory_order_acq_rel);
}

bool LocalGcodeSerial::take_tx_overflow() {
    return tx_overflow.exchange(false, std::memory_order_acq_rel);
}

int16_t LocalGcodeSerial::last_read_session_id() const {
    return last_read_session.load(std::memory_order_acquire);
}

int16_t LocalGcodeSerial::active_session_id() const {
    return active_session.load(std::memory_order_acquire);
}

void LocalGcodeSerial::set_active_session_id(int16_t session_id) {
    active_session.store(session_id, std::memory_order_release);
}
