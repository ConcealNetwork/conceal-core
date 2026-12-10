// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "gtest/gtest.h"

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include "HTTP/HttpLimits.h"
#include "Logging/ConsoleLogger.h"
#include "Rpc/HttpServer.h"
#include "System/Dispatcher.h"
#include "System/Ipv4Address.h"
#include "System/TcpConnection.h"
#include "System/TcpConnector.h"
#include "System/Timer.h"

using namespace platform_system;

namespace {

const char SERVER_ADDRESS[] = "127.0.0.1";
const uint16_t SERVER_PORT = 18093;

class EchoServer : public cn::HttpServer {
public:
  EchoServer(Dispatcher& dispatcher, logging::ILogger& logger) : HttpServer(dispatcher, logger) {
  }

  void processRequest(const cn::HttpRequest& request, cn::HttpResponse& response) override {
    response.setBody(request.getBody());
  }
};

void writeAll(TcpConnection& connection, const std::string& data) {
  size_t offset = 0;
  while (offset < data.size()) {
    offset += connection.write(reinterpret_cast<const uint8_t*>(data.data()) + offset, data.size() - offset);
  }
}

// Reads until the peer closes or `until` has arrived. An empty `until` waits for the close.
std::string readReply(TcpConnection& connection, const std::string& until = "") {
  std::string received;
  uint8_t buffer[1024];
  size_t count;
  while ((until.empty() || received.find(until) == std::string::npos) &&
         (count = connection.read(buffer, sizeof(buffer))) > 0) {
    received.append(reinterpret_cast<const char*>(buffer), count);
  }
  return received;
}

bool startsWith(const std::string& text, const std::string& prefix) {
  return text.compare(0, prefix.size(), prefix) == 0;
}

}

class HttpServerLimits : public testing::Test {
public:
  HttpServerLimits() : m_logger(logging::ERROR), m_server(m_dispatcher, m_logger) {
    m_server.start(SERVER_ADDRESS, SERVER_PORT);
  }

  ~HttpServerLimits() {
    m_server.stop();
  }

  TcpConnection connect() {
    return TcpConnector(m_dispatcher).connect(Ipv4Address(SERVER_ADDRESS), SERVER_PORT);
  }

  // Do not half-close first: TcpConnection::read throws once both directions are shut.
  std::string exchange(const std::string& request, const std::string& until = "") {
    TcpConnection connection = connect();
    writeAll(connection, request);
    return readReply(connection, until);
  }

  void settle() {
    Timer(m_dispatcher).sleep(std::chrono::milliseconds(100));
  }

protected:
  Dispatcher m_dispatcher;
  logging::ConsoleLogger m_logger;
  EchoServer m_server;
};

TEST_F(HttpServerLimits, ServesNormalRequest) {
  const std::string reply = exchange("POST /echo HTTP/1.1\r\nContent-Length: 5\r\n\r\nhello", "\r\n\r\nhello");
  EXPECT_TRUE(startsWith(reply, "HTTP/1.1 200 OK\r\n")) << reply;
  EXPECT_NE(std::string::npos, reply.find("\r\n\r\nhello"));
}

TEST_F(HttpServerLimits, AnswersOversizedBodyWithoutWaitingForIt) {
  const auto start = std::chrono::steady_clock::now();
  TcpConnection connection = connect();
  writeAll(connection, "POST /echo HTTP/1.1\r\nContent-Length: " + std::to_string(cn::HTTP_MAX_REQUEST_BODY_BYTES + 1) +
                           "\r\n\r\n");
  const std::string reply = readReply(connection);

  EXPECT_TRUE(startsWith(reply, "HTTP/1.1 413 Content Too Large\r\n")) << reply;
  EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(5));
}

TEST_F(HttpServerLimits, AnswersMalformedContentLengthWith400) {
  const std::string reply = exchange("POST /echo HTTP/1.1\r\nContent-Length: -1\r\n\r\n");
  EXPECT_TRUE(startsWith(reply, "HTTP/1.1 400 Bad Request\r\n")) << reply;
}

TEST_F(HttpServerLimits, ClosesConnectionsPastTheCap) {
  std::vector<TcpConnection> held;
  for (size_t i = 0; i < cn::HTTP_MAX_SERVER_CONNECTIONS; ++i) {
    held.push_back(connect());
  }
  settle();
  ASSERT_EQ(cn::HTTP_MAX_SERVER_CONNECTIONS, m_server.get_connections_count());

  const auto start = std::chrono::steady_clock::now();
  TcpConnection refused = connect();
  EXPECT_EQ("", readReply(refused));
  EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(5));
  EXPECT_EQ(cn::HTTP_MAX_SERVER_CONNECTIONS, m_server.get_connections_count());

  held.pop_back();
  settle();
  EXPECT_EQ(cn::HTTP_MAX_SERVER_CONNECTIONS - 1, m_server.get_connections_count());

  const std::string reply = exchange("POST /echo HTTP/1.1\r\nContent-Length: 2\r\n\r\nok", "\r\n\r\nok");
  EXPECT_TRUE(startsWith(reply, "HTTP/1.1 200 OK\r\n")) << reply;
}
