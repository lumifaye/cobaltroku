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

#include "starboard/configuration_constants.h"

// Roku OS exposes a POSIX-like filesystem.
const int32_t kSbFileMaxName = 255;
const uint32_t kSbFileMaxPath = 4096;
const char kSbFileSepChar = '/';
const char* kSbFileSepString = "/";

// Conservative baseline limits. Raise after certification of the hardware
// media pipeline.
const uint32_t kSbMediaMaxAudioBitrateInBitsPerSecond = 40 * 1024 * 1024;
const uint32_t kSbMediaMaxVideoBitrateInBitsPerSecond = 200 * 1024 * 1024;

const size_t kSbMemoryPageSize = 4096;
const uint32_t kSbMaxThreads = 90;
const uint32_t kSbMaxSystemPathCacheDirectorySize = 64 << 20;  // 64 MiB

SB_EXPORT extern const bool kSbCanMapExecutableMemory = true;