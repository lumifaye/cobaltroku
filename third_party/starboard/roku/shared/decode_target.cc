// Copyright 2026 The Cobalt Authors. All Rights Reserved.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "third_party/starboard/roku/shared/decode_target.h"

#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>

#include <cstring>

#include "starboard/common/check_op.h"
#include "starboard/common/log.h"
#include "starboard/common/memory.h"
#include "starboard/common/ref_counted.h"
#include "starboard/decode_target.h"
#include "starboard/shared/gles/gl_call.h"

struct SbDecodeTargetPrivate {
  class Data : public starboard::RefCounted<Data> {
   public:
    Data() = default;

    SbDecodeTargetInfo info = {};

   private:
    friend class starboard::RefCounted<Data>;
    ~Data() {
      GLuint textures[SB_ARRAY_SIZE_INT(info.planes)] = {};
      int texture_count = 0;
      for (const SbDecodeTargetInfoPlane& plane : info.planes) {
        if (plane.texture) {
          textures[texture_count++] = plane.texture;
        }
      }
      if (texture_count > 0) {
        glDeleteTextures(texture_count, textures);
      }
    }
  };

  starboard::scoped_refptr<Data> data;
};

namespace starboard {
namespace {

struct VideoFrameCreateParams {
  SbDecodeTarget decode_target_out;
  scoped_refptr<CpuVideoFrame> frame;
};

struct ImageCreateParams {
  SbDecodeTarget decode_target_out;
  const uint8_t* image_data;
  int width;
  int height;
  SbDecodeTargetFormat format;
};

void CreateTargetFromVideoFrame(void* context) {
  auto* params = static_cast<VideoFrameCreateParams*>(context);
  SB_CHECK(params->frame);
  SB_DCHECK_EQ(params->frame->format(), CpuVideoFrame::kYV12);

  constexpr SbDecodeTargetFormat kFormat = kSbDecodeTargetFormat3PlaneYUVI420;
  constexpr int kPlaneCount = 3;

  if (!SbDecodeTargetIsValid(params->decode_target_out)) {
    params->decode_target_out = new SbDecodeTargetPrivate;
    params->decode_target_out->data = new SbDecodeTargetPrivate::Data;
    params->decode_target_out->data->info.format = kFormat;
    params->decode_target_out->data->info.is_opaque = true;

    GLuint textures[kPlaneCount] = {};
    GL_CALL(glGenTextures(kPlaneCount, textures));
    for (int plane_index = 0; plane_index < kPlaneCount; ++plane_index) {
      SbDecodeTargetInfoPlane& plane =
          params->decode_target_out->data->info.planes[plane_index];
      plane.texture = textures[plane_index];
      plane.gl_texture_target = GL_TEXTURE_2D;
      plane.content_region.left = 0.0f;
      plane.content_region.top = 0.0f;
      plane.width = 0;
      plane.height = 0;
    }
  }

  SbDecodeTargetInfo& target_info = params->decode_target_out->data->info;
  for (int plane_index = 0; plane_index < kPlaneCount; ++plane_index) {
    const CpuVideoFrame::Plane& source =
        params->frame->GetPlane(plane_index);
    SbDecodeTargetInfoPlane& plane = target_info.planes[plane_index];

    GL_CALL(glBindTexture(GL_TEXTURE_2D, plane.texture));
    GL_CALL(glPixelStorei(GL_UNPACK_ROW_LENGTH_EXT, source.pitch_in_bytes));
    plane.gl_texture_format =
        plane_index == 0 ? GL_RED_EXT : GL_RED_EXT;
    if (plane.width == source.size.width &&
        plane.height == source.size.height) {
      GL_CALL(glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, source.size.width,
                              source.size.height, GL_RED_EXT, GL_UNSIGNED_BYTE,
                              source.data));
    } else {
      GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
                              GL_LINEAR));
      GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                              GL_LINEAR));
      GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S,
                              GL_CLAMP_TO_EDGE));
      GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T,
                              GL_CLAMP_TO_EDGE));
      GL_CALL(glTexImage2D(GL_TEXTURE_2D, 0, GL_RED_EXT, source.size.width,
                           source.size.height, 0, GL_RED_EXT, GL_UNSIGNED_BYTE,
                           source.data));
    }
    GL_CALL(glPixelStorei(GL_UNPACK_ROW_LENGTH_EXT, 0));
    GL_CALL(glBindTexture(GL_TEXTURE_2D, 0));

    plane.content_region.right = static_cast<float>(source.size.width);
    plane.content_region.bottom = static_cast<float>(source.size.height);
    plane.width = source.size.width;
    plane.height = source.size.height;
  }

  target_info.width = params->frame->size().width;
  target_info.height = params->frame->size().height;
}

void CreateTargetFromImage(void* context) {
  auto* params = static_cast<ImageCreateParams*>(context);

  GLuint texture = 0;
  GL_CALL(glGenTextures(1, &texture));
  GL_CALL(glBindTexture(GL_TEXTURE_2D, texture));
  GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR));
  GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR));
  GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE));
  GL_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE));
  GL_CALL(glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, params->width,
                       params->height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                       params->image_data));
  GL_CALL(glBindTexture(GL_TEXTURE_2D, 0));

  params->decode_target_out = new SbDecodeTargetPrivate;
  params->decode_target_out->data = new SbDecodeTargetPrivate::Data;

  SbDecodeTargetInfo& target_info = params->decode_target_out->data->info;
  target_info.format = params->format;
  target_info.is_opaque = true;
  target_info.width = params->width;
  target_info.height = params->height;

  SbDecodeTargetInfoPlane& plane = target_info.planes[0];
  plane.texture = texture;
  plane.gl_texture_target = GL_TEXTURE_2D;
  plane.content_region.left = 0.0f;
  plane.content_region.top = 0.0f;
  plane.content_region.right = static_cast<float>(params->width);
  plane.content_region.bottom = static_cast<float>(params->height);
  plane.width = params->width;
  plane.height = params->height;
}

}  // namespace

SbDecodeTarget DecodeTargetCreate(
    SbDecodeTargetGraphicsContextProvider* provider,
    scoped_refptr<CpuVideoFrame> frame,
    SbDecodeTarget decode_target) {
  VideoFrameCreateParams params = {decode_target, std::move(frame)};
  if (!provider) {
    if (SbDecodeTargetIsValid(params.decode_target_out)) {
      // The GLES context has been lost. Release the old target without a
      // context; its textures are already invalid.
      SbDecodeTargetRelease(params.decode_target_out);
      params.decode_target_out = kSbDecodeTargetInvalid;
    }
    return params.decode_target_out;
  }
  SbDecodeTargetRunInGlesContext(provider, &CreateTargetFromVideoFrame,
                                 &params);
  return params.decode_target_out;
}

SbDecodeTarget DecodeTargetCreate(
    SbDecodeTargetGraphicsContextProvider* provider,
    const uint8_t* image_data,
    int width,
    int height,
    SbDecodeTargetFormat format) {
  SB_DCHECK(image_data);
  ImageCreateParams params = {kSbDecodeTargetInvalid, image_data, width,
                              height, format};
  SbDecodeTargetRunInGlesContext(provider, &CreateTargetFromImage, &params);
  return params.decode_target_out;
}

void DecodeTargetRelease(SbDecodeTargetGraphicsContextProvider* provider,
                         SbDecodeTarget decode_target) {
  SbDecodeTargetReleaseInGlesContext(provider, decode_target);
}

SbDecodeTarget DecodeTargetCopy(SbDecodeTarget decode_target) {
  SbDecodeTarget copy = new SbDecodeTargetPrivate;
  copy->data = decode_target->data;
  return copy;
}

}  // namespace starboard

bool SbDecodeTargetGetInfo(SbDecodeTarget decode_target,
                           SbDecodeTargetInfo* out_info) {
  if (!SbDecodeTargetIsValid(decode_target) || !out_info) {
    return false;
  }
  if (!starboard::MemoryIsZero(out_info, sizeof(*out_info))) {
    SB_DCHECK(false) << "out_info must be zeroed out.";
    return false;
  }
  std::memcpy(out_info, &decode_target->data->info, sizeof(*out_info));
  return true;
}

void SbDecodeTargetRelease(SbDecodeTarget decode_target) {
  delete decode_target;
}