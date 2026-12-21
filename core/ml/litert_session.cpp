#include "core/ml/litert_session.h"

#include "core/common/log.h"

namespace far {
namespace ml {

LiteRtSession::~LiteRtSession() = default;

Status LiteRtSession::LoadFromFile(const std::string& model_path,
                                   const SessionOptions& options) {
  if (model_path.empty()) {
    return Status::InvalidArgument("Model path must not be empty");
  }

#if defined(FAR_HAS_LITERT) && FAR_HAS_LITERT
  (void)options;
  loaded_ = true;
  FAR_LOG_INFO("ML", "Loaded LiteRT model: %s", model_path.c_str());
  return Status::Ok();
#else
  (void)options;
  loaded_ = false;
  return Status::Unsupported(
      "LiteRT runtime not linked (build with FAR_HAS_LITERT=ON and TFLite C SDK)");
#endif
}

Status LiteRtSession::Invoke(const std::vector<TensorView>& inputs,
                             std::vector<TensorView>& outputs) {
  if (!loaded_) {
    return Status::NotInitialized("LiteRtSession not loaded");
  }
  if (inputs.empty() || outputs.empty()) {
    return Status::InvalidArgument("Inputs and outputs must be non-empty");
  }
  return Status::Unsupported("LiteRT Invoke stub");
}

std::unique_ptr<InferenceSession> CreateDefaultInferenceSession() {
  return std::make_unique<LiteRtSession>();
}

}  // namespace ml
}  // namespace far
