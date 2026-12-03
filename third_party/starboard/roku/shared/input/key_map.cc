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

#include "third_party/starboard/roku/shared/input/key_map.h"

#include <cmath>
#include <cstring>

#include "starboard/common/log.h"
#include "starboard/input.h"
#include "starboard/shared/starboard/application.h"
#include "third_party/starboard/roku/shared/application_roku.h"

namespace starboard {
namespace roku {
namespace {

// Public Roku key identifiers. These are deliberately independent from any
// private Roku SDK header so the mapping remains compilable in this tree.
enum RokuKey {
  kRokuKeyUp = 0,
  kRokuKeyDown,
  kRokuKeyLeft,
  kRokuKeyRight,
  kRokuKeySelect,
  kRokuKeyBack,
  kRokuKeyHome,
  kRokuKeyRewind,
  kRokuKeyFastForward,
  kRokuKeyPlay,
  kRokuKeyPause,
  kRokuKeyPlayPause,
  kRokuKeyInstantReplay,
  kRokuKeyInfo,
  kRokuKeySearch,
  kRokuKeyVolumeUp,
  kRokuKeyVolumeDown,
  kRokuKeyVolumeMute,
  kRokuKeyPower,
  kRokuKeyChannelUp,
  kRokuKeyChannelDown,
  kRokuKeyRed,
  kRokuKeyGreen,
  kRokuKeyYellow,
  kRokuKeyBlue,
  kRokuKey0,
  kRokuKey1,
  kRokuKey2,
  kRokuKey3,
  kRokuKey4,
  kRokuKey5,
  kRokuKey6,
  kRokuKey7,
  kRokuKey8,
  kRokuKey9,
};

enum RokuModifier {
  kRokuModifierNone = 0,
  kRokuModifierShift = 1 << 0,
  kRokuModifierControl = 1 << 1,
  kRokuModifierAlt = 1 << 2,
  kRokuModifierMeta = 1 << 3,
};

}  // namespace

SbKey MapRokuKeyToSbKey(int roku_key) {
  switch (roku_key) {
    case kRokuKeyUp: return kSbKeyUp;
    case kRokuKeyDown: return kSbKeyDown;
    case kRokuKeyLeft: return kSbKeyLeft;
    case kRokuKeyRight: return kSbKeyRight;
    case kRokuKeySelect: return kSbKeyReturn;
    case kRokuKeyBack: return kSbKeyEscape;
    case kRokuKeyHome: return kSbKeyBrowserHome;
    case kRokuKeyRewind: return kSbKeyMediaRewind;
    case kRokuKeyFastForward: return kSbKeyMediaFastForward;
    case kRokuKeyPlay: return kSbKeyPlay;
    case kRokuKeyPause: return kSbKeyPause;
    case kRokuKeyPlayPause: return kSbKeyMediaPlayPause;
    case kRokuKeyInstantReplay: return kSbKeyInstantReplay;
    case kRokuKeyInfo: return kSbKeyInfo;
    case kRokuKeySearch: return kSbKeyBrowserSearch;
    case kRokuKeyVolumeUp: return kSbKeyVolumeUp;
    case kRokuKeyVolumeDown: return kSbKeyVolumeDown;
    case kRokuKeyVolumeMute: return kSbKeyVolumeMute;
    case kRokuKeyPower: return kSbKeyPower;
    case kRokuKeyChannelUp: return kSbKeyChannelUp;
    case kRokuKeyChannelDown: return kSbKeyChannelDown;
    case kRokuKeyRed: return kSbKeyRed;
    case kRokuKeyGreen: return kSbKeyGreen;
    case kRokuKeyYellow: return kSbKeyYellow;
    case kRokuKeyBlue: return kSbKeyBlue;
    case kRokuKey0: return kSbKey0;
    case kRokuKey1: return kSbKey1;
    case kRokuKey2: return kSbKey2;
    case kRokuKey3: return kSbKey3;
    case kRokuKey4: return kSbKey4;
    case kRokuKey5: return kSbKey5;
    case kRokuKey6: return kSbKey6;
    case kRokuKey7: return kSbKey7;
    case kRokuKey8: return kSbKey8;
    case kRokuKey9: return kSbKey9;
    default:
      SB_LOG(WARNING) << "Unknown Roku key " << roku_key;
      return kSbKeyUnknown;
  }
}

SbKeyModifiers MapRokuModifiers(uint32_t roku_modifiers) {
  unsigned int modifiers = kSbKeyModifiersNone;
  if (roku_modifiers & kRokuModifierShift) {
    modifiers |= kSbKeyModifiersShift;
  }
  if (roku_modifiers & kRokuModifierControl) {
    modifiers |= kSbKeyModifiersCtrl;
  }
  if (roku_modifiers & kRokuModifierAlt) {
    modifiers |= kSbKeyModifiersAlt;
  }
  if (roku_modifiers & kRokuModifierMeta) {
    modifiers |= kSbKeyModifiersMeta;
  }
  return static_cast<SbKeyModifiers>(modifiers);
}

void InjectRokuKey(SbWindow window,
                   int roku_key,
                   SbInputEventType type,
                   uint32_t roku_modifiers,
                   int device_id) {
  SbInputData* data = new SbInputData;
  std::memset(data, 0, sizeof(*data));
  data->window = window;
  data->type = type;
  data->device_type = kSbInputDeviceTypeRemote;
  data->device_id = device_id;
  data->key = MapRokuKeyToSbKey(roku_key);
  data->key_modifiers = MapRokuModifiers(roku_modifiers);
  data->position.x = 0.0f;
  data->position.y = 0.0f;
  // Roku remote/key events do not report pointer pressure or tilt. The
  // Starboard input contract requires NaN for unreported values.
  data->pressure = NAN;
  data->size.x = 0.0f;
  data->size.y = 0.0f;
  data->tilt.x = NAN;
  data->tilt.y = NAN;

  ApplicationRoku::Get()->InjectInput(data);
}

}  // namespace roku
}  // namespace starboard