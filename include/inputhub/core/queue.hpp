#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace inputhub {
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable: 4324) // Intentional cache-line padding in the queue.
#endif
// Exactly one producer and one consumer. Storage is allocated with its owner.
template<class T, std::size_t Capacity>
class SpscQueue {
    static_assert(Capacity > 1);
    static_assert(std::is_nothrow_move_assignable_v<T>);
public:
    // Move between the caller and the slot: variant copy assignment is not
    // guaranteed noexcept even when copying every payload would be safe.
    bool try_push(T value) noexcept {
        const auto write = write_.load(std::memory_order_relaxed);
        const auto next = (write + 1) % (Capacity + 1);
        if (next == read_.load(std::memory_order_acquire)) return false;
        values_[write] = std::move(value);
        write_.store(next, std::memory_order_release);
        return true;
    }
    bool try_pop(T& value) noexcept {
        const auto read = read_.load(std::memory_order_relaxed);
        if (read == write_.load(std::memory_order_acquire)) return false;
        value = std::move(values_[read]);
        read_.store((read + 1) % (Capacity + 1), std::memory_order_release);
        return true;
    }
private:
    // Explicit cache-line storage keeps producer and consumer counters separate.
    struct alignas(64) Cursor {
        std::atomic<std::size_t> value{0};
        std::array<std::byte, 64 - sizeof(std::atomic<std::size_t>)> padding{};
        auto load(std::memory_order order) const noexcept { return value.load(order); }
        void store(std::size_t next, std::memory_order order) noexcept { value.store(next, order); }
    };
    std::array<T, Capacity + 1> values_{};
    Cursor write_;
    Cursor read_;
};
#ifdef _MSC_VER
#pragma warning(pop)
#endif
}
