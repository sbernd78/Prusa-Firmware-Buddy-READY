#include "local_gcode_tcp.hpp"

#include <common/local_gcode_serial.hpp>

#include <lwip/tcp.h>
#include <lwip/tcpip.h>

#include <algorithm>
#include <array>
#include <cstdint>

namespace {

constexpr uint16_t local_gcode_tcp_port = 9100;
constexpr size_t tx_chunk_size = 256;

class LocalGcodeTcpServer {
    tcp_pcb *listener = nullptr;
    tcp_pcb *connection = nullptr;
    int16_t session_id = 0;
    int16_t boundary_session_id = 0;
    bool boundary_pending = false;
    bool boundary_poisoned = false;
    uint16_t next_session_id = 0;

    int16_t allocate_session_id() {
        do {
            if (next_session_id >= 32767) {
                next_session_id = 0;
            }
            ++next_session_id;
            if (next_session_id == 0x7F) {
                ++next_session_id;
            }
        } while (next_session_id == 0);
        return static_cast<int16_t>(next_session_id);
    }

    void begin_session(tcp_pcb *pcb) {
        connection = pcb;
        session_id = allocate_session_id();
        LocalGcodeSerialPort.discard_transmit_bytes();
        LocalGcodeSerialPort.set_active_session_id(session_id);

        tcp_arg(pcb, this);
        tcp_recv(pcb, received);
        tcp_sent(pcb, sent);
        tcp_err(pcb, connection_error);
        tcp_poll(pcb, polled, 1);
        tcp_nagle_disable(pcb);
    }

    void end_session() {
        if (session_id != 0) {
            // Keep a line boundary between sessions, even if RX was full when
            // the peer disconnected. On overflow, comment out the partial line.
            const bool input_overflow = LocalGcodeSerialPort.take_rx_overflow();
            const bool terminated = !input_overflow && LocalGcodeSerialPort.receive_byte('\n', session_id);
            if (!terminated) {
                boundary_pending = true;
                boundary_poisoned = true;
                boundary_session_id = session_id;
            }
            LocalGcodeSerialPort.set_active_session_id(0);
            LocalGcodeSerialPort.discard_transmit_bytes();
            LocalGcodeSerialPort.take_tx_overflow();
            session_id = 0;
        }
    }

    void abort_connection(tcp_pcb *pcb) {
        if (connection == pcb) {
            connection = nullptr;
        }
        end_session();
        tcp_abort(pcb);
    }

    bool transmit_pending(tcp_pcb *pcb) {
        if (pcb == nullptr || pcb != connection) {
            return true;
        }

        if (LocalGcodeSerialPort.take_tx_overflow()) {
            abort_connection(pcb);
            return false;
        }

        std::array<uint8_t, tx_chunk_size> buffer {};
        while (tcp_sndbuf(pcb) > 0) {
            const size_t capacity = std::min<size_t>(buffer.size(), tcp_sndbuf(pcb));
            const size_t count = LocalGcodeSerialPort.peek_transmit_bytes(buffer.data(), capacity);
            if (count == 0) {
                break;
            }

            const err_t result = tcp_write(pcb, buffer.data(), static_cast<uint16_t>(count), TCP_WRITE_FLAG_COPY);
            if (result == ERR_MEM) {
                break;
            }
            if (result != ERR_OK) {
                abort_connection(pcb);
                return false;
            }

            LocalGcodeSerialPort.consume_transmit_bytes(count);
        }

        tcp_output(pcb);
        return true;
    }

    static err_t accept(void *arg, tcp_pcb *pcb, err_t error) {
        auto *self = static_cast<LocalGcodeTcpServer *>(arg);
        if (error != ERR_OK || pcb == nullptr) {
            return ERR_VAL;
        }
        if (self->connection != nullptr || self->boundary_pending) {
            tcp_abort(pcb);
            return ERR_ABRT;
        }

        self->begin_session(pcb);
        return ERR_OK;
    }

    static err_t received(void *arg, tcp_pcb *pcb, pbuf *packet, err_t error) {
        auto *self = static_cast<LocalGcodeTcpServer *>(arg);
        if (error != ERR_OK) {
            if (packet != nullptr) {
                pbuf_free(packet);
            }
            self->abort_connection(pcb);
            return ERR_ABRT;
        }

        if (packet == nullptr) {
            // The peer performed an orderly shutdown.
            if (self->connection == pcb) {
                self->connection = nullptr;
            }
            self->end_session();
            tcp_arg(pcb, nullptr);
            tcp_recv(pcb, nullptr);
            tcp_sent(pcb, nullptr);
            tcp_err(pcb, nullptr);
            tcp_poll(pcb, nullptr, 0);
            if (tcp_close(pcb) != ERR_OK) {
                tcp_abort(pcb);
                return ERR_ABRT;
            }
            return ERR_OK;
        }

        const int16_t received_session = self->session_id;
        bool overflow = false;
        for (pbuf *part = packet; part != nullptr && !overflow; part = part->next) {
            const auto *bytes = static_cast<const uint8_t *>(part->payload);
            for (uint16_t i = 0; i < part->len; ++i) {
                if (!LocalGcodeSerialPort.receive_byte(bytes[i], received_session)) {
                    overflow = true;
                    break;
                }
            }
        }

        const uint16_t received_length = packet->tot_len;
        pbuf_free(packet);

        if (overflow) {
            self->abort_connection(pcb);
            return ERR_ABRT;
        }

        tcp_recved(pcb, received_length);
        return self->transmit_pending(pcb) ? ERR_OK : ERR_ABRT;
    }

    static err_t sent(void *arg, tcp_pcb *pcb, uint16_t) {
        return static_cast<LocalGcodeTcpServer *>(arg)->transmit_pending(pcb) ? ERR_OK : ERR_ABRT;
    }

    static err_t polled(void *arg, tcp_pcb *pcb) {
        return static_cast<LocalGcodeTcpServer *>(arg)->transmit_pending(pcb) ? ERR_OK : ERR_ABRT;
    }

    static void connection_error(void *arg, err_t) {
        auto *self = static_cast<LocalGcodeTcpServer *>(arg);
        self->connection = nullptr; // lwIP has already freed the PCB.
        self->end_session();
    }

public:
    bool start() {
        if (listener != nullptr) {
            return true;
        }

        tcp_pcb *pcb = tcp_new();
        if (pcb == nullptr) {
            return false;
        }

        if (tcp_bind(pcb, IP_ADDR_ANY, local_gcode_tcp_port) != ERR_OK) {
            tcp_abort(pcb);
            return false;
        }

        listener = tcp_listen(pcb);
        if (listener == nullptr) {
            tcp_abort(pcb);
            return false;
        }

        tcp_arg(listener, this);
        tcp_accept(listener, accept);
        return true;
    }

    void stop() {
        if (connection != nullptr) {
            tcp_pcb *pcb = connection;
            connection = nullptr;
            end_session();
            tcp_abort(pcb);
        }

        if (listener != nullptr) {
            tcp_pcb *pcb = listener;
            listener = nullptr;
            tcp_arg(pcb, nullptr);
            if (tcp_close(pcb) != ERR_OK) {
                tcp_abort(pcb);
            }
        }
    }

    void poll() {
        if (connection == nullptr && boundary_pending && LocalGcodeSerialPort.available() <= static_cast<int>(LocalGcodeSerial::buffer_size - 2)) {
            bool complete = true;
            if (boundary_poisoned) {
                complete = LocalGcodeSerialPort.receive_byte(';', boundary_session_id);
            }
            if (complete) {
                complete = LocalGcodeSerialPort.receive_byte('\n', boundary_session_id);
            }
            if (complete) {
                boundary_pending = false;
                boundary_poisoned = false;
                boundary_session_id = 0;
                LocalGcodeSerialPort.take_rx_overflow();
            }
        }
        (void)transmit_pending(connection);
    }
};

LocalGcodeTcpServer server;

} // namespace

bool local_gcode_tcp_start() {
    LOCK_TCPIP_CORE();
    const bool started = server.start();
    UNLOCK_TCPIP_CORE();
    return started;
}

void local_gcode_tcp_stop() {
    LOCK_TCPIP_CORE();
    server.stop();
    UNLOCK_TCPIP_CORE();
}

void local_gcode_tcp_poll() {
    LOCK_TCPIP_CORE();
    server.poll();
    UNLOCK_TCPIP_CORE();
}
