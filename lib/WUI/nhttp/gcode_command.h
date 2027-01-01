#pragma once

#include "status_page.h"

#include <array>
#include <cstddef>

#include <config.h>

namespace nhttp::printer {

/// Handles one authenticated, single-line G-code command submitted over HTTP.
class GcodeCommand {
private:
    std::array<char, MARLIN_MAX_REQUEST> buffer {};
    size_t buffer_used = 0;
    size_t content_length;
    bool can_keep_alive;
    bool json_errors;

    handler::StatusPage process();

public:
    GcodeCommand(size_t content_length, bool can_keep_alive, bool json_errors);
    bool want_read() const { return true; }
    bool want_write() const { return false; }
    void step(std::string_view input, bool terminated_by_client, uint8_t *buffer, size_t buffer_size, handler::Step &out);
};

} // namespace nhttp::printer
