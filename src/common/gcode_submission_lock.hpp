#pragma once

#include <atomic>

namespace buddy::gcode {

/// Serializes submission of complete G-code command sequences from independent
/// ingress paths (Prusa Connect and the local HTTP API).
///
/// The lock protects submission order only. Once a sequence's cork has been
/// queued, later sequences may be submitted safely behind it.
class SubmissionLock {
private:
    inline static std::atomic_flag active = ATOMIC_FLAG_INIT;
    bool owns = false;

public:
    SubmissionLock() = default;
    SubmissionLock(const SubmissionLock &) = delete;
    SubmissionLock &operator=(const SubmissionLock &) = delete;

    SubmissionLock(SubmissionLock &&other) noexcept
        : owns(other.owns) {
        other.owns = false;
    }

    SubmissionLock &operator=(SubmissionLock &&other) noexcept {
        if (this != &other) {
            release();
            owns = other.owns;
            other.owns = false;
        }
        return *this;
    }

    ~SubmissionLock() {
        release();
    }

    bool try_acquire() {
        if (owns) {
            return true;
        }
        if (!active.test_and_set(std::memory_order_acquire)) {
            owns = true;
            return true;
        }
        return false;
    }

    void release() {
        if (owns) {
            owns = false;
            active.clear(std::memory_order_release);
        }
    }

    bool owns_lock() const {
        return owns;
    }
};

} // namespace buddy::gcode
