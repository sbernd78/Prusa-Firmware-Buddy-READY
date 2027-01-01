#include <inc/MarlinConfig.h>
#include "local_gcode_serial.hpp"

#include <algorithm>
#include <limits>

#if defined(PRUSA_LOCAL_GCODE_TCP)
extern int16_t serial_port_index;
#endif

LocalGcodeSerial LocalGcodeSerialPort;

int LocalGcodeSerial::available() {
    const size_t count = rx.count();
    if (count == 0 && rx_line_abort_marker_pending.load(std::memory_order_acquire)) {
        return 1;
    }
    return static_cast<int>(std::min(count, static_cast<size_t>(std::numeric_limits<int>::max())));
}

int LocalGcodeSerial::peek() {
    uint8_t value = 0;
    if (rx.peek(value)) {
        return value;
    }
    return rx_line_abort_marker_pending.load(std::memory_order_acquire) ? -2 : -1;
}

int LocalGcodeSerial::read() {
    uint8_t value = 0;
    if (!rx.pop(value)) {
        return rx_line_abort_marker_pending.exchange(false, std::memory_order_acq_rel) ? -2 : -1;
    }
    last_read_session.store(input_session.load(std::memory_order_acquire), std::memory_order_release);
    return value;
}

void LocalGcodeSerial::flush() {
    // TX is drained asynchronously by the TCP transport.
}

size_t LocalGcodeSerial::write(uint8_t value) {
#if defined(PRUSA_LOCAL_GCODE_TCP)
    const int16_t output_session = serial_port_index;
    const int16_t target_session = output_session == 0x7F ? active_session_id() : output_session;
    if (target_session <= 0 || target_session != active_session_id()) {
        return 1; // Output for USB or an expired TCP session is intentionally not copied here.
    }
#else
    const int16_t target_session = 0;
#endif
    if (tx.push(TransmittedByte { value, target_session })) {
        return 1;
    }
    tx_overflow.store(true, std::memory_order_release);
    return 0;
}

size_t LocalGcodeSerial::write(const uint8_t *data, size_t size) {
#if defined(PRUSA_LOCAL_GCODE_TCP)
    const int16_t output_session = serial_port_index;
    const int16_t target_session = output_session == 0x7F ? active_session_id() : output_session;
    if (target_session <= 0 || target_session != active_session_id()) {
        return size;
    }
#else
    const int16_t target_session = 0;
#endif
    size_t written = 0;
    while (written < size && tx.push(TransmittedByte { data[written], target_session })) {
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
    rx_line_abort_marker_pending.store(true, std::memory_order_release);
    return false;
}

void LocalGcodeSerial::discard_incomplete_line() {
    rx_line_abort_marker_pending.store(true, std::memory_order_release);
}

size_t LocalGcodeSerial::peek_transmit_bytes(uint8_t *destination, size_t capacity) {
    const int16_t current_session = active_session_id();
    if (current_session == 0) {
        discard_transmit_bytes();
        return 0;
    }

    TransmittedByte value {};
    while (tx.peek(value) && value.session_id != current_session) {
        tx.pop(value); // Discard output left behind by a closed TCP session.
    }

    size_t count = 0;
    while (count < capacity && tx.peek(value, count) && value.session_id == current_session) {
        destination[count] = value.value;
        ++count;
    }
    return count;
}

void LocalGcodeSerial::consume_transmit_bytes(size_t count) {
    TransmittedByte value {};
    while (count-- > 0 && tx.pop(value)) {
    }
}

void LocalGcodeSerial::discard_transmit_bytes() {
    TransmittedByte value {};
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

void LocalGcodeSerial::set_input_session_id(int16_t session_id) {
    input_session.store(session_id, std::memory_order_release);
}
