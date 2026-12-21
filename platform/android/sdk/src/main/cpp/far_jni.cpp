#include "core/api/far.h"

#include <jni.h>
#include <cstdint>

namespace {

far_engine_t FromHandle(jlong handle) {
  return reinterpret_cast<far_engine_t>(static_cast<uintptr_t>(handle));
}

jlong ToHandle(far_engine_t engine) {
  return static_cast<jlong>(reinterpret_cast<uintptr_t>(engine));
}

}  // namespace

extern "C" {

JNIEXPORT jlong JNICALL
Java_com_xebra_facear_FaceArEngine_nativeCreate(JNIEnv* env,
                                                jobject /*thiz*/,
                                                jstring model_dir,
                                                jstring license_token,
                                                jint max_faces,
                                                jint quality_tier) {
  far_config_t cfg = far_config_default();
  cfg.max_faces = static_cast<uint32_t>(max_faces > 0 ? max_faces : 1);
  cfg.quality_tier = static_cast<far_quality_tier_t>(quality_tier);

  const char* model_cstr = model_dir ? env->GetStringUTFChars(model_dir, nullptr) : nullptr;
  const char* token_cstr = license_token ? env->GetStringUTFChars(license_token, nullptr) : nullptr;
  cfg.model_dir = model_cstr;
  cfg.license_token = token_cstr;

  far_engine_t engine = nullptr;
  const far_status_t st = far_engine_create(&cfg, &engine);

  if (model_cstr) env->ReleaseStringUTFChars(model_dir, model_cstr);
  if (token_cstr) env->ReleaseStringUTFChars(license_token, token_cstr);

  return (st == FAR_STATUS_OK) ? ToHandle(engine) : 0L;
}

JNIEXPORT jint JNICALL
Java_com_xebra_facear_FaceArEngine_nativeProcessExternalOes(JNIEnv* env,
                                                            jobject /*thiz*/,
                                                            jlong handle,
                                                            jint oes_texture_id,
                                                            jint width,
                                                            jint height,
                                                            jlong timestamp_ns,
                                                            jint rotation_degrees,
                                                            jboolean is_mirrored,
                                                            jfloatArray transform_matrix) {
  far_engine_t engine = FromHandle(handle);
  if (engine == nullptr) {
    return -1;
  }

  far_frame_t frame = far_frame_default();
  frame.width = static_cast<uint32_t>(width);
  frame.height = static_cast<uint32_t>(height);
  frame.format = FAR_PIXEL_FORMAT_EXTERNAL_OES;
  frame.texture_id = static_cast<uint32_t>(oes_texture_id);
  frame.timestamp_ns = static_cast<int64_t>(timestamp_ns);
  frame.rotation_degrees = static_cast<int32_t>(rotation_degrees);
  frame.is_mirrored = is_mirrored ? 1u : 0u;

  if (transform_matrix != nullptr && env->GetArrayLength(transform_matrix) == 16) {
    env->GetFloatArrayRegion(transform_matrix, 0, 16, frame.transform_matrix);
  }

  far_texture_t out_tex = far_texture_default();
  const far_status_t st = far_engine_process(engine, &frame, &out_tex);
  if (st != FAR_STATUS_OK) {
    return -static_cast<jint>(st);
  }
  return static_cast<jint>(out_tex.texture_id);
}

JNIEXPORT jint JNICALL
Java_com_xebra_facear_FaceArEngine_nativeSetBeauty(JNIEnv* /*env*/,
                                                   jobject /*thiz*/,
                                                   jlong handle,
                                                   jfloat skin_smooth,
                                                   jfloat face_slim,
                                                   jfloat eye_enlarge,
                                                   jfloat nose_slim,
                                                   jfloat chin_length,
                                                   jfloat whiten) {
  far_beauty_params_t params = far_beauty_params_default();
  params.skin_smooth = skin_smooth;
  params.face_slim = face_slim;
  params.eye_enlarge = eye_enlarge;
  params.nose_slim = nose_slim;
  params.chin_length = chin_length;
  params.whiten = whiten;
  return static_cast<jint>(far_set_beauty(FromHandle(handle), &params));
}

JNIEXPORT jint JNICALL
Java_com_xebra_facear_FaceArEngine_nativeReleaseGpu(JNIEnv* /*env*/,
                                                    jobject /*thiz*/,
                                                    jlong handle) {
  return static_cast<jint>(far_engine_release_gpu(FromHandle(handle)));
}

JNIEXPORT void JNICALL
Java_com_xebra_facear_FaceArEngine_nativeDestroy(JNIEnv* /*env*/,
                                                 jobject /*thiz*/,
                                                 jlong handle) {
  far_engine_destroy(FromHandle(handle));
}

}  // extern "C"
