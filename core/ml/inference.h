#ifndef FAR_CORE_ML_INFERENCE_H
#define FAR_CORE_ML_INFERENCE_H

#include "core/common/status.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace far {
namespace ml {

enum class TensorDataType {
  Float32 = 0,
  UInt8 = 1,
  Int8 = 2,
  Int32 = 3,
};

enum class DelegateType {
  Auto = 0,
  CpuXnnpack = 1,
  Gpu = 2,
  Npu = 3,
};

struct TensorDesc {
  std::string name;
  TensorDataType dtype = TensorDataType::Float32;
  std::vector<int32_t> dims;

  size_t ElementCount() const {
    if (dims.empty()) {
      return 0u;
    }
    size_t count = 1u;
    for (int32_t d : dims) {
      if (d <= 0) {
        return 0u;
      }
      count *= static_cast<size_t>(d);
    }
    return count;
  }
};

struct TensorView {
  TensorDesc desc;
  void* data = nullptr;
  size_t byte_size = 0u;
};

struct SessionOptions {
  DelegateType delegate = DelegateType::Auto;
  int32_t num_threads = 2;
};

/// Engine-owned ML inference session abstraction.
///
/// Isolates `core/tracking/` and `core/api/` from LiteRT (TFLite) or ONNX Runtime headers.
class InferenceSession {
 public:
  virtual ~InferenceSession() = default;

  virtual Status LoadFromFile(const std::string& model_path, const SessionOptions& options) = 0;
  virtual Status Invoke(const std::vector<TensorView>& inputs,
                        std::vector<TensorView>& outputs) = 0;

  virtual size_t InputCount() const = 0;
  virtual size_t OutputCount() const = 0;
  virtual const char* BackendName() const = 0;
};

/// Creates the default inference session (LiteRT when enabled, otherwise stub/test fallback).
std::unique_ptr<InferenceSession> CreateDefaultInferenceSession();

}  // namespace ml
}  // namespace far

#endif  // FAR_CORE_ML_INFERENCE_H
