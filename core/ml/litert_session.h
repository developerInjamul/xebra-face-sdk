#ifndef FAR_CORE_ML_LITERT_SESSION_H
#define FAR_CORE_ML_LITERT_SESSION_H

#include "core/ml/inference.h"

namespace far {
namespace ml {

/// LiteRT (TFLite) implementation of `InferenceSession`.
///
/// When built with `FAR_HAS_LITERT=1`, delegates to the LiteRT C API with GPU/XNNPACK
/// delegate fallback; otherwise returns `Status::Unsupported` on `LoadFromFile`.
class LiteRtSession final : public InferenceSession {
 public:
  LiteRtSession() = default;
  ~LiteRtSession() override;

  LiteRtSession(const LiteRtSession&) = delete;
  LiteRtSession& operator=(const LiteRtSession&) = delete;

  Status LoadFromFile(const std::string& model_path, const SessionOptions& options) override;
  Status Invoke(const std::vector<TensorView>& inputs,
                std::vector<TensorView>& outputs) override;

  size_t InputCount() const override { return input_count_; }
  size_t OutputCount() const override { return output_count_; }
  const char* BackendName() const override { return "LiteRT"; }

 private:
  bool loaded_ = false;
  size_t input_count_ = 0u;
  size_t output_count_ = 0u;
};

}  // namespace ml
}  // namespace far

#endif  // FAR_CORE_ML_LITERT_SESSION_H
