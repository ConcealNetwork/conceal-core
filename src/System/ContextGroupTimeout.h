// Copyright (c) 2011-2017 The Cryptonote developers
// Copyright (c) 2017-2018 The Circle Foundation & Conceal Devs
// Copyright (c) 2018-2023 Conceal Network & Conceal Devs
//
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#pragma once
#include <System/ContextGroup.h>
#include <System/Timer.h>
#include <chrono>
#include <functional>

namespace platform_system {

class ContextGroupTimeout {
public: 
  ContextGroupTimeout(Dispatcher&, ContextGroup&, std::chrono::nanoseconds);

private: 
  Timer timeoutTimer;
  ContextGroup workingContextGroup;
};

// Exceptions escaping the procedure, including InterruptedException on timeout, are dropped;
// the procedure reports its own outcome.
void runWithTimeout(Dispatcher& dispatcher, std::chrono::nanoseconds timeout,
                    std::function<void()>&& procedure);
}
