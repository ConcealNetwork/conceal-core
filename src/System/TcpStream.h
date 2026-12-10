// Copyright (c) 2011-2017 The Cryptonote developers
// Copyright (c) 2017-2018 The Circle Foundation & Conceal Devs
// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
//
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <streambuf>

namespace platform_system {

class Dispatcher;
class TcpConnection;

class TcpStreambuf : public std::streambuf {
public:
  // A non-zero readSilence ends the stream when one socket read waits that long for new bytes.
  explicit TcpStreambuf(TcpConnection& connection, Dispatcher* dispatcher = nullptr,
                        std::chrono::milliseconds readSilence = std::chrono::milliseconds::zero());
  TcpStreambuf(const TcpStreambuf&) = delete;
  ~TcpStreambuf();
  TcpStreambuf& operator=(const TcpStreambuf&) = delete;

private:
  TcpConnection& connection;
  std::array<char, 4096> readBuf;
  std::array<uint8_t, 1024> writeBuf;
  Dispatcher* m_dispatcher;
  std::chrono::milliseconds m_readSilence;

  std::streambuf::int_type overflow(std::streambuf::int_type ch) override;
  int sync() override;
  std::streambuf::int_type underflow() override;
  bool dumpBuffer(bool finalize);
  size_t readWithDeadline();
};

}
