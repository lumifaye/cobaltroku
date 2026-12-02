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
#include "starboard/system.h"
// clang-format on

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "starboard/common/log.h"
#include "starboard/common/string.h"
#include "starboard/configuration_constants.h"
#include "starboard/shared/starboard/get_home_directory.h"

namespace {

using starboard::GetHomeDirectory;

const int kPathSize = kSbFileMaxPath;

bool EnsureDirectory(const char* path) {
  struct stat info;
  return mkdir(path, 0700) == 0 ||
         (stat(path, &info) == 0 && S_ISDIR(info.st_mode));
}

bool AppendPath(char* path, const char* suffix) {
  if (starboard::strlcat(path, suffix, kPathSize) >= kPathSize) {
    return false;
  }
  return true;
}

bool GetHomeSubdirectory(const char* leaf, char* out_path) {
  std::vector<char> home(kPathSize + 1, 0);
  if (!GetHomeDirectory(home.data(), kPathSize)) {
    return false;
  }
  int written = std::snprintf(out_path, kPathSize, "%s/%s", home.data(), leaf);
  if (written < 0 || written >= kPathSize) {
    return false;
  }
  return EnsureDirectory(out_path);
}

bool GetExecutablePath(char* out_path, int path_size) {
  if (path_size < 1) {
    return false;
  }
  std::vector<char> path(kPathSize + 1, 0);
  ssize_t bytes_read =
      readlink("/proc/self/exe", path.data(), kPathSize);
  if (bytes_read < 1) {
    return false;
  }
  if (bytes_read >= path_size) {
    return false;
  }
  path[bytes_read] = '\0';
  starboard::strlcpy(out_path, path.data(), path_size);
  return true;
}

bool GetExecutableDirectory(char* out_path, int path_size) {
  if (!GetExecutablePath(out_path, path_size)) {
    return false;
  }
  char* last_slash = std::strrchr(out_path, '/');
  if (!last_slash) {
    return false;
  }
  *last_slash = '\0';
  return true;
}

}  // namespace

bool SbSystemGetPath(SbSystemPathId path_id, char* out_path, int path_size) {
  if (!out_path || path_size < 2) {
    return false;
  }

  // The Starboard contract requires that |out_path| is not modified when the
  // function returns false, so always build the result in a temporary buffer.
  std::vector<char> path(kPathSize + 1, 0);
  bool success = false;

  switch (path_id) {
    case kSbSystemPathContentDirectory:
      success = GetExecutableDirectory(path.data(), kPathSize);
      break;

    case kSbSystemPathCacheDirectory:
      success = GetHomeSubdirectory(".roku_cache", path.data());
      break;

    case kSbSystemPathDebugOutputDirectory:
      success = GetHomeSubdirectory(".roku_logs", path.data());
      break;

    case kSbSystemPathTempDirectory: {
      // An IDK SquashFS image is read-only. Use the environment's writable
      // temporary directory, not a subdirectory of the executable.
      const char* tmp = std::getenv("TMPDIR");
      if (!tmp || tmp[0] == '\0') {
        tmp = "/tmp";
      }
      success = starboard::strlcpy(path.data(), tmp, kPathSize) < kPathSize &&
                access(path.data(), W_OK | X_OK) == 0;
      break;
    }

    case kSbSystemPathExecutableFile:
      success = GetExecutablePath(path.data(), kPathSize);
      break;

    case kSbSystemPathFontDirectory:
    case kSbSystemPathFontConfigurationDirectory:
      success = GetExecutableDirectory(path.data(), kPathSize) &&
                AppendPath(path.data(), "/fonts");
      break;

    case kSbSystemPathStorageDirectory:
      success = GetHomeSubdirectory(".roku_storage", path.data());
      break;

    case kSbSystemPathFilesDirectory:
      success = GetHomeSubdirectory(".roku_files", path.data());
      break;

    default:
      SB_LOG(WARNING) << "Unsupported SbSystemPathId " << path_id;
      return false;
  }

  if (!success) {
    return false;
  }

  size_t length = std::strlen(path.data());
  if (length == 0 || length >= static_cast<size_t>(path_size)) {
    return false;
  }
  std::memcpy(out_path, path.data(), length + 1);
  return true;
}
