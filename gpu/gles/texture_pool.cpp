#include "gpu/gles/texture_pool.h"

#include <GLES3/gl3.h>

namespace far {
namespace gpu {

namespace {

GLenum ToGlInternalFormat(TextureFormat fmt) {
  switch (fmt) {
    case TextureFormat::R8:
      return GL_R8;
    case TextureFormat::Depth16:
      return GL_DEPTH_COMPONENT16;
    case TextureFormat::RGBA8:
    default:
      return GL_RGBA8;
  }
}

GLenum ToGlFormat(TextureFormat fmt) {
  switch (fmt) {
    case TextureFormat::R8:
      return GL_RED;
    case TextureFormat::Depth16:
      return GL_DEPTH_COMPONENT;
    case TextureFormat::RGBA8:
    default:
      return GL_RGBA;
  }
}

GLenum ToGlType(TextureFormat fmt) {
  switch (fmt) {
    case TextureFormat::Depth16:
      return GL_UNSIGNED_SHORT;
    case TextureFormat::R8:
    case TextureFormat::RGBA8:
    default:
      return GL_UNSIGNED_BYTE;
  }
}

}  // namespace

GlesTexturePool::~GlesTexturePool() {
  Clear();
}

Result<TextureHandle> GlesTexturePool::Acquire(const TextureDesc& desc) {
  if (desc.width == 0u || desc.height == 0u) {
    return Status::InvalidArgument("TextureDesc width and height must be non-zero");
  }

  for (auto& entry : entries_) {
    if (!entry.in_use && entry.desc.width == desc.width && entry.desc.height == desc.height &&
        entry.desc.format == desc.format) {
      entry.in_use = true;
      TextureHandle handle;
      handle.id = entry.gl_id;
      handle.width = desc.width;
      handle.height = desc.height;
      handle.format = desc.format;
      return handle;
    }
  }

  GLuint tex_id = 0u;
  glGenTextures(1, &tex_id);
  if (tex_id == 0u) {
    return Status::GpuError("glGenTextures failed");
  }

  glBindTexture(GL_TEXTURE_2D, tex_id);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(ToGlInternalFormat(desc.format)),
               static_cast<GLsizei>(desc.width), static_cast<GLsizei>(desc.height), 0,
               ToGlFormat(desc.format), ToGlType(desc.format), nullptr);
  glBindTexture(GL_TEXTURE_2D, 0);

  const GLenum err = glGetError();
  if (err != GL_NO_ERROR) {
    glDeleteTextures(1, &tex_id);
    return Status::GpuError("glTexImage2D failed");
  }

  entries_.push_back({desc, tex_id, true});

  TextureHandle handle;
  handle.id = tex_id;
  handle.width = desc.width;
  handle.height = desc.height;
  handle.format = desc.format;
  return handle;
}

void GlesTexturePool::Release(TextureHandle handle) {
  if (!handle.IsValid()) {
    return;
  }
  for (auto& entry : entries_) {
    if (entry.gl_id == static_cast<uint32_t>(handle.id)) {
      entry.in_use = false;
      return;
    }
  }
}

void GlesTexturePool::Clear() {
  for (auto& entry : entries_) {
    if (entry.gl_id != 0u) {
      GLuint id = entry.gl_id;
      glDeleteTextures(1, &id);
      entry.gl_id = 0u;
    }
  }
  entries_.clear();
}

}  // namespace gpu
}  // namespace far
