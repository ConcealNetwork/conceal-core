// Copyright (c) 2011-2017 The Cryptonote developers
// Copyright (c) 2017-2018 The Circle Foundation & Conceal Devs
// Copyright (c) 2018-2023 Conceal Network & Conceal Devs
//
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "ContextGroupTimeout.h"
#include <System/InterruptedException.h>

using namespace platform_system;

ContextGroupTimeout::ContextGroupTimeout(Dispatcher& dispatcher, ContextGroup& contextGroup, std::chrono::nanoseconds timeout) :
  workingContextGroup(dispatcher),
  timeoutTimer(dispatcher) {
  workingContextGroup.spawn([&, timeout] {
    try {
      timeoutTimer.sleep(timeout);
      contextGroup.interrupt();
    } catch (InterruptedException&) {
    }
  });
}

void platform_system::runWithTimeout(Dispatcher& dispatcher, std::chrono::nanoseconds timeout,
                                     std::function<void()>&& procedure) {
  ContextGroup group(dispatcher);
  ContextGroupTimeout groupTimeout(dispatcher, group, timeout);
  group.spawn(std::move(procedure));
  group.wait();
}
