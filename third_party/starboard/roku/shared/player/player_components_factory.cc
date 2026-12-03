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

#include <memory>

#include "starboard/common/log.h"
#include "starboard/common/media.h"
#include "starboard/common/string.h"
#include "starboard/gles.h"
#include "starboard/media.h"
#include "starboard/shared/ffmpeg/ffmpeg_audio_decoder.h"
#include "starboard/shared/ffmpeg/ffmpeg_video_decoder.h"
#include "starboard/shared/libdav1d/dav1d_video_decoder.h"
#include "starboard/shared/libde265/de265_video_decoder.h"
#include "starboard/shared/libvpx/vpx_video_decoder.h"
#include "starboard/shared/opus/opus_audio_decoder.h"
#include "starboard/shared/starboard/media/media_util.h"
#include "starboard/shared/starboard/player/filter/adaptive_audio_decoder_internal.h"
#include "starboard/shared/starboard/player/filter/audio_decoder_internal.h"
#include "starboard/shared/starboard/player/filter/audio_renderer_sink.h"
#include "starboard/shared/starboard/player/filter/audio_renderer_sink_impl.h"
#include "starboard/shared/starboard/player/filter/player_components.h"
#include "starboard/shared/starboard/player/filter/punchout_video_renderer_sink.h"
#include "starboard/shared/starboard/player/filter/video_decoder_internal.h"
#include "starboard/shared/starboard/player/filter/video_render_algorithm.h"
#include "starboard/shared/starboard/player/filter/video_render_algorithm_impl.h"
#include "starboard/shared/starboard/player/filter/video_renderer_sink.h"

namespace starboard {
namespace {

class RokuPlayerComponentsFactory : public PlayerComponents::Factory {
 public:
  Result<MediaComponents> CreateSubComponents(
      const CreationParameters& creation_parameters) override {
    MediaComponents components;
    JobQueue* job_queue = creation_parameters.job_queue();

    if (creation_parameters.audio_codec() != kSbMediaAudioCodecNone) {
      auto decoder_creator =
          [job_queue](const AudioStreamInfo& audio_stream_info,
                      SbDrmSystem drm_system)
          -> std::unique_ptr<AudioDecoder> {
        if (audio_stream_info.codec == kSbMediaAudioCodecOpus) {
          return OpusAudioDecoder::Create(job_queue, audio_stream_info);
        }
        auto ffmpeg_audio_decoder =
            FfmpegAudioDecoder::Create(job_queue, audio_stream_info);
        if (!ffmpeg_audio_decoder) {
          SB_LOG(ERROR) << "Failed to create audio decoder for codec "
                        << GetMediaAudioCodecName(audio_stream_info.codec);
        }
        return ffmpeg_audio_decoder;
      };

      components.audio.decoder = std::make_unique<AdaptiveAudioDecoder>(
          job_queue, creation_parameters.audio_stream_info(),
          creation_parameters.drm_system(), decoder_creator);
      components.audio.renderer_sink =
          std::make_unique<AudioRendererSinkImpl>();
    }

    if (creation_parameters.video_codec() != kSbMediaVideoCodecNone) {
      constexpr int64_t kVideoSinkRenderIntervalUsec = 10'000;
      components.video.decoder.reset();

      if (creation_parameters.video_codec() == kSbMediaVideoCodecVp9) {
        components.video.decoder = std::make_unique<VpxVideoDecoder>(
            job_queue, creation_parameters.video_codec(),
            creation_parameters.output_mode(),
            creation_parameters.decode_target_graphics_context_provider());
      } else if (creation_parameters.video_codec() == kSbMediaVideoCodecAv1) {
        components.video.decoder = std::make_unique<Dav1dVideoDecoder>(
            job_queue, creation_parameters.video_codec(),
            creation_parameters.output_mode(),
            creation_parameters.decode_target_graphics_context_provider(),
            /*may_reduce_quality_for_speed=*/true);
      } else if (creation_parameters.video_codec() == kSbMediaVideoCodecH265) {
        components.video.decoder = std::make_unique<De265VideoDecoder>(
            job_queue, creation_parameters.video_codec(),
            creation_parameters.output_mode(),
            creation_parameters.decode_target_graphics_context_provider());
      } else {
        auto ffmpeg_video_decoder = FfmpegVideoDecoder::Create(
            creation_parameters.video_codec(),
            creation_parameters.output_mode(),
            creation_parameters.decode_target_graphics_context_provider());
        if (!ffmpeg_video_decoder) {
          return Failure(FormatString(
              "Failed to create video decoder for codec %s.",
              GetMediaVideoCodecName(creation_parameters.video_codec())));
        }
        components.video.decoder = std::move(ffmpeg_video_decoder);
      }

      components.video.render_algorithm =
          std::make_unique<VideoRenderAlgorithmImpl>([] { return 60.0; });
      if (creation_parameters.output_mode() ==
          kSbPlayerOutputModeDecodeToTexture) {
        components.video.renderer_sink = nullptr;
      } else {
        components.video.renderer_sink =
            make_scoped_refptr<PunchoutVideoRendererSink>(
                creation_parameters.player(), kVideoSinkRenderIntervalUsec);
      }
    }

    return components;
  }
};

}  // namespace

// static
std::unique_ptr<PlayerComponents::Factory> PlayerComponents::Factory::Create() {
  return std::make_unique<RokuPlayerComponentsFactory>();
}

// static
bool PlayerComponents::Factory::OutputModeSupported(
    SbPlayerOutputMode output_mode,
    SbMediaVideoCodec codec,
    SbDrmSystem drm_system) {
  const bool has_gles_support = SbGetGlesInterface() != nullptr;
  if (!has_gles_support) {
    return output_mode == kSbPlayerOutputModePunchOut;
  }
  return output_mode == kSbPlayerOutputModePunchOut ||
         output_mode == kSbPlayerOutputModeDecodeToTexture;
}

}  // namespace starboard