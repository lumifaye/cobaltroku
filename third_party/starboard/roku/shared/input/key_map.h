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

#ifndef STARBOARD_ROKU_SHARED_INPUT_KEY_MAP_H_
#define STARBOARD_ROKU_SHARED_INPUT_KEY_MAP_H_

#include <cstdint>

#include "starboard/input.h"
#include "starboard/key.h"

namespace starboard {
namespace roku {

// Maps a platform-independent Roku remote/key identifier to Starboard.
//
// Roku native key codes should be translated to these values in the Roku
// event adapter. The values match the Roku key names used in Roku OS:
// Up, Down, Left, Right, Select, Back, Home, Rev, Fwd, Play, Pause, Replay,
// Info, Search, VolumeUp, VolumeDown, VolumeMute, Power, ChannelUp,
// ChannelDown, and the color keys.
SbKey MapRokuKeyToSbKey(int roku_key);
SbKeyModifiers MapRokuModifiers(uint32_t roku_modifiers);

// Creates and injects a Starboard input event into the application event
// queue. This is intended to be called by the Roku native input callback.
void InjectRokuKey(SbWindow window,
                   int roku_key,
                   SbInputEventType type,
                   uint32_t roku_modifiers,
                   int device_id);

}  // namespace roku
}  // namespace starboard

#endif  // STARBOARD_ROKU_SHARED_INPUT_KEY_MAP_H_