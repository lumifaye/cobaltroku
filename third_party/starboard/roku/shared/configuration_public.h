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

// This header provides shared settings across all Roku OS binary variants.
// Other source files should include the generic "starboard/configuration.h".

#ifndef STARBOARD_ROKU_SHARED_CONFIGURATION_PUBLIC_H_
#define STARBOARD_ROKU_SHARED_CONFIGURATION_PUBLIC_H_

// --- System Header Configuration -------------------------------------------

// Whether the current platform provides the standard header sys/types.h.
#define SB_HAS_SYS_TYPES_H 1

// Type detection for wchar_t.
#if defined(__WCHAR_MAX__) && \
    (__WCHAR_MAX__ == 0x7fffffff || __WCHAR_MAX__ == 0xffffffff)
#define SB_IS_WCHAR_T_UTF32 1
#elif defined(__WCHAR_MAX__) && \
    (__WCHAR_MAX__ == 0x7fff || __WCHAR_MAX__ == 0xffff)
#define SB_IS_WCHAR_T_UTF16 1
#endif

// Chrome only defines this for ARMEL.
#if defined(__ARMEL__)
// Chrome has an exclusion for iOS here, we should too when we support iOS.
#define SB_IS_WCHAR_T_UNSIGNED 1
#endif

// --- Compiler Configuration ------------------------------------------------

// Roku builds use Clang or a GCC-compatible SDK compiler, for which
// starboard/configuration.h supplies the C inline/export annotations.

// --- Extensions Configuration ----------------------------------------------

// Roku OS provides the standard C++ unordered containers.
#define SB_HAS_STD_UNORDERED_HASH 1
#define SB_HAS_LONG_LONG_HASH 0
#define SB_HAS_STRING_HASH 0
#define SB_HAS_HASH_USING 0
#define SB_HAS_HASH_VALUE 0
#define SB_HAS_HASH_WARNING 1
#define SB_HASH_MAP_INCLUDE <ext/hash_map>
#define SB_HASH_NAMESPACE __gnu_cxx
#define SB_HASH_SET_INCLUDE <ext/hash_set>
#define SB_VA_COPY(dest, source) va_copy(dest, source)

// --- Filesystem Configuration ----------------------------------------------

#undef SB_HAS_QUIRK_FILESYSTEM_ZERO_FILEINFO_TIME
#undef SB_HAS_QUIRK_FILESYSTEM_COARSE_ACCESS_TIME
#undef SB_HAS_QUIRK_HASH_FILE_NAME

// --- Graphics Configuration ------------------------------------------------

// The reference Roku port renders through EGL/GLES2 and does not expose the
// Starboard blitter API.
#define SB_HAS_BLITTER 0
#define SB_HAS_BILINEAR_FILTERING_SUPPORT 1
#define SB_HAS_NV12_TEXTURE_SUPPORT 0
#undef SB_MUST_FREQUENTLY_FLIP_DISPLAY_BUFFER

// --- Media Configuration ---------------------------------------------------

#undef SB_HAS_QUIRK_SEEK_TO_KEYFRAME

// The reference audio sink supports signed 16-bit integer samples.
#define SB_HAS_QUIRK_SUPPORT_INT16_AUDIO_SAMPLES 1

// Clang/GCC provide the ffs intrinsic.
#undef SB_HAS_QUIRK_NO_FFS

// Audio frames are consumed synchronously by the reference sink.
#define SB_HAS_ASYNC_AUDIO_FRAMES_REPORTING 0

// Use the default stack size for media threads.
#define SB_MEDIA_THREAD_STACK_SIZE 0U

// Decoders accept the shared software-decoder alignment baseline.
#define SB_MEDIA_BUFFER_ALIGNMENT 128U

// --- Memory Configuration --------------------------------------------------

#define SB_HAS_MMAP 1
#define SB_CAN_MAP_EXECUTABLE_MEMORY 1
#define SB_HAS_VIRTUAL_REGIONS 0

// --- Network Configuration -------------------------------------------------

#define SB_NETWORK_IO_BUFFER_ALIGNMENT 16
#define SB_HAS_IPV6 1
#define SB_HAS_PIPE 1

// --- Timing API ------------------------------------------------------------

#define SB_HAS_TIME_THREAD_NOW 1

// --- Platform Specific Audits ----------------------------------------------

#if !defined(__GNUC__)
#error "Roku builds require a GCC-compatible compiler."
#endif

#define SB_PLATFORM_FRIENDLY_NAME "Roku"
#define SB_PLATFORM_OPERATOR_NAME "Roku"
#define SB_PLATFORM_MODEL_YEAR 2026
#define SB_PLATFORM_MODEL_NAME "Roku"
#define SB_PLATFORM_FIRMWARE_VERSION_STRING "1.0.0"

#endif  // STARBOARD_ROKU_SHARED_CONFIGURATION_PUBLIC_H_
