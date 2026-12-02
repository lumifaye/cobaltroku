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
#include "starboard/window.h"
// clang-format on

#include <cstdlib>
#include <cstring>

#include "starboard/common/log.h"
#include "third_party/starboard/roku/shared/window_internal.h"

namespace {

constexpr int kDefaultWidth = 1920;
constexpr int kDefaultHeight = 1080;

int GetEnvironmentInt(const char* name, int default_value) {
  const char* value = std::getenv(name);
  if (!value || !value[0]) {
    return default_value;
  }
  char* end = nullptr;
  long parsed = std::strtol(value, &end, 10);
  if (!end || *end || parsed <= 0 || parsed > 16384) {
    return default_value;
  }
  return static_cast<int>(parsed);
}

}  // namespace

void SbWindowSetDefaultOptions(SbWindowOptions* options) {
  if (!options) {
    return;
  }
  std::memset(options, 0, sizeof(*options));
  options->size.width = GetEnvironmentInt("ROKU_WINDOW_WIDTH", kDefaultWidth);
  options->size.height =
      GetEnvironmentInt("ROKU_WINDOW_HEIGHT", kDefaultHeight);
  options->size.video_pixel_ratio = 1.0f;
  options->windowed = false;
  options->name = "Cobalt";
}

SbWindow SbWindowCreate(const SbWindowOptions* options) {
  SbWindowOptions default_options;
  if (!options) {
    SbWindowSetDefaultOptions(&default_options);
    options = &default_options;
  }
  if (options->size.width <= 0 || options->size.height <= 0) {
    return kSbWindowInvalid;
  }

  SbWindowSize size = options->size;
  size.video_pixel_ratio =
      size.video_pixel_ratio > 0.0f ? size.video_pixel_ratio : 1.0f;
  return new SbWindowPrivate(size);
}

bool SbWindowDestroy(SbWindow window) {
  if (!SbWindowIsValid(window)) {
    return false;
  }
  delete window;
  return true;
}

bool SbWindowGetSize(SbWindow window, SbWindowSize* size) {
  if (!SbWindowIsValid(window) || !size) {
    return false;
  }
  *size = window->size;
  return true;
}

void* SbWindowGetPlatformHandle(SbWindow window) {
  if (!SbWindowIsValid(window)) {
    return nullptr;
  }
  return window->native_window;
}

float SbWindowGetDiagonalSizeInInches(SbWindow window) {
  // Roku does not expose a physical display size through the public port.
  return 0.0f;
}