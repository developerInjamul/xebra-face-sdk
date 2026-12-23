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
Java_com_xebra_facear_FaceArEngine_nativeProcessCpuBuffer(JNIEnv* env,
                                                          jobject /*thiz*/,
                                                          jlong handle,
                                                          jbyteArray buffer,
                                                          jint width,
                                                          jint height,
                                                          jint stride,
                                                          jint pixel_format,
                                                          jlong timestamp_ns,
                                                          jint rotation_degrees,
                                                          jboolean is_mirrored) {
  far_engine_t engine = FromHandle(handle);
  if (engine == nullptr || buffer == nullptr) {
    return -1;
  }

  const jsize len = env->GetArrayLength(buffer);
  jbyte* ptr = env->GetByteArrayElements(buffer, nullptr);
  if (ptr == nullptr) {
    return -1;
  }

  far_frame_t frame = far_frame_default();
  frame.width = static_cast<uint32_t>(width);
  frame.height = static_cast<uint32_t>(height);
  frame.stride = static_cast<uint32_t>(stride);
  frame.format = static_cast<far_pixel_format_t>(pixel_format);
  frame.timestamp_ns = static_cast<int64_t>(timestamp_ns);
  frame.rotation_degrees = static_cast<int32_t>(rotation_degrees);
  frame.is_mirrored = is_mirrored ? 1u : 0u;
  frame.data = reinterpret_cast<const uint8_t*>(ptr);
  frame.data_size = static_cast<size_t>(len);

  far_texture_t out_tex = far_texture_default();
  const far_status_t st = far_engine_process(engine, &frame, &out_tex);
  env->ReleaseByteArrayElements(buffer, ptr, JNI_ABORT);
  if (st != FAR_STATUS_OK) {
    return -static_cast<jint>(st);
  }
  return static_cast<jint>(out_tex.texture_id);
}

JNIEXPORT jlong JNICALL
Java_com_xebra_facear_FaceArEngine_nativeLoadEffect(JNIEnv* env,
                                                    jobject /*thiz*/,
                                                    jlong handle,
                                                    jstring path) {
  far_engine_t engine = FromHandle(handle);
  if (engine == nullptr || path == nullptr) {
    return 0L;
  }
  const char* c_path = env->GetStringUTFChars(path, nullptr);
  far_effect_t effect = nullptr;
  const far_status_t st = far_effect_load(engine, c_path, &effect);
  env->ReleaseStringUTFChars(path, c_path);
  return (st == FAR_STATUS_OK) ? static_cast<jlong>(reinterpret_cast<uintptr_t>(effect)) : 0L;
}

JNIEXPORT jint JNICALL
Java_com_xebra_facear_FaceArEngine_nativeUnloadEffect(JNIEnv* /*env*/,
                                                      jobject /*thiz*/,
                                                      jlong handle,
                                                      jlong effect_handle) {
  return static_cast<jint>(far_effect_unload(
      FromHandle(handle),
      reinterpret_cast<far_effect_t>(static_cast<uintptr_t>(effect_handle))));
}

JNIEXPORT jint JNICALL
Java_com_xebra_facear_FaceArEngine_nativeSetEffectParam(JNIEnv* env,
                                                        jobject /*thiz*/,
                                                        jlong handle,
                                                        jlong effect_handle,
                                                        jstring name,
                                                        jfloat value) {
  if (name == nullptr) return -1;
  const char* c_name = env->GetStringUTFChars(name, nullptr);
  const far_status_t st = far_set_effect_param(
      FromHandle(handle),
      reinterpret_cast<far_effect_t>(static_cast<uintptr_t>(effect_handle)),
      c_name,
      value);
  env->ReleaseStringUTFChars(name, c_name);
  return static_cast<jint>(st);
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
Java_com_xebra_facear_FaceArEngine_nativeSetBeautyFull(JNIEnv* /*env*/,
                                                       jobject /*thiz*/,
                                                       jlong handle,
                                                       jfloat skin_smooth,
                                                       jfloat face_slim,
                                                       jfloat eye_enlarge,
                                                       jfloat nose_slim,
                                                       jfloat chin_length,
                                                       jfloat whiten,
                                                       jfloat rosy,
                                                       jfloat acne,
                                                       jfloat clarity,
                                                       jfloat sharpen,
                                                       jfloat face_3d,
                                                       jfloat bright_eye,
                                                       jfloat teeth_whiten,
                                                       jfloat dark_circle,
                                                       jfloat wrinkles,
                                                       jfloat v_face,
                                                       jfloat cheekbone,
                                                       jfloat forehead,
                                                       jfloat mouth_size,
                                                       jfloat smile) {
  far_beauty_params_t params = far_beauty_params_default();
  params.skin_smooth = skin_smooth;
  params.face_slim = face_slim;
  params.eye_enlarge = eye_enlarge;
  params.nose_slim = nose_slim;
  params.chin_length = chin_length;
  params.whiten = whiten;
  params.rosy = rosy;
  params.acne = acne;
  params.clarity = clarity;
  params.sharpen = sharpen;
  params.face_3d = face_3d;
  params.bright_eye = bright_eye;
  params.teeth_whiten = teeth_whiten;
  params.dark_circle = dark_circle;
  params.wrinkles = wrinkles;
  params.v_face = v_face;
  params.cheekbone = cheekbone;
  params.forehead = forehead;
  params.mouth_size = mouth_size;
  params.smile = smile;
  return static_cast<jint>(far_set_beauty(FromHandle(handle), &params));
}

JNIEXPORT void JNICALL
Java_com_xebra_facear_FaceArEngine_nativeUpdateFace(JNIEnv* /*env*/,
                                                    jobject /*thiz*/,
                                                    jlong handle,
                                                    jlong timestamp_ns,
                                                    jfloat confidence,
                                                    jfloat bbox_x,
                                                    jfloat bbox_y,
                                                    jfloat bbox_w,
                                                    jfloat bbox_h,
                                                    jfloat left_eye_x,
                                                    jfloat left_eye_y,
                                                    jfloat right_eye_x,
                                                    jfloat right_eye_y,
                                                    jfloat nose_x,
                                                    jfloat nose_y,
                                                    jfloat mouth_x,
                                                    jfloat mouth_y,
                                                    jfloat chin_x,
                                                    jfloat chin_y,
                                                    jfloat head_roll_deg) {
  far_engine_update_face(FromHandle(handle), timestamp_ns, confidence, bbox_x, bbox_y, bbox_w,
                         bbox_h, left_eye_x, left_eye_y, right_eye_x, right_eye_y, nose_x, nose_y,
                         mouth_x, mouth_y, chin_x, chin_y, head_roll_deg);
}

JNIEXPORT void JNICALL
Java_com_xebra_facear_FaceArEngine_nativeUpdateMesh(JNIEnv* env,
                                                    jobject /*thiz*/,
                                                    jlong handle,
                                                    jlong timestamp_ns,
                                                    jfloat confidence,
                                                    jfloatArray landmarks_xyz,
                                                    jint landmark_count,
                                                    jfloat head_roll_deg,
                                                    jfloat head_yaw_deg) {
  far_engine_t engine = FromHandle(handle);
  if (engine == nullptr) return;
  if (landmarks_xyz == nullptr || landmark_count <= 0) {
    far_engine_update_mesh(engine, timestamp_ns, 0.0f, nullptr, 0u, 0.0f, 0.0f);
    return;
  }
  jfloat* ptr = env->GetFloatArrayElements(landmarks_xyz, nullptr);
  if (ptr != nullptr) {
    far_engine_update_mesh(engine, timestamp_ns, confidence, ptr,
                           static_cast<uint32_t>(landmark_count), head_roll_deg, head_yaw_deg);
    env->ReleaseFloatArrayElements(landmarks_xyz, ptr, JNI_ABORT);
  }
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
