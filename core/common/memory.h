#ifndef FAR_COMMON_MEMORY_H
#define FAR_COMMON_MEMORY_H

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace far {

/// Wait-free single-producer, single-consumer latest-value handoff slot.
///
/// Internally uses 3 buffers (write, ready, read) so the producer (render thread)
/// and consumer (inference thread) never contend on the same slot.
template <typename T>
class DoubleBufferSlot {
 public:
  DoubleBufferSlot() = default;
  DoubleBufferSlot(const DoubleBufferSlot&) = delete;
  DoubleBufferSlot& operator=(const DoubleBufferSlot&) = delete;

  /// Publishes a new value, overwriting any unconsumed previous value.
  void Publish(T value) {
    slots_[write_idx_] = std::move(value);
    const uint8_t prev_ready =
        ready_packed_.exchange(Pack(write_idx_, true), std::memory_order_acq_rel);
    write_idx_ = UnpackIdx(prev_ready);
  }

  /// Attempts to consume the latest published value.
  /// Returns true if a new value was available and moved into `out`.
  bool TryConsume(T& out) {
    const uint8_t current = ready_packed_.load(std::memory_order_acquire);
    if (!UnpackDirty(current)) {
      return false;
    }

    const uint8_t prev_ready =
        ready_packed_.exchange(Pack(read_idx_, false), std::memory_order_acq_rel);
    if (!UnpackDirty(prev_ready)) {
      return false;
    }

    read_idx_ = UnpackIdx(prev_ready);
    out = std::move(slots_[read_idx_]);
    return true;
  }

 private:
  static constexpr uint8_t Pack(uint8_t idx, bool dirty) {
    return static_cast<uint8_t>((idx & 0x03u) | (dirty ? 0x80u : 0x00u));
  }
  static constexpr uint8_t UnpackIdx(uint8_t packed) {
    return static_cast<uint8_t>(packed & 0x03u);
  }
  static constexpr bool UnpackDirty(uint8_t packed) {
    return (packed & 0x80u) != 0u;
  }

  std::array<T, 3> slots_{};
  uint8_t write_idx_ = 0u;
  uint8_t read_idx_ = 1u;
  std::atomic<uint8_t> ready_packed_{Pack(2u, false)};
};

/// Fixed-capacity FIFO circular buffer with zero heap allocations.
template <typename T, std::size_t N>
class RingBuffer {
  static_assert(N > 0, "RingBuffer capacity must be greater than 0");

 public:
  bool Push(const T& item) {
    if (Full()) {
      return false;
    }
    data_[tail_] = item;
    tail_ = (tail_ + 1u) % N;
    ++count_;
    return true;
  }

  bool Push(T&& item) {
    if (Full()) {
      return false;
    }
    data_[tail_] = std::move(item);
    tail_ = (tail_ + 1u) % N;
    ++count_;
    return true;
  }

  bool Pop(T& out) {
    if (Empty()) {
      return false;
    }
    out = std::move(data_[head_]);
    head_ = (head_ + 1u) % N;
    --count_;
    return true;
  }

  const T* Peek() const { return Empty() ? nullptr : &data_[head_]; }

  std::size_t Size() const { return count_; }
  constexpr std::size_t Capacity() const { return N; }
  bool Empty() const { return count_ == 0u; }
  bool Full() const { return count_ == N; }

  void Clear() {
    head_ = 0u;
    tail_ = 0u;
    count_ = 0u;
  }

 private:
  std::array<T, N> data_{};
  std::size_t head_ = 0u;
  std::size_t tail_ = 0u;
  std::size_t count_ = 0u;
};

}  // namespace far

#endif  // FAR_COMMON_MEMORY_H
