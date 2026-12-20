#ifndef FAR_COMMON_STATUS_H
#define FAR_COMMON_STATUS_H

#include "core/api/far.h"

#include <string>
#include <utility>

namespace far {

enum class StatusCode {
  Ok = 0,
  InvalidArgument = 1,
  OutOfMemory = 2,
  NotInitialized = 3,
  Unsupported = 4,
  InternalError = 5,
  LicenseError = 6,
  GpuError = 7,
  ModelError = 8,
  EffectError = 9,
};

/// Lightweight value type for exception-free internal error propagation.
class Status {
 public:
  Status() = default;
  Status(StatusCode code, std::string message = {})
      : code_(code), message_(std::move(message)) {}

  static Status Ok() { return Status(StatusCode::Ok); }
  static Status InvalidArgument(std::string msg) {
    return Status(StatusCode::InvalidArgument, std::move(msg));
  }
  static Status OutOfMemory(std::string msg = "Out of memory") {
    return Status(StatusCode::OutOfMemory, std::move(msg));
  }
  static Status NotInitialized(std::string msg = "Not initialized") {
    return Status(StatusCode::NotInitialized, std::move(msg));
  }
  static Status Unsupported(std::string msg) {
    return Status(StatusCode::Unsupported, std::move(msg));
  }
  static Status InternalError(std::string msg) {
    return Status(StatusCode::InternalError, std::move(msg));
  }
  static Status LicenseError(std::string msg) {
    return Status(StatusCode::LicenseError, std::move(msg));
  }
  static Status GpuError(std::string msg) {
    return Status(StatusCode::GpuError, std::move(msg));
  }
  static Status ModelError(std::string msg) {
    return Status(StatusCode::ModelError, std::move(msg));
  }
  static Status EffectError(std::string msg) {
    return Status(StatusCode::EffectError, std::move(msg));
  }

  bool ok() const { return code_ == StatusCode::Ok; }
  explicit operator bool() const { return ok(); }

  StatusCode code() const { return code_; }
  const std::string& message() const { return message_; }

  far_status_t ToCStatus() const {
    switch (code_) {
      case StatusCode::Ok:
        return FAR_STATUS_OK;
      case StatusCode::InvalidArgument:
        return FAR_STATUS_INVALID_ARGUMENT;
      case StatusCode::OutOfMemory:
        return FAR_STATUS_OUT_OF_MEMORY;
      case StatusCode::NotInitialized:
        return FAR_STATUS_NOT_INITIALIZED;
      case StatusCode::Unsupported:
        return FAR_STATUS_UNSUPPORTED;
      case StatusCode::LicenseError:
        return FAR_STATUS_LICENSE_ERROR;
      case StatusCode::GpuError:
        return FAR_STATUS_GPU_ERROR;
      case StatusCode::ModelError:
        return FAR_STATUS_MODEL_ERROR;
      case StatusCode::EffectError:
        return FAR_STATUS_EFFECT_ERROR;
      case StatusCode::InternalError:
      default:
        return FAR_STATUS_INTERNAL_ERROR;
    }
  }

 private:
  StatusCode code_ = StatusCode::Ok;
  std::string message_;
};

/// Holds either a value of type `T` on success or an error `Status`.
template <typename T>
class Result {
 public:
  Result(const T& value) : status_(Status::Ok()), value_(value), has_value_(true) {}
  Result(T&& value) : status_(Status::Ok()), value_(std::move(value)), has_value_(true) {}
  Result(Status status) : status_(std::move(status)), has_value_(false) {
    if (status_.ok()) {
      status_ = Status::InternalError("Result constructed with Ok status and no value");
    }
  }

  bool ok() const { return has_value_ && status_.ok(); }
  explicit operator bool() const { return ok(); }

  const Status& status() const { return status_; }
  const T& value() const { return value_; }
  T& value() { return value_; }

  T value_or(T fallback) const { return ok() ? value_ : std::move(fallback); }

 private:
  Status status_;
  T value_{};
  bool has_value_ = false;
};

}  // namespace far

#endif  // FAR_COMMON_STATUS_H
