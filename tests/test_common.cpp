#include "core/common/log.h"
#include "core/common/math.h"
#include "core/common/memory.h"
#include "core/common/status.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#define FAR_CHECK(cond)                                                          \
  do {                                                                           \
    if (!(cond)) {                                                               \
      std::fprintf(stderr, "Check failed at %s:%d: %s\n", __FILE__, __LINE__,    \
                   #cond);                                                       \
      std::abort();                                                              \
    }                                                                            \
  } while (false)

namespace {

void test_logging_sink_and_levels() {
  struct Captured {
    far::LogLevel level = far::LogLevel::None;
    std::string tag;
    std::string msg;
  };
  std::vector<Captured> logs;

  far::SetLogLevel(far::LogLevel::Warn);
  far::SetLogSink([&logs](far::LogLevel level, const char* tag, const char* msg) {
    logs.push_back({level, tag, msg});
  });

  FAR_LOG_DEBUG("TEST", "should be filtered %d", 1);
  FAR_LOG_INFO("TEST", "should be filtered %d", 2);
  FAR_LOG_WARN("TEST", "warn %d", 3);
  FAR_LOG_ERROR("TEST", "err %s", "fail");

  FAR_CHECK(logs.size() == 2u);
  FAR_CHECK(logs[0].level == far::LogLevel::Warn);
  FAR_CHECK(logs[0].tag == "TEST");
  FAR_CHECK(logs[0].msg == "warn 3");
  FAR_CHECK(logs[1].level == far::LogLevel::Error);
  FAR_CHECK(logs[1].msg == "err fail");

  far::SetLogSink(nullptr);
  far::SetLogLevel(far::LogLevel::Warn);
}

void test_status_and_result() {
  far::Status ok = far::Status::Ok();
  FAR_CHECK(ok.ok());
  FAR_CHECK(static_cast<bool>(ok));
  FAR_CHECK(ok.ToCStatus() == FAR_STATUS_OK);

  far::Status err = far::Status::InvalidArgument("bad size");
  FAR_CHECK(!err.ok());
  FAR_CHECK(err.code() == far::StatusCode::InvalidArgument);
  FAR_CHECK(err.message() == "bad size");
  FAR_CHECK(err.ToCStatus() == FAR_STATUS_INVALID_ARGUMENT);

  far::Result<int> r_ok(42);
  FAR_CHECK(r_ok.ok());
  FAR_CHECK(r_ok.value() == 42);
  FAR_CHECK(r_ok.value_or(0) == 42);

  far::Result<int> r_err(far::Status::Unsupported("no metal"));
  FAR_CHECK(!r_err.ok());
  FAR_CHECK(r_err.status().code() == far::StatusCode::Unsupported);
  FAR_CHECK(r_err.value_or(99) == 99);
}

void test_math_types() {
  far::Vec2f a{3.0f, 4.0f};
  FAR_CHECK(far::NearlyEqual(a.Length(), 5.0f));

  far::Vec3f v1{1.0f, 2.0f, 3.0f};
  far::Vec3f v2{4.0f, -5.0f, 6.0f};
  FAR_CHECK(far::NearlyEqual(far::Vec3f::Dot(v1, v2), 12.0f));

  far::Rectf r{10.0f, 20.0f, 30.0f, 40.0f};
  FAR_CHECK(r.IsValid());
  FAR_CHECK(r.Contains({15.0f, 25.0f}));
  FAR_CHECK(!r.Contains({5.0f, 25.0f}));

  far::Mat4f id = far::Mat4f::Identity();
  far::Mat4f prod = far::Mat4f::Multiply(id, id);
  far::Vec3f p = prod.TransformPoint({1.0f, 2.0f, 3.0f});
  FAR_CHECK(far::NearlyEqual(p.x, 1.0f));
  FAR_CHECK(far::NearlyEqual(p.y, 2.0f));
  FAR_CHECK(far::NearlyEqual(p.z, 3.0f));

  FAR_CHECK(far::Clamp(15, 0, 10) == 10);
  FAR_CHECK(far::NearlyEqual(far::Lerp(0.0f, 10.0f, 0.25f), 2.5f));
}

void test_ring_buffer() {
  far::RingBuffer<int, 3> rb;
  FAR_CHECK(rb.Empty());
  FAR_CHECK(!rb.Full());
  FAR_CHECK(rb.Capacity() == 3u);

  FAR_CHECK(rb.Push(10));
  FAR_CHECK(rb.Push(20));
  FAR_CHECK(rb.Push(30));
  FAR_CHECK(rb.Full());
  FAR_CHECK(!rb.Push(40));

  int v = 0;
  FAR_CHECK(*rb.Peek() == 10);
  FAR_CHECK(rb.Pop(v) && v == 10);
  FAR_CHECK(rb.Push(40));
  FAR_CHECK(rb.Pop(v) && v == 20);
  FAR_CHECK(rb.Pop(v) && v == 30);
  FAR_CHECK(rb.Pop(v) && v == 40);
  FAR_CHECK(rb.Empty());
  FAR_CHECK(!rb.Pop(v));
}

void test_double_buffer_slot_spsc() {
  far::DoubleBufferSlot<int> slot;
  int out = -1;
  FAR_CHECK(!slot.TryConsume(out));

  slot.Publish(1);
  slot.Publish(2);
  FAR_CHECK(slot.TryConsume(out));
  FAR_CHECK(out == 2);
  FAR_CHECK(!slot.TryConsume(out));

  // Concurrent SPSC stress test (must always observe monotonically non-decreasing values)
  constexpr int kIterations = 50000;
  std::thread producer([&slot]() {
    for (int i = 1; i <= kIterations; ++i) {
      slot.Publish(i);
    }
  });

  int last_seen = 0;
  while (last_seen < kIterations) {
    int val = 0;
    if (slot.TryConsume(val)) {
      FAR_CHECK(val > last_seen);
      last_seen = val;
    }
  }
  producer.join();
  FAR_CHECK(last_seen == kIterations);
}

}  // namespace

int main() {
  test_logging_sink_and_levels();
  test_status_and_result();
  test_math_types();
  test_ring_buffer();
  test_double_buffer_slot_spsc();
  return 0;
}
