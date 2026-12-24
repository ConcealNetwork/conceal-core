// Copyright (c) 2012-2017 The Cryptonote developers
// Copyright (c) 2018-2023 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <System/ContextGroupTimeout.h>
#include <System/Event.h>
#include <System/InterruptedException.h>
#include <System/Ipv4Address.h>
#include <System/TcpConnection.h>
#include <System/TcpConnector.h>
#include <System/TcpListener.h>
#include <gtest/gtest.h>

using namespace platform_system;

namespace {

const Ipv4Address LISTEN_ADDRESS("127.0.0.1");
const uint16_t LISTEN_PORT = 6667;

std::chrono::milliseconds elapsedSince(std::chrono::high_resolution_clock::time_point begin) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::high_resolution_clock::now() - begin);
}

} // namespace

class ContextGroupTimeoutTest : public testing::Test {
public:
  ContextGroupTimeoutTest() : contextGroup(dispatcher), timer(dispatcher) {
  }

  Dispatcher dispatcher;
  ContextGroup contextGroup;
  Timer timer;
};

TEST_F(ContextGroupTimeoutTest, timeoutHappens) {
  auto begin = std::chrono::high_resolution_clock::now();
  ContextGroupTimeout groupTimeout(dispatcher, contextGroup, std::chrono::milliseconds(100));
  contextGroup.spawn([&] {
    EXPECT_THROW(Timer(dispatcher).sleep(std::chrono::milliseconds(200)), InterruptedException);
  });
  contextGroup.wait();
  ASSERT_GE(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::high_resolution_clock::now() - begin).count(), 50);
  ASSERT_TRUE((std::chrono::high_resolution_clock::now() - begin) < std::chrono::milliseconds(150));
}

TEST_F(ContextGroupTimeoutTest, timeoutSkipped) {
  auto begin = std::chrono::high_resolution_clock::now();
  {
    ContextGroupTimeout op(dispatcher, contextGroup, std::chrono::milliseconds(200));
    contextGroup.spawn([&] {
      EXPECT_NO_THROW(Timer(dispatcher).sleep(std::chrono::milliseconds(100)));
    });
    contextGroup.wait();
  }
  ASSERT_TRUE((std::chrono::high_resolution_clock::now() - begin) > std::chrono::milliseconds(50));
  ASSERT_TRUE((std::chrono::high_resolution_clock::now() - begin) < std::chrono::milliseconds(150));
}

TEST_F(ContextGroupTimeoutTest, noOperation) {
  ContextGroupTimeout op(dispatcher, contextGroup, std::chrono::milliseconds(100));
}

TEST_F(ContextGroupTimeoutTest, runWithTimeoutInterruptsProcedure) {
  bool interrupted = false;
  auto begin = std::chrono::high_resolution_clock::now();
  runWithTimeout(dispatcher, std::chrono::milliseconds(100), [&] {
    try {
      Timer(dispatcher).sleep(std::chrono::milliseconds(1000));
    } catch (InterruptedException&) {
      interrupted = true;
    }
  });

  ASSERT_TRUE(interrupted);
  ASSERT_GE(elapsedSince(begin).count(), 50);
  ASSERT_LT(elapsedSince(begin).count(), 500);
}

TEST_F(ContextGroupTimeoutTest, runWithTimeoutReturnsWhenProcedureFinishes) {
  bool finished = false;
  auto begin = std::chrono::high_resolution_clock::now();
  runWithTimeout(dispatcher, std::chrono::milliseconds(1000), [&] {
    Timer(dispatcher).sleep(std::chrono::milliseconds(50));
    finished = true;
  });

  ASSERT_TRUE(finished);
  ASSERT_LT(elapsedSince(begin).count(), 500);
}

TEST_F(ContextGroupTimeoutTest, runWithTimeoutDropsEscapingException) {
  bool reached = false;
  bool slept = false;
  auto begin = std::chrono::high_resolution_clock::now();
  runWithTimeout(dispatcher, std::chrono::milliseconds(100), [&] {
    reached = true;
    Timer(dispatcher).sleep(std::chrono::milliseconds(1000));
    slept = true;
  });

  ASSERT_TRUE(reached);
  ASSERT_FALSE(slept);
  ASSERT_LT(elapsedSince(begin).count(), 500);
}

TEST_F(ContextGroupTimeoutTest, runWithTimeoutLeavesEventUsable) {
  Event event(dispatcher);
  bool interrupted = false;
  runWithTimeout(dispatcher, std::chrono::milliseconds(50), [&] {
    try {
      event.wait();
    } catch (InterruptedException&) {
      interrupted = true;
    }
  });
  ASSERT_TRUE(interrupted);

  bool woke = false;
  contextGroup.spawn([&] {
    event.wait();
    woke = true;
  });
  contextGroup.spawn([&] { event.set(); });
  contextGroup.wait();
  ASSERT_TRUE(woke);
}

TEST_F(ContextGroupTimeoutTest, runWithTimeoutInterruptsSilentPeerRead) {
  TcpListener listener(dispatcher, LISTEN_ADDRESS, LISTEN_PORT);
  TcpConnection server;
  contextGroup.spawn([&] { server = listener.accept(); });

  TcpConnection client = TcpConnector(dispatcher).connect(LISTEN_ADDRESS, LISTEN_PORT);
  contextGroup.wait();

  bool interrupted = false;
  auto begin = std::chrono::high_resolution_clock::now();
  runWithTimeout(dispatcher, std::chrono::milliseconds(100), [&] {
    uint8_t byte = 0;
    try {
      client.read(&byte, 1);
    } catch (InterruptedException&) {
      interrupted = true;
    }
  });

  ASSERT_TRUE(interrupted);
  ASSERT_LT(elapsedSince(begin).count(), 500);
}
