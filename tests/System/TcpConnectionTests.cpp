// Copyright (c) 2012-2017 The Cryptonote developers
// Copyright (c) 2018-2027 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <chrono>
#include <istream>
#include <string>

#include <System/Context.h>
#include <System/Dispatcher.h>
#include <System/ContextGroup.h>
#include <System/Event.h>
#include <System/InterruptedException.h>
#include <System/Ipv4Address.h>
#include <System/TcpConnection.h>
#include <System/TcpConnector.h>
#include <System/TcpListener.h>
#include <System/TcpStream.h>
#include <System/Timer.h>
#include <gtest/gtest.h>

#ifdef __linux__
#include <arpa/inet.h>
#include <linux/net_tstamp.h>
#include <netinet/in.h>
#include <sys/socket.h>
#endif

using namespace platform_system;

namespace {

const Ipv4Address LISTEN_ADDRESS("127.0.0.1");
const uint16_t LISTEN_PORT = 6666;

void fillRandomBuf(std::vector<uint8_t>& buf) {
  for (size_t i = 0; i < buf.size(); ++i) {
    buf[i] = static_cast<uint8_t>(rand() & 0xff);
  }
}

void fillRandomString(std::string& buf) {
  for (size_t i = 0; i < buf.size(); ++i) {
    buf[i] = static_cast<uint8_t>(rand() & 0xff);
  }
}

std::string removePort(const std::string& address) {
  size_t colonPosition = address.rfind(':');
  if (colonPosition == std::string::npos) {
    throw std::runtime_error("removePort");
  }

  return address.substr(0, colonPosition);
}

#ifdef __linux__
// Finds the accepted socket by its two ports, because TcpConnection does not expose it.
int findAcceptedSocket(uint16_t peerPort) {
  for (int fd = 0; fd < 1024; ++fd) {
    sockaddr_in local = {};
    sockaddr_in peer = {};
    socklen_t localSize = sizeof(local);
    socklen_t peerSize = sizeof(peer);
    if (getsockname(fd, reinterpret_cast<sockaddr*>(&local), &localSize) == 0 &&
        getpeername(fd, reinterpret_cast<sockaddr*>(&peer), &peerSize) == 0 &&
        local.sin_family == AF_INET && ntohs(local.sin_port) == LISTEN_PORT &&
        ntohs(peer.sin_port) == peerPort) {
      return fd;
    }
  }

  return -1;
}
#endif

}

class TcpConnectionTests : public testing::Test {
public:
  TcpConnectionTests() : listener(dispatcher, LISTEN_ADDRESS, LISTEN_PORT), contextGroup(dispatcher) {
  }

  void connect() {
    connection1 = TcpConnector(dispatcher).connect(LISTEN_ADDRESS, LISTEN_PORT);
    connection2 = listener.accept();
  }

protected:
  Dispatcher dispatcher;
  TcpListener listener;
  TcpConnection connection1;
  TcpConnection connection2;
  ContextGroup contextGroup;
};

TEST_F(TcpConnectionTests, sendAndClose) {
  connect();
  ASSERT_EQ(LISTEN_ADDRESS, connection1.getPeerAddressAndPort().first);
  ASSERT_EQ(LISTEN_ADDRESS, connection2.getPeerAddressAndPort().first);
  connection1.write(reinterpret_cast<const uint8_t*>("Test"), 4);
  uint8_t data[1024];
  size_t size = connection2.read(data, 1024);
  ASSERT_EQ(4, size);
  ASSERT_EQ(0, memcmp(data, "Test", 4));
  connection1 = TcpConnection();
  size = connection2.read(data, 1024);
  ASSERT_EQ(0, size);
}

TEST_F(TcpConnectionTests, stoppedState) {
  connect();
  bool stopped = false;
  contextGroup.spawn([&] {
    try {
      uint8_t data[1024];
      connection1.read(data, 1024);
    } catch (InterruptedException&) {
      stopped = true;
    }

    ASSERT_TRUE(stopped);
    contextGroup.interrupt();
    stopped = false;
    try {
      connection1.write(reinterpret_cast<const uint8_t*>("Test"), 4);
    } catch (InterruptedException&) {
      stopped = true;
    }
  });
  contextGroup.interrupt();
  contextGroup.wait();

  ASSERT_TRUE(stopped);
}

TEST_F(TcpConnectionTests, interruptRead) {
  connect();
  contextGroup.spawn([&]() {
    Timer(dispatcher).sleep(std::chrono::milliseconds(10));
    contextGroup.interrupt();
  });

  bool stopped = false;
  contextGroup.spawn([&]() {
    try {
      uint8_t data[1024];
      connection1.read(data, 1024);
    } catch (InterruptedException &) {
      stopped = true;
    }
  });

  contextGroup.wait();
  ASSERT_TRUE(stopped);
}

TEST_F(TcpConnectionTests, yieldWorksAfterIdlePeerCloses) {
  connect();
  // Closing a connection that still holds unread data makes it end with an error.
  connection2.write(reinterpret_cast<const uint8_t*>("Test"), 4);
  connection1 = TcpConnection();

  EXPECT_NO_THROW(dispatcher.yield());

  // The owner of the connection still sees the end, as an error or as a zero read.
  size_t size = 0;
  try {
    uint8_t data[1024];
    size = connection2.read(data, 1024);
  } catch (std::exception&) {
  }

  EXPECT_EQ(0, size);
}

TEST_F(TcpConnectionTests, yieldWorksAfterInterruptedReadAndPeerCloses) {
  connect();
  bool stopped = false;
  contextGroup.spawn([&] {
    try {
      uint8_t data[1024];
      connection2.read(data, 1024);
    } catch (InterruptedException&) {
      stopped = true;
    }
  });
  dispatcher.yield();
  contextGroup.interrupt();
  contextGroup.wait();
  ASSERT_TRUE(stopped);

  connection2.write(reinterpret_cast<const uint8_t*>("Test"), 4);
  connection1 = TcpConnection();

  EXPECT_NO_THROW(dispatcher.yield());
}

#ifdef __linux__
class TcpConnectionErrorEventTests : public TcpConnectionTests {
public:
  // From here on, sent data puts a timestamp in the error queue of connection2. That raises
  // EPOLLERR alone, without EPOLLIN, EPOLLOUT or EPOLLHUP.
  void raiseErrorEvent() {
    const int flags =
        SOF_TIMESTAMPING_TX_SOFTWARE | SOF_TIMESTAMPING_SOFTWARE | SOF_TIMESTAMPING_OPT_TSONLY;
    const int fd = findAcceptedSocket(connection2.getPeerAddressAndPort().second);
    ASSERT_NE(-1, fd);
    ASSERT_EQ(0, setsockopt(fd, SOL_SOCKET, SO_TIMESTAMPING, &flags, sizeof(flags)));
    connection2.write(reinterpret_cast<const uint8_t*>("Test"), 4);
  }

  void spawnReader() {
    contextGroup.spawn([&] {
      try {
        uint8_t data[1024];
        connection2.read(data, 1024);
      } catch (InterruptedException&) {
        timedOut = true;
      } catch (std::exception&) {
        readFailed = true;
      }
    });
    dispatcher.yield();
  }

  // Interrupts whatever still waits after one second, so a missed event fails instead of hanging.
  void waitWithTimeout() {
    Context<> timeout(dispatcher, [&] {
      Timer(dispatcher).sleep(std::chrono::seconds(1));
      contextGroup.interrupt();
    });
    contextGroup.wait();
  }

protected:
  bool readFailed = false;
  bool writeFailed = false;
  bool timedOut = false;
};

TEST_F(TcpConnectionErrorEventTests, yieldWakesWaitingRead) {
  connect();
  spawnReader();
  raiseErrorEvent();

  dispatcher.yield();
  EXPECT_TRUE(readFailed);

  waitWithTimeout();
  EXPECT_FALSE(timedOut);
}

TEST_F(TcpConnectionErrorEventTests, dispatchWakesWaitingRead) {
  connect();
  spawnReader();
  raiseErrorEvent();

  waitWithTimeout();
  EXPECT_TRUE(readFailed);
  EXPECT_FALSE(timedOut);
}

TEST_F(TcpConnectionErrorEventTests, wakesWaitingWriteThenWaitingRead) {
  connect();
  spawnReader();
  contextGroup.spawn([&] {
    raiseErrorEvent();
    try {
      const std::vector<uint8_t> data(1024 * 1024);
      for (;;) {
        connection2.write(data.data(), data.size());
      }
    } catch (InterruptedException&) {
      timedOut = true;
    } catch (std::exception&) {
      writeFailed = !readFailed;
    }
  });

  waitWithTimeout();
  EXPECT_TRUE(writeFailed);
  EXPECT_TRUE(readFailed);
  EXPECT_FALSE(timedOut);
}
#endif

class TcpConnectionReadWriteTests : public TcpConnectionTests {
public:
  // Reads one byte from connection2.
  void spawnReader() {
    readerGroup.spawn([&] {
      try {
        uint8_t data[1];
        received += connection2.read(data, sizeof(data));
      } catch (InterruptedException&) {
        readInterrupted = true;
      }
    });
  }

  // Sends more than the socket buffers hold, so the write has to wait for connection1 to read.
  void spawnWriter() {
    writerGroup.spawn([&] {
      try {
        const std::vector<uint8_t> data(TOTAL_SIZE);
        while (sent < TOTAL_SIZE) {
          sent += connection2.write(data.data(), TOTAL_SIZE - sent);
        }
      } catch (InterruptedException&) {
        writeInterrupted = true;
      }
    });
  }

  void sendByte() { connection1.write(reinterpret_cast<const uint8_t*>("x"), 1); }

  // Reads until connection2 has nothing more to send.
  void spawnDrain() {
    writerGroup.spawn([&] {
      try {
        std::vector<uint8_t> data(1024 * 1024);
        for (size_t drained = 0; drained < TOTAL_SIZE;) {
          drained += connection1.read(data.data(), data.size());
        }
      } catch (InterruptedException&) {
      }
    });
  }

  // Interrupts whatever still waits after five seconds, so a missed event fails instead of hanging.
  void waitWithTimeout() {
    Context<> timeout(dispatcher, [&] {
      Timer(dispatcher).sleep(std::chrono::seconds(5));
      timedOut = true;
      readerGroup.interrupt();
      writerGroup.interrupt();
    });
    readerGroup.wait();
    writerGroup.wait();
  }

protected:
  static const size_t TOTAL_SIZE = 32 * 1024 * 1024;
  ContextGroup readerGroup{dispatcher};
  ContextGroup writerGroup{dispatcher};
  size_t received = 0;
  size_t sent = 0;
  bool readInterrupted = false;
  bool writeInterrupted = false;
  bool timedOut = false;
};

const size_t TcpConnectionReadWriteTests::TOTAL_SIZE;

TEST_F(TcpConnectionReadWriteTests, writeStartsBeforeInterruptedReadResumes) {
  connect();
  spawnReader();
  dispatcher.yield();
  spawnWriter();
  readerGroup.interrupt();
  dispatcher.yield();
  ASSERT_TRUE(readInterrupted);
  ASSERT_LT(sent, TOTAL_SIZE);

  sendByte();
  dispatcher.yield();

  spawnDrain();
  waitWithTimeout();
  EXPECT_EQ(TOTAL_SIZE, sent);
  EXPECT_FALSE(timedOut);
}

TEST_F(TcpConnectionReadWriteTests, readStartsBeforeInterruptedWriteResumes) {
  connect();
  spawnWriter();
  dispatcher.yield();
  ASSERT_LT(sent, TOTAL_SIZE);
  spawnReader();
  writerGroup.interrupt();
  dispatcher.yield();
  ASSERT_TRUE(writeInterrupted);

  std::vector<uint8_t> data(1024 * 1024);
  for (size_t drained = 0; drained < sent;) {
    drained += connection1.read(data.data(), data.size());
  }

  dispatcher.yield();
  EXPECT_EQ(0, received);

  sendByte();
  waitWithTimeout();
  EXPECT_EQ(1, received);
  EXPECT_FALSE(timedOut);
}

TEST_F(TcpConnectionReadWriteTests, interruptedReadKeepsWaitingWrite) {
  connect();
  spawnReader();
  spawnWriter();
  dispatcher.yield();
  ASSERT_LT(sent, TOTAL_SIZE);
  readerGroup.interrupt();
  dispatcher.yield();
  ASSERT_TRUE(readInterrupted);

  spawnDrain();
  waitWithTimeout();
  EXPECT_EQ(TOTAL_SIZE, sent);
  EXPECT_FALSE(timedOut);
}

TEST_F(TcpConnectionReadWriteTests, interruptedWriteKeepsWaitingRead) {
  connect();
  spawnReader();
  spawnWriter();
  dispatcher.yield();
  ASSERT_LT(sent, TOTAL_SIZE);
  writerGroup.interrupt();
  dispatcher.yield();
  ASSERT_TRUE(writeInterrupted);

  sendByte();
  waitWithTimeout();
  EXPECT_EQ(1, received);
  EXPECT_FALSE(timedOut);
}

TEST_F(TcpConnectionReadWriteTests, readIsResumedOnce) {
  connect();
  spawnReader();
  dispatcher.yield();
  sendByte();

  // Order in the queue: the write, another yield, then the read that this yield wakes.
  spawnWriter();
  Context<> secondYield(dispatcher, [&] { dispatcher.yield(); });
  dispatcher.yield();

  spawnDrain();
  waitWithTimeout();
  EXPECT_EQ(1, received);
  EXPECT_EQ(TOTAL_SIZE, sent);
  EXPECT_FALSE(timedOut);
}

TEST_F(TcpConnectionTests, reuseWriteAfterInterrupt) {
  connect();
  contextGroup.spawn([&]() {
    Timer(dispatcher).sleep(std::chrono::milliseconds(10));
    contextGroup.interrupt();
  });

  bool stopped = false;
  contextGroup.spawn([&]() {
    try {
      uint8_t data[1024];
      connection1.read(data, 1024);
    } catch (InterruptedException &) {
      stopped = true;
    }
  });

  contextGroup.wait();
  ASSERT_TRUE(stopped);
  stopped = false;

  contextGroup.spawn([&]() {
    Timer(dispatcher).sleep(std::chrono::milliseconds(10));
    contextGroup.interrupt();
  });

  contextGroup.spawn([&] {
    try {
      uint8_t buff[1024];
      std::fill(std::begin(buff), std::end(buff), 0xff);
      connection1.write(buff, sizeof(buff)); // write smth
      connection1 = TcpConnection();         // close connection
    } catch (InterruptedException&) {
      stopped = true;
    }
  });

  contextGroup.spawn([&]() {
    try {
      uint8_t data[1024];
      connection2.read(data, 1024);
    } catch (InterruptedException &) {
      stopped = true;
    }
  });

  contextGroup.wait();
  ASSERT_TRUE(!stopped);
}

TEST_F(TcpConnectionTests, reuseReadAfterInterrupt) {
  connect();
  contextGroup.spawn([&]() {
    Timer(dispatcher).sleep(std::chrono::milliseconds(10));
    contextGroup.interrupt();
  });

  bool stopped = false;
  contextGroup.spawn([&]() {
    try {
      uint8_t data[1024];
      connection1.read(data, 1024);
    } catch (InterruptedException &) {
      stopped = true;
    }
  });

  contextGroup.wait();
  ASSERT_TRUE(stopped);
  stopped = false;

  contextGroup.spawn([&]() {
    Timer(dispatcher).sleep(std::chrono::milliseconds(10));
    contextGroup.interrupt();
  });

  contextGroup.spawn([&] {
    try {
      uint8_t buff[1024];
      std::fill(std::begin(buff), std::end(buff), 0xff);
      connection2.write(buff, sizeof(buff)); // write smth
      connection2 = TcpConnection();         // close connection
    } catch (InterruptedException&) {
      stopped = true;
    }
  });

  contextGroup.spawn([&]() {
    try {
      uint8_t data[1024];
      connection1.read(data, 1024);
    } catch (InterruptedException &) {
      stopped = true;
    }
  });

  contextGroup.wait();
  ASSERT_TRUE(!stopped);
}

TEST_F(TcpConnectionTests, sendBigChunk) {
  connect();
  
  const size_t bufsize =  15* 1024 * 1024; // 15MB
  std::vector<uint8_t> buf;
  buf.resize(bufsize);
  fillRandomBuf(buf);

  std::vector<uint8_t> incoming;
  Event readComplete(dispatcher);

  contextGroup.spawn([&]{
    uint8_t readBuf[1024];
    size_t readSize;
    while ((readSize = connection2.read(readBuf, sizeof(readBuf))) > 0) {
      incoming.insert(incoming.end(), readBuf, readBuf + readSize);
    }

    readComplete.set();
  });

  contextGroup.spawn([&]{
    uint8_t* bufPtr = &buf[0];
    size_t left = bufsize;
    while(left > 0) {
      auto transferred =  connection1.write(bufPtr, std::min(left, size_t(666)));
      left -= transferred;
      bufPtr += transferred;
    }

    connection1 = TcpConnection(); // close connection
  });

  readComplete.wait();

  ASSERT_EQ(bufsize, incoming.size());
  ASSERT_EQ(buf, incoming);
}

TEST_F(TcpConnectionTests, writeWhenReadWaiting) {
  connect();

  Event readStarted(dispatcher);
  Event readCompleted(dispatcher);
  Event writeCompleted(dispatcher);

  size_t writeSize = 0;
  bool readStopped = false;

  contextGroup.spawn([&]{
    try {
      uint8_t readBuf[1024];
      size_t readSize;
      readStarted.set();
      while ((readSize = connection2.read(readBuf, sizeof(readBuf))) > 0) {
      }
    } catch (InterruptedException&) {
      readStopped = true;
    }
    connection2 = TcpConnection();
    readCompleted.set();
  });

  readStarted.wait();

  contextGroup.spawn([&]{
    uint8_t writeBuf[1024];
    for (int i = 0; i < 100; ++i) {
      writeSize += connection2.write(writeBuf, sizeof(writeBuf));
    }
    //connection2.stop();
    contextGroup.interrupt();
    writeCompleted.set();
  });

  uint8_t readBuf[100];
  size_t readSize;
  size_t totalRead = 0;
  while ((readSize = connection1.read(readBuf, sizeof(readBuf))) > 0) {
    totalRead += readSize;
  }

  ASSERT_EQ(writeSize, totalRead);
  readCompleted.wait();
  ASSERT_TRUE(readStopped);
  writeCompleted.wait();
}

TEST_F(TcpConnectionTests, sendBigChunkThruTcpStream) {
  connect();
  const size_t bufsize = 15 * 1024 * 1024; // 15MB
  std::string buf;
  buf.resize(bufsize);
  fillRandomString(buf);

  std::string incoming;
  Event readComplete(dispatcher);

  contextGroup.spawn([&]{
    uint8_t readBuf[1024];
    size_t readSize;
    while ((readSize = connection2.read(readBuf, sizeof(readBuf))) > 0) {
      incoming.insert(incoming.end(), readBuf, readBuf + readSize);
    }

    readComplete.set();
  });


  contextGroup.spawn([&]{
    TcpStreambuf streambuf(connection1);
    std::iostream stream(&streambuf);

    stream << buf;
    stream.flush();

    connection1 = TcpConnection(); // close connection
  });

  readComplete.wait();

  ASSERT_EQ(bufsize, incoming.size());

  //ASSERT_EQ(buf, incoming); 
  for (size_t i = 0; i < bufsize; ++i) {
    ASSERT_EQ(buf[i], incoming[i]); //for better output.
  }
}

TEST_F(TcpConnectionTests, readSilenceEndsTcpStream) {
  connect();
  const auto silence = std::chrono::milliseconds(300);
  TcpStreambuf streambuf(connection2, &dispatcher, silence);
  std::istream stream(&streambuf);

  const auto start = std::chrono::steady_clock::now();
  EXPECT_EQ(std::istream::traits_type::eof(), stream.get());
  const auto elapsed = std::chrono::steady_clock::now() - start;

  EXPECT_GE(elapsed, silence);
  EXPECT_LT(elapsed, std::chrono::seconds(5));
}

TEST_F(TcpConnectionTests, socketBytesRestartReadSilence) {
  connect();
  const auto silence = std::chrono::milliseconds(300);
  const auto gap = std::chrono::milliseconds(200);

  contextGroup.spawn([&] {
    Timer(dispatcher).sleep(gap);
    connection1.write(reinterpret_cast<const uint8_t*>("a"), 1);
    Timer(dispatcher).sleep(gap);
    connection1.write(reinterpret_cast<const uint8_t*>("b"), 1);
  });

  TcpStreambuf streambuf(connection2, &dispatcher, silence);
  std::istream stream(&streambuf);
  const auto start = std::chrono::steady_clock::now();
  std::string received;
  for (int c = stream.get(); c != std::istream::traits_type::eof(); c = stream.get()) {
    received += static_cast<char>(c);
  }
  const auto elapsed = std::chrono::steady_clock::now() - start;
  contextGroup.wait();

  EXPECT_EQ("ab", received);
  EXPECT_GE(elapsed, 2 * gap + silence);
  EXPECT_LT(elapsed, std::chrono::seconds(5));
}

TEST_F(TcpConnectionTests, interruptStopsReadWithSilence) {
  connect();
  bool ended = false;
  contextGroup.spawn([&] {
    TcpStreambuf streambuf(connection2, &dispatcher, std::chrono::seconds(60));
    std::istream stream(&streambuf);
    ended = stream.get() == std::istream::traits_type::eof();
  });
  contextGroup.spawn([&] {
    Timer(dispatcher).sleep(std::chrono::milliseconds(50));
    contextGroup.interrupt();
  });

  const auto start = std::chrono::steady_clock::now();
  contextGroup.wait();

  EXPECT_TRUE(ended);
  EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(5));
}

TEST_F(TcpConnectionTests, tcpStreamWithoutSilenceKeepsWaiting) {
  connect();
  bool received = false;
  contextGroup.spawn([&] {
    TcpStreambuf streambuf(connection2);
    std::istream stream(&streambuf);
    received = stream.get() == 'x';
  });
  contextGroup.spawn([&] {
    Timer(dispatcher).sleep(std::chrono::milliseconds(500));
    connection1.write(reinterpret_cast<const uint8_t*>("x"), 1);
  });

  contextGroup.wait();
  EXPECT_TRUE(received);
}
