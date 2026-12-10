// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "gtest/gtest.h"

#include <chrono>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/system/error_code.hpp>
#include <boost/utility/value_init.hpp>
#include <boost/uuid/uuid.hpp>

#include "CryptoNoteConfig.h"
#include "CryptoNoteCore/Currency.h"
#include "CryptoNoteProtocol/CryptoNoteProtocolHandler.h"
#include "Logging/ConsoleLogger.h"
#include "P2p/AiDiscoveryLimits.h"
#include "P2p/LevinProtocol.h"
#include "P2p/NetNode.h"
#include "P2p/NetNodeConfig.h"
#include "P2p/P2pProtocolDefinitions.h"
#include "System/Context.h"
#include "System/Dispatcher.h"
#include "System/Ipv4Address.h"
#include "System/TcpConnection.h"
#include "System/TcpConnector.h"
#include "System/TcpListener.h"
#include "System/Timer.h"

#include "ICoreStub.h"

using namespace platform_system;

namespace {

const char LOOPBACK_ADDRESS[] = "127.0.0.1";
const uint16_t LEVIN_TEST_PORT = 18591;
const uint16_t P2P_TEST_PORT = 18592;

const uint64_t LEVIN_SIGNATURE = 0x0101010101012101ULL;
const uint32_t LEVIN_PACKET_REQUEST = 0x00000001;
const uint32_t LEVIN_PROTOCOL_VER_1 = 1;
const uint32_t LEVIN_MAX_PACKET_SIZE = 100000000;

#pragma pack(push, 1)
struct LevinHeader {
  uint64_t m_signature;
  uint64_t m_cb;
  bool m_haveToReturnData;
  uint32_t m_command;
  int32_t m_returnCode;
  uint32_t m_flags;
  uint32_t m_protocolVersion;
};
#pragma pack(pop)

LevinHeader makeLevinHeader(uint32_t command, uint64_t bodySize) {
  LevinHeader head;
  std::memset(&head, 0, sizeof(head));
  head.m_signature = LEVIN_SIGNATURE;
  head.m_cb = bodySize;
  head.m_haveToReturnData = true;
  head.m_command = command;
  head.m_flags = LEVIN_PACKET_REQUEST;
  head.m_protocolVersion = LEVIN_PROTOCOL_VER_1;
  return head;
}

void writeAll(TcpConnection& connection, const uint8_t* data, size_t size) {
  size_t offset = 0;
  while (offset < size) {
    offset += connection.write(data + offset, size - offset);
  }
}

bool waitForPeerClose(TcpConnection& connection) {
  uint8_t buffer[256];
  try {
    while (connection.read(buffer, sizeof(buffer)) > 0) {
    }
    return true;
  } catch (const std::exception&) {
    return true;
  }
}

template <typename Request, typename Response>
bool invokeSkippingNotifies(cn::LevinProtocol& proto, uint32_t command, const Request& req,
                            Response& rsp) {
  proto.sendMessage(command, cn::LevinProtocol::encode(req), true);
  cn::LevinProtocol::Command cmd;
  for (int i = 0; i < 16; ++i) {
    if (!proto.readCommand(cmd)) {
      return false;
    }
    if (cmd.isResponse && cmd.command == command) {
      return cn::LevinProtocol::decode(cmd.buf, rsp);
    }
  }
  return false;
}

#ifdef __linux__
uint64_t readProcStatusKb(const std::string& fieldPrefix) {
  std::ifstream status("/proc/self/status");
  std::string line;
  while (std::getline(status, line)) {
    if (line.compare(0, fieldPrefix.size(), fieldPrefix) == 0) {
      std::istringstream iss(line.substr(fieldPrefix.size()));
      uint64_t kb = 0;
      if (iss >> kb) {
        return kb;
      }
    }
  }
  return 0;
}
#endif

} // namespace

TEST(LevinProtocolLimits, ReadsSmallAndMultiChunkBodies) {
  Dispatcher dispatcher;
  TcpListener listener(dispatcher, Ipv4Address(LOOPBACK_ADDRESS), LEVIN_TEST_PORT);

  const cn::BinaryArray emptyBody;
  const cn::BinaryArray smallBody(17, 0x5A);
  cn::BinaryArray largeBody(200000);
  for (size_t i = 0; i < largeBody.size(); ++i) {
    largeBody[i] = static_cast<uint8_t>((i * 31 + 7) & 0xFF);
  }

  Context<> server(dispatcher, [&] {
    TcpConnection serverConn = listener.accept();
    cn::LevinProtocol proto(serverConn);
    cn::LevinProtocol::Command cmd;

    ASSERT_TRUE(proto.readCommand(cmd));
    EXPECT_EQ(1003u, cmd.command);
    EXPECT_EQ(emptyBody, cmd.buf);

    ASSERT_TRUE(proto.readCommand(cmd));
    EXPECT_EQ(1003u, cmd.command);
    EXPECT_EQ(smallBody, cmd.buf);

    ASSERT_TRUE(proto.readCommand(cmd));
    EXPECT_EQ(2001u, cmd.command);
    EXPECT_EQ(largeBody, cmd.buf);
  });

  TcpConnection clientConn =
      TcpConnector(dispatcher).connect(Ipv4Address(LOOPBACK_ADDRESS), LEVIN_TEST_PORT);
  cn::LevinProtocol clientProto(clientConn);
  clientProto.sendMessage(1003, emptyBody, true);
  clientProto.sendMessage(1003, smallBody, true);
  clientProto.sendMessage(2001, largeBody, false);

  server.get();
}

TEST(LevinProtocolLimits, TruncatedLargeDeclarationDoesNotCommitDeclaredBuffer) {
  Dispatcher dispatcher;
  TcpListener listener(dispatcher, Ipv4Address(LOOPBACK_ADDRESS), LEVIN_TEST_PORT);

  const LevinHeader largeHeader = makeLevinHeader(1001, LEVIN_MAX_PACKET_SIZE);

#ifdef __linux__
  const uint64_t vmPeakBeforeKb = readProcStatusKb("VmPeak:");
  const uint64_t vmRssBeforeKb = readProcStatusKb("VmRSS:");
#endif

  // Pass 1: 100 MB header followed by 0 body bytes and EOF.
  // Pass 2: 100 MB header followed by 128 body bytes and EOF.
  for (int pass = 0; pass < 2; ++pass) {
    bool readResult = true;
    Context<> server(dispatcher, [&] {
      TcpConnection serverConn = listener.accept();
      cn::LevinProtocol proto(serverConn);
      cn::LevinProtocol::Command cmd;
      readResult = proto.readCommand(cmd);
    });

    {
      TcpConnection clientConn =
          TcpConnector(dispatcher).connect(Ipv4Address(LOOPBACK_ADDRESS), LEVIN_TEST_PORT);
      writeAll(clientConn, reinterpret_cast<const uint8_t*>(&largeHeader), sizeof(largeHeader));
      if (pass == 1) {
        const cn::BinaryArray partial(128, 0x42);
        writeAll(clientConn, partial.data(), partial.size());
      }
    }

    server.get();
    EXPECT_FALSE(readResult);
  }

#ifdef __linux__
  const uint64_t vmPeakAfterKb = readProcStatusKb("VmPeak:");
  const uint64_t vmRssAfterKb = readProcStatusKb("VmRSS:");
  if (vmPeakBeforeKb > 0 && vmPeakAfterKb >= vmPeakBeforeKb) {
    EXPECT_LT(vmPeakAfterKb - vmPeakBeforeKb, 16u * 1024u);
  }
  if (vmRssBeforeKb > 0 && vmRssAfterKb >= vmRssBeforeKb) {
    EXPECT_LT(vmRssAfterKb - vmRssBeforeKb, 16u * 1024u);
  }
#endif
}

TEST(LevinProtocolLimits, RejectsBodyAboveMaxPacketSize) {
  Dispatcher dispatcher;
  TcpListener listener(dispatcher, Ipv4Address(LOOPBACK_ADDRESS), LEVIN_TEST_PORT);
  const LevinHeader oversizedHeader = makeLevinHeader(1001, LEVIN_MAX_PACKET_SIZE + 1);

  Context<> server(dispatcher, [&] {
    TcpConnection serverConn = listener.accept();
    cn::LevinProtocol proto(serverConn);
    cn::LevinProtocol::Command cmd;
    EXPECT_THROW(proto.readCommand(cmd), std::runtime_error);
  });

  TcpConnection clientConn =
      TcpConnector(dispatcher).connect(Ipv4Address(LOOPBACK_ADDRESS), LEVIN_TEST_PORT);
  writeAll(clientConn, reinterpret_cast<const uint8_t*>(&oversizedHeader), sizeof(oversizedHeader));
  server.get();
}

TEST(LevinProtocolLimits, RejectsDiscoveryBodyAboveCap) {
  Dispatcher dispatcher;
  TcpListener listener(dispatcher, Ipv4Address(LOOPBACK_ADDRESS), LEVIN_TEST_PORT);
  const LevinHeader oversizedDiscovery =
      makeLevinHeader(cn::AI_DISCOVERY_CAPABILITIES_ID, cn::AI_DISCOVERY_MAX_MESSAGE_BYTES + 1);

  Context<> server(dispatcher, [&] {
    TcpConnection serverConn = listener.accept();
    cn::LevinProtocol proto(serverConn);
    cn::LevinProtocol::Command cmd;
    EXPECT_THROW(proto.readCommand(cmd), std::runtime_error);
  });

  TcpConnection clientConn =
      TcpConnector(dispatcher).connect(Ipv4Address(LOOPBACK_ADDRESS), LEVIN_TEST_PORT);
  writeAll(clientConn, reinterpret_cast<const uint8_t*>(&oversizedDiscovery),
           sizeof(oversizedDiscovery));
  server.get();
}

class P2pServerLimits : public testing::Test {
protected:
  static const size_t TEST_INCOMING_CAP = 4;
  static const uint64_t TEST_HANDSHAKE_TIMEOUT_MS = 200;
  static const uint64_t TEST_READ_IDLE_TIMEOUT_MS = 450;
  static const uint64_t TEST_TIMEOUT_POLL_MS = 40;

  P2pServerLimits()
      : m_logger(logging::ERROR),
        m_currency(cn::CurrencyBuilder(m_logger).currency()),
        m_core(m_currency.genesisBlock()),
        m_protocol(m_currency, m_dispatcher, m_core, nullptr, m_logger),
        m_server(m_dispatcher, m_protocol, m_logger) {
    m_protocol.set_p2p_endpoint(&m_server);
    m_server.setConnectionLimits(TEST_INCOMING_CAP, TEST_HANDSHAKE_TIMEOUT_MS,
                                 TEST_READ_IDLE_TIMEOUT_MS, TEST_TIMEOUT_POLL_MS);

    cn::NetNodeConfig config;
    config.setTestnet(true);
    config.setBindIp(LOOPBACK_ADDRESS);
    config.setBindPort(P2P_TEST_PORT);
    config.setExternalPort(0);
    config.setAllowLocalIp(true);
    config.setHideMyPort(true);
    const auto folderStamp = std::chrono::steady_clock::now().time_since_epoch().count();
    m_configFolder = "conceal-p2p-server-limits-" + std::to_string(folderStamp);
    config.setConfigFolder(m_configFolder);

    // Point exclusive node at an unused local port so connectionsMaker never dials external seeds.
    cn::NetworkAddress localUnused;
    localUnused.ip = cn::hostToNetwork(Ipv4Address(LOOPBACK_ADDRESS).getValue());
    localUnused.port = 1;
    config.setExclusiveNodes(std::vector<cn::NetworkAddress>(1, localUnused));

    EXPECT_TRUE(m_server.init(config));
    m_serverContext.reset(new Context<>(m_dispatcher, [this] { m_server.run(); }));
    sleepMs(60);
  }

  ~P2pServerLimits() {
    m_server.sendStopSignal();
    if (m_serverContext) {
      m_serverContext->get();
      m_serverContext.reset();
    }
    if (!m_configFolder.empty()) {
      boost::system::error_code ec;
      boost::filesystem::remove_all(m_configFolder, ec);
    }
  }

  TcpConnection connectClient() {
    return TcpConnector(m_dispatcher).connect(Ipv4Address(LOOPBACK_ADDRESS), P2P_TEST_PORT);
  }

  void sleepMs(uint64_t ms) {
    Timer(m_dispatcher).sleep(std::chrono::milliseconds(ms));
  }

  bool waitUntilIncomingCount(size_t expected, uint64_t timeoutMs) {
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < deadline) {
      if (m_server.getIncomingConnectionsCount() == expected) {
        return true;
      }
      sleepMs(20);
    }
    return m_server.getIncomingConnectionsCount() == expected;
  }

  bool performHandshake(TcpConnection& conn, cn::PeerIdType peerId) {
    cn::LevinProtocol proto(conn);
    cn::COMMAND_HANDSHAKE::request req = boost::value_initialized<cn::COMMAND_HANDSHAKE::request>();
    boost::uuids::uuid networkId = cn::CRYPTONOTE_NETWORK;
    networkId.data[0] += 1; // testnet
    req.node_data.network_id = networkId;
    req.node_data.version = cn::P2P_CURRENT_VERSION;
    req.node_data.local_time = static_cast<uint64_t>(time(nullptr));
    req.node_data.my_port = 0;
    req.node_data.peer_id = peerId;
    req.payload_data.current_height = 1;
    req.payload_data.top_id = m_currency.genesisBlockHash();

    cn::COMMAND_HANDSHAKE::response rsp =
        boost::value_initialized<cn::COMMAND_HANDSHAKE::response>();
    return invokeSkippingNotifies(proto, cn::COMMAND_HANDSHAKE::ID, req, rsp) &&
           rsp.node_data.network_id == networkId;
  }

  bool sendPing(TcpConnection& conn) {
    cn::LevinProtocol proto(conn);
    cn::COMMAND_PING::request req = boost::value_initialized<cn::COMMAND_PING::request>();
    cn::COMMAND_PING::response rsp = boost::value_initialized<cn::COMMAND_PING::response>();
    return invokeSkippingNotifies(proto, cn::COMMAND_PING::ID, req, rsp) &&
           rsp.status == PING_OK_RESPONSE_STATUS_TEXT;
  }

  Dispatcher m_dispatcher;
  logging::ConsoleLogger m_logger;
  cn::Currency m_currency;
  ICoreStub m_core;
  cn::CryptoNoteProtocolHandler m_protocol;
  cn::NodeServer m_server;
  std::unique_ptr<Context<>> m_serverContext;
  std::string m_configFolder;
};

const size_t P2pServerLimits::TEST_INCOMING_CAP;
const uint64_t P2pServerLimits::TEST_HANDSHAKE_TIMEOUT_MS;
const uint64_t P2pServerLimits::TEST_READ_IDLE_TIMEOUT_MS;
const uint64_t P2pServerLimits::TEST_TIMEOUT_POLL_MS;

TEST_F(P2pServerLimits, PeerUnderCapCompletesHandshakeAndPing) {
  TcpConnection client = connectClient();
  ASSERT_TRUE(performHandshake(client, 0x1001ULL));
  EXPECT_EQ(1u, m_server.getIncomingConnectionsCount());
  EXPECT_TRUE(sendPing(client));
}

TEST_F(P2pServerLimits, ClosesIncomingConnectionsPastCap) {
  std::vector<TcpConnection> held;
  for (size_t i = 0; i < TEST_INCOMING_CAP; ++i) {
    TcpConnection conn = connectClient();
    ASSERT_TRUE(performHandshake(conn, 0x2000ULL + i));
    held.push_back(std::move(conn));
  }
  ASSERT_TRUE(waitUntilIncomingCount(TEST_INCOMING_CAP, 500));

  // Extra connections beyond the cap must be closed immediately and not inserted.
  for (int extra = 0; extra < 2; ++extra) {
    const auto start = std::chrono::steady_clock::now();
    TcpConnection refused = connectClient();
    EXPECT_TRUE(waitForPeerClose(refused));
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(2));
    EXPECT_EQ(TEST_INCOMING_CAP, m_server.getIncomingConnectionsCount());
  }

  // Releasing one slot allows a new peer to connect and complete a handshake.
  held.pop_back();
  ASSERT_TRUE(waitUntilIncomingCount(TEST_INCOMING_CAP - 1, 500));

  TcpConnection replacement = connectClient();
  ASSERT_TRUE(performHandshake(replacement, 0x2100ULL));
  EXPECT_EQ(TEST_INCOMING_CAP, m_server.getIncomingConnectionsCount());
}

TEST_F(P2pServerLimits, DropsSilentPreHandshakePeerAfterDeadline) {
  TcpConnection silent = connectClient();
  ASSERT_TRUE(waitUntilIncomingCount(1, 500));

  EXPECT_TRUE(waitForPeerClose(silent));
  EXPECT_TRUE(waitUntilIncomingCount(0, 1000));
}

TEST_F(P2pServerLimits, DropsPreHandshakePeerSendingNonHandshakeCommandsAfterDeadline) {
  TcpConnection peer = connectClient();
  ASSERT_TRUE(waitUntilIncomingCount(1, 500));

  // Repeated pings without a handshake must not extend the pre-handshake deadline.
  // On macOS and Windows/MinGW, writing or reading after the server closes the
  // socket can throw ECONNRESET / WSAECONNABORTED instead of returning EOF.
  bool closedByServer = false;
  for (int i = 0; i < 15; ++i) {
    try {
      if (!sendPing(peer)) {
        closedByServer = true;
        break;
      }
    } catch (const std::exception&) {
      closedByServer = true;
      break;
    }
    sleepMs(50);
  }
  EXPECT_TRUE(closedByServer);
  EXPECT_TRUE(waitUntilIncomingCount(0, 1000));
}

TEST_F(P2pServerLimits, DropsSilentPostHandshakePeerAfterReadIdleDeadline) {
  TcpConnection silentPeer = connectClient();
  ASSERT_TRUE(performHandshake(silentPeer, 0x3001ULL));

  TcpConnection activePeer = connectClient();
  ASSERT_TRUE(performHandshake(activePeer, 0x3002ULL));
  ASSERT_TRUE(waitUntilIncomingCount(2, 500));

  // Keep activePeer alive with periodic pings past the read-idle deadline while silentPeer sits
  // quiet.
  for (int i = 0; i < 6; ++i) {
    sleepMs(100);
    ASSERT_TRUE(sendPing(activePeer));
  }

  // silentPeer should have been dropped while activePeer remains connected.
  EXPECT_TRUE(waitUntilIncomingCount(1, 1000));
  EXPECT_TRUE(waitForPeerClose(silentPeer));
  EXPECT_TRUE(sendPing(activePeer));
}
