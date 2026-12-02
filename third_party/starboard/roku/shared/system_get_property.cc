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

#include <cstdlib>
#include <cstring>

#include "starboard/common/log.h"
#include "starboard/common/string.h"

namespace {

const char* GetEnvironment(const char* name) {
  const char* value = std::getenv(name);
  return value && value[0] ? value : nullptr;
}

bool CopyProperty(const char* value, char* out_value, int value_length) {
  if (!out_value || value_length < 1) {
    return false;
  }
  if (!value) {
    value = "";
  }

  // The Starboard contract requires that |out_value| is not modified when
  // the value does not fit.
  int required = static_cast<int>(std::strlen(value)) + 1;
  if (required > value_length) {
    return false;
  }
  std::memcpy(out_value, value, required);
  return true;
}

const char* GetPropertyName(SbSystemPropertyId property_id) {
  switch (property_id) {
    case kSbSystemPropertyCertificationScope:
      return "roku.certification_scope";
    case kSbSystemPropertyChipsetModelNumber:
      return "roku.chipset_model";
    case kSbSystemPropertyFirmwareVersion:
      return "roku.firmware_version";
    case kSbSystemPropertyFriendlyName:
      return "roku.friendly_name";
    case kSbSystemPropertyManufacturerName:
      return "roku.brand_name";
    case kSbSystemPropertyModelName:
      return "roku.model_name";
    case kSbSystemPropertyModelYear:
      return "roku.model_year";
    case kSbSystemPropertySystemIntegratorName:
      return "roku.system_integrator";
    case kSbSystemPropertyPlatformName:
      return "roku.platform_name";
    case kSbSystemPropertySpeechApiKey:
      return "roku.speech_api_key";
    case kSbSystemPropertyUserAgentAuxField:
      return "roku.user_agent_aux";
    case kSbSystemPropertyAdvertisingId:
      return "roku.advertising_id";
    case kSbSystemPropertyLimitAdTracking:
      return "roku.limit_ad_tracking";
    case kSbSystemPropertyDeviceType:
      return "roku.device_type";
  }
  return nullptr;
}

const char* GetPropertyDefault(SbSystemPropertyId property_id) {
  switch (property_id) {
    case kSbSystemPropertyCertificationScope:
      return "roku";
    case kSbSystemPropertyChipsetModelNumber:
      return "unknown";
    case kSbSystemPropertyFirmwareVersion:
      return "0.0.0";
    case kSbSystemPropertyFriendlyName:
      return "Roku";
    case kSbSystemPropertyManufacturerName:
      return "Roku";
    case kSbSystemPropertyModelName:
      return "Roku";
    case kSbSystemPropertyModelYear:
      return "2024";
    case kSbSystemPropertySystemIntegratorName:
      return "Roku";
    case kSbSystemPropertyPlatformName:
      return "RokuOS";
    case kSbSystemPropertySpeechApiKey:
      return "";
    case kSbSystemPropertyUserAgentAuxField:
      return "";
    case kSbSystemPropertyAdvertisingId:
      return "";
    case kSbSystemPropertyLimitAdTracking:
      return "0";
    case kSbSystemPropertyDeviceType:
      return "OTT";
  }
  return nullptr;
}

}  // namespace

bool SbSystemGetProperty(SbSystemPropertyId property_id,
                         char* out_value,
                         int value_length) {
  if (property_id == kSbSystemPropertyDeviceType) {
    // Roku players and TVs are over-the-top streaming devices.
    const char* value = GetEnvironment("ROKU_DEVICE_TYPE");
    return CopyProperty(value ? value : "OTT", out_value, value_length);
  }

  const char* name = GetPropertyName(property_id);
  if (!name) {
    SB_LOG(WARNING) << "Unknown system property " << property_id;
    return false;
  }

  const char* value = GetEnvironment(name);
  if (!value) {
    value = GetPropertyDefault(property_id);
  }
  return CopyProperty(value, out_value, value_length);
}
