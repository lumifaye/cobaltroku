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

#ifndef STARBOARD_ROKU_SHARED_APPLICATION_ROKU_H_
#define STARBOARD_ROKU_SHARED_APPLICATION_ROKU_H_

#include <atomic>
#include <condition_variable>
#include <mutex>

#include "starboard/event.h"
#include "starboard/input.h"
#include "starboard/shared/internal_only.h"
#include "starboard/shared/starboard/queue_application.h"

namespace starboard {
namespace roku {

// Queue-based application for Roku OS.
//
// The Roku native event source (lifecycle, input, network, and system
// callbacks) should call Inject() with the corresponding Starboard events.
// The default implementation waits on a condition variable, which makes it
// suitable for headless/NPLB builds and for SDK integrations that deliver
// events from a separate Roku callback thread.
class ApplicationRoku : public QueueApplication {
 public:
  explicit ApplicationRoku(SbEventHandleCallback sb_event_handle_callback);
  ~ApplicationRoku() override;

  static ApplicationRoku* Get() {
    return static_cast<ApplicationRoku*>(Application::Get());
  }

  // Injects an input event from the Roku native input callback.
  void InjectInput(SbInputData* input_data);

 protected:
  void Initialize() override;
  void Teardown() override;

  bool MayHaveSystemEvents() override;
  Event* PollNextSystemEvent() override;
  Event* WaitForSystemEventWithTimeout(int64_t timeout_usec) override;
  void WakeSystemEventWait() override;

 private:
  // Signaled by WakeSystemEventWait(). Guarded by |system_event_mutex_| so
  // that a wakeup that races with entering the wait is not lost.
  bool wake_pending_ = false;
  std::mutex system_event_mutex_;
  std::condition_variable system_event_condition_;
};

}  // namespace roku
}  // namespace starboard

#endif  // STARBOARD_ROKU_SHARED_APPLICATION_ROKU_H_