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

#include <asm/types.h>
#include <errno.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <memory.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <cstring>
#include <memory>
#include <mutex>

#include "starboard/common/check_op.h"
#include "starboard/common/log.h"
#include "starboard/common/thread.h"
#include "starboard/common/thread_options.h"
#include "starboard/shared/starboard/application.h"
#include "starboard/system.h"

namespace {

// Reads pending network-interface messages from |netlink_fd| and updates
// |is_online_ptr| when an address is added or removed.
bool GetOnlineStatus(bool* is_online_ptr, int netlink_fd) {
  SB_DCHECK(is_online_ptr);

  struct sockaddr_nl sa;
  memset(&sa, 0, sizeof(sa));
  sa.nl_family = AF_NETLINK;
  sa.nl_groups = RTMGRP_IPV4_IFADDR;
  sa.nl_pid = getpid();
  int bind_result = bind(netlink_fd, (struct sockaddr*)&sa, sizeof(sa));
  SB_DCHECK_EQ(bind_result, 0);

  char buf[8192];
  struct iovec iov;
  iov.iov_base = buf;
  iov.iov_len = sizeof(buf);

  struct msghdr msg;
  memset(&msg, 0, sizeof(msg));
  msg.msg_name = &sa;
  msg.msg_namelen = sizeof(sa);
  msg.msg_iov = &iov;
  msg.msg_iovlen = 1;

  ssize_t status = recvmsg(netlink_fd, &msg, MSG_DONTWAIT);
  bool has_message = false;
  while (status >= 0) {
    SB_DCHECK_EQ(msg.msg_namelen, sizeof(sa));

    for (struct nlmsghdr* header = reinterpret_cast<struct nlmsghdr*>(buf);
         status >= static_cast<ssize_t>(sizeof(*header));) {
      int len = header->nlmsg_len;
      int payload_length = len - sizeof(*header);

      SB_DCHECK_GE(payload_length, 0);
      SB_DCHECK_LE(len, status);

      switch (header->nlmsg_type) {
        case RTM_DELADDR:
          *is_online_ptr = false;
          has_message = true;
          break;
        case RTM_NEWADDR:
          *is_online_ptr = true;
          has_message = true;
          break;
      }

      status -= NLMSG_ALIGN(len);
      header = reinterpret_cast<struct nlmsghdr*>(
          reinterpret_cast<char*>(header) + NLMSG_ALIGN(len));
    }
    status = recvmsg(netlink_fd, &msg, MSG_DONTWAIT);
  }

  return has_message;
}

class NetworkNotifier {
 public:
  static NetworkNotifier* GetInstance() {
    static NetworkNotifier* instance = new NetworkNotifier();
    return instance;
  }

  NetworkNotifier(const NetworkNotifier&) = delete;
  NetworkNotifier& operator=(const NetworkNotifier&) = delete;

  bool Initialize();
  static void* NotifierThreadEntry(void* context);

  bool is_online() const { return is_online_.load(); }
  void set_online(bool is_online) { is_online_.store(is_online); }

 private:
  NetworkNotifier() = default;
  ~NetworkNotifier() = default;

  std::unique_ptr<starboard::Thread> notifier_thread_;
  std::atomic_bool is_online_{true};
};

class NotifierThread : public starboard::Thread {
 public:
  explicit NotifierThread(NetworkNotifier* notifier)
      : starboard::Thread("NetworkNotifier",
                          starboard::ThreadOptions().SetPriority(
                              starboard::ThreadPriority::kLow)),
        notifier_(notifier) {}

  void Run() override { NetworkNotifier::NotifierThreadEntry(notifier_); }

 private:
  NetworkNotifier* notifier_;
};

bool NetworkNotifier::Initialize() {
  SB_CHECK(!notifier_thread_);

  notifier_thread_ = std::make_unique<NotifierThread>(this);
  notifier_thread_->Start();
  return true;
}

void* NetworkNotifier::NotifierThreadEntry(void* context) {
  auto* notifier = static_cast<NetworkNotifier*>(context);
  int netlink_fd = socket(AF_NETLINK, SOCK_RAW, NETLINK_ROUTE);
  bool is_online = true;
  for (;;) {
    if (GetOnlineStatus(&is_online, netlink_fd)) {
      notifier->set_online(is_online);
      auto* application = starboard::Application::Get();
      if (application) {
        if (is_online) {
          application->InjectOsNetworkConnectedEvent();
        } else {
          application->InjectOsNetworkDisconnectedEvent();
        }
      }
    }
    usleep(1000);
  }

  return nullptr;
}

}  // namespace

bool SbSystemNetworkIsDisconnected() {
  NetworkNotifier* notifier = NetworkNotifier::GetInstance();
  static std::once_flag initialize_once;
  std::call_once(initialize_once, [notifier] { notifier->Initialize(); });
  return !notifier->is_online();
}
