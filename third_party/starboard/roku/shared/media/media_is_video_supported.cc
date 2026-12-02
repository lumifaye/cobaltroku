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

// clang-format off
#include "starboard/shared/starboard/media/media_support_internal.h"
// clang-format on

#include "starboard/common/size.h"
#include "starboard/configuration_constants.h"
#include "starboard/gles.h"
#include "starboard/media.h"
#include "starboard/shared/libde265/de265_library_loader.h"
#include "starboard/shared/starboard/media/media_util.h"
#include "starboard/shared/starboard/media/resolutions.h"
#include "starboard/system.h"

namespace starboard {

bool MediaIsVideoSupported(const MimeType* mime_type,
                           const VideoSupportQueryParams& params) {
  const ParsedVideoCodec& codec_info = params.codec_info;
  const SbMediaVideoCodec video_codec = codec_info.codec;

  if (video_codec == kSbMediaVideoCodecNone ||
      video_codec == kSbMediaVideoCodecMpeg2 ||
      video_codec == kSbMediaVideoCodecTheora ||
      video_codec == kSbMediaVideoCodecVc1 ||
      video_codec == kSbMediaVideoCodecAv2) {
    return false;
  }

  // The software decoder path supports 8-bit SDR and the HDR formats that the
  // platform decoders support. Only 10/12-bit AV1, H.265 and VP9 are accepted
  // for HDR.
  if (!Is8BitSDRVideo(codec_info.bit_depth, codec_info.primary_id,
                      codec_info.transfer_id, codec_info.matrix_id)) {
    if (codec_info.bit_depth != 10 && codec_info.bit_depth != 12) {
      return false;
    }
    if (video_codec != kSbMediaVideoCodecAv1 &&
        video_codec != kSbMediaVideoCodecH265 &&
        video_codec != kSbMediaVideoCodecVp9) {
      return false;
    }
  }

  if (params.decode_to_texture_required && !SbGetGlesInterface()) {
    return false;
  }

  // Treat Roku players as 4K-capable when the SoC provides enough cores.
  const bool can_support_4k = SbSystemGetNumberOfProcessors() >= 4;
  const Size max_size =
      can_support_4k ? Resolution::k4k : Resolution::k1080p;

  const bool codec_supported =
      video_codec == kSbMediaVideoCodecAv1 ||
      video_codec == kSbMediaVideoCodecH264 ||
      (video_codec == kSbMediaVideoCodecH265 && is_de265_supported()) ||
      video_codec == kSbMediaVideoCodecVp8 ||
      video_codec == kSbMediaVideoCodecVp9;
  const bool size_supported = params.frame_size.width == 0 ||
                              params.frame_size.FitsWithin(max_size);
  const bool bitrate_supported =
      params.bitrate == 0 ||
      params.bitrate <= kSbMediaMaxVideoBitrateInBitsPerSecond;
  const bool fps_supported = params.fps == 0 || params.fps <= 60;

  return codec_supported && size_supported && bitrate_supported &&
         fps_supported;
}

}  // namespace starboard