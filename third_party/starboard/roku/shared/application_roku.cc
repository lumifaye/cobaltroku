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

#include "third_party/starboard/roku/shared/application_roku.h"

#include <chrono>
#include <utility>

#include "starboard/common/log.h"
#include "starboard/event.h"
#include "starboard/shared/starboard/audio_sink/audio_sink_internal.h"

namespace starboard {
namespace roku {

ApplicationRoku::ApplicationRoku(
    SbEventHandleCallback sb_event_handle_callback)
    : QueueApplication(sb_event_handle_callback) {}

ApplicationRoku::~ApplicationRoku() = default;

void ApplicationRoku::Initialize() {
  SbAudioSinkImpl::Initialize();
}

void ApplicationRoku::Teardown() {
  SbAudioSinkImpl::TearDown();
}

bool ApplicationRoku::MayHaveSystemEvents() {
  return true;
}

Application::Event* ApplicationRoku::PollNextSystemEvent() {
  return nullptr;
}

Application::Event* ApplicationRoku::WaitForSystemEventWithTimeout(
    int64_t timeout_usec) {
  std::unique_lock lock(system_event_mutex_);
  const auto wake_predicate = [this] {
    const bool pending = wake_pending_;
    wake_pending_ = false;
    return pending;
  };
  if (timeout_usec <= 0) {
    system_event_condition_.wait_for(lock, std::chrono::microseconds(0),
                                     wake_predicate);
  } else {
    system_event_condition_.wait_for(
        lock, std::chrono::microseconds(timeout_usec), wake_predicate);
  }
  return nullptr;
}

void ApplicationRoku::WakeSystemEventWait() {
  {
    // Changing the predicate under the same mutex as the waiter ensures that a
    // wakeup cannot slip between the predicate check and going to sleep.
    std::lock_guard lock(system_event_mutex_);
    wake_pending_ = true;
  }
  system_event_condition_.notify_one();
}

void ApplicationRoku::InjectInput(SbInputData* input_data) {
  Inject(new Event(kSbEventTypeInput, input_data,
                   &Application::DeleteDestructor<SbInputData>));
}

}  // namespace roku
}  // namespace starboard