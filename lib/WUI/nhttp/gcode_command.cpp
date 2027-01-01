#include "gcode_command.h"
#include "handler.h"

#include <common/gcode_submission_lock.hpp>
#include <marlin_client.hpp>

#include <algorithm>
#include <cctype>
#include <cstring>

namespace nhttp::printer {

using namespace handler;
using http::Status;
using marlin_client::GcodeTryResult;
using std::nullopt;
using std::string_view;

GcodeCommand::GcodeCommand(size_t content_length, bool can_keep_alive, bool json_errors)
    : content_length(content_length)
    , can_keep_alive(can_keep_alive)
    , json_errors(json_errors) {
}

void GcodeCommand::step(string_view input, bool terminated_by_client, uint8_t *, size_t, Step &out) {
    if (content_length == 0 || content_length >= buffer.size()) {
        out = Step { 0, 0, StatusPage(Status::PayloadTooLarge, StatusPage::CloseHandling::ErrorClose, json_errors, nullopt, "G-code command is empty or too long") };
        return;
    }

    const size_t rest = content_length - buffer_used;
    const size_t to_read = std::min(input.size(), rest);
    memcpy(buffer.data() + buffer_used, input.data(), to_read);
    buffer_used += to_read;

    if (content_length > buffer_used) {
        if (terminated_by_client) {
            out = Step { to_read, 0, StatusPage(Status::BadRequest, StatusPage::CloseHandling::ErrorClose, json_errors, nullopt, "Truncated G-code command") };
        } else {
            out = Step { to_read, 0, Continue() };
        }
        return;
    }

    buffer[buffer_used] = '\0';
    out = Step { to_read, 0, process() };
}

StatusPage GcodeCommand::process() {
    const auto close_handling = can_keep_alive ? StatusPage::CloseHandling::KeepAlive : StatusPage::CloseHandling::Close;
    auto error = [&](Status status, const char *message) {
        return StatusPage(status, close_handling, json_errors, nullopt, message);
    };

    // Embedded NUL bytes would otherwise make the C-string submission
    // silently ignore the remainder of the HTTP body.
    if (std::memchr(buffer.data(), '\\0', buffer_used) != nullptr) {
        return error(Status::BadRequest, "G-code command contains a NUL byte");
    }

    // Accept one command only. This keeps the HTTP operation atomic with
    // respect to a multi-line command sequence arriving from Prusa Connect.
    char *command = buffer.data();
    while (*command != '\0' && std::isspace(static_cast<unsigned char>(*command))) {
        ++command;
    }

    char *end = command + strlen(command);
    while (end > command && std::isspace(static_cast<unsigned char>(end[-1]))) {
        *--end = '\0';
    }

    if (command == end) {
        return error(Status::BadRequest, "Empty G-code command");
    }

    if (std::memchr(command, '\r', static_cast<size_t>(end - command)) != nullptr
        || std::memchr(command, '\n', static_cast<size_t>(end - command)) != nullptr) {
        return error(Status::BadRequest, "Only one G-code line is accepted per request");
    }

    buddy::gcode::SubmissionLock submission_lock;
    if (!submission_lock.try_acquire()) {
        return error(Status::Conflict, "Another G-code sequence is currently being submitted");
    }

    switch (marlin_client::gcode_try(command)) {
    case GcodeTryResult::Submitted:
        // 204 means accepted into Marlin's command queue, not that execution
        // has already completed.
        return StatusPage(Status::NoContent, close_handling, json_errors);
    case GcodeTryResult::QueueFull:
        return error(Status::TooManyRequests, "Marlin command queue is full; retry the request");
    case GcodeTryResult::GcodeTooLong:
        return error(Status::PayloadTooLarge, "G-code command exceeds the firmware request buffer");
    }

    return error(Status::InternalServerError, "Unexpected G-code submission result");
}

} // namespace nhttp::printer
