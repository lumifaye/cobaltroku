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

#ifndef STARBOARD_ROKU_SHARED_WINDOW_INTERNAL_H_
#define STARBOARD_ROKU_SHARED_WINDOW_INTERNAL_H_

#include <cstdint>
#include <mutex>
#include <vector>

#include "starboard/shared/internal_only.h"
#include "starboard/window.h"

struct SbWindowPrivate {
  explicit SbWindowPrivate(const SbWindowSize& initial_size)
      : size(initial_size) {}

  SbWindowSize size;

  // The Roku SDK's native EGL window/surface handle. In the public port this
  // defaults to nullptr, which means EGL uses the default native window. A
  // Roku SDK integration can assign its native window handle here.
  void* native_window = nullptr;

  // Optional CPU framebuffer used by the software decode/render path. The
  // buffer is BGRA8888 and is allocated on demand.
  std::mutex frame_mutex;
  std::vector<uint8_t> frame_buffer;
};

#endif  // STARBOARD_ROKU_SHARED_WINDOW_INTERNAL_H_