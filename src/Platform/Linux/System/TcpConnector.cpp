// Copyright (c) 2011-2017 The Cryptonote developers
// Copyright (c) 2017-2018 The Circle Foundation & Conceal Devs
// Copyright (c) 2018-2027 Conceal Network & Conceal Devs
//
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "TcpConnector.h"
#include <cassert>
#include <stdexcept>

#include <fcntl.h>
#include <netdb.h>
#include <unistd.h>
#include <sys/epoll.h>

#include <System/InterruptedException.h>
#include <System/Ipv4Address.h>
#include "Dispatcher.h"
#include "ErrorMessage.h"
#include "TcpConnection.h"

namespace platform_system {

namespace {

struct TcpConnectorContextExt : public OperationContext {
  int connection;
};

// Returns an empty string on success, otherwise the error message. Never closes the socket.
std::string bindNonBlocking(int connection) {
  sockaddr_in bindAddress;
  bindAddress.sin_family = AF_INET;
  bindAddress.sin_port = 0;
  bindAddress.sin_addr.s_addr = INADDR_ANY;
  if (bind(connection, reinterpret_cast<sockaddr*>(&bindAddress), sizeof bindAddress) != 0) {
    return "bind failed, " + lastErrorMessage();
  }

  int flags = fcntl(connection, F_GETFL, 0);
  if (flags == -1 || fcntl(connection, F_SETFL, flags | O_NONBLOCK) == -1) {
    return "fcntl failed, " + lastErrorMessage();
  }

  return std::string();
}

// The caller builds the message, so errno is read before close can change it.
[[noreturn]] void closeAndThrow(int connection, const std::string& message) {
  int result = close(connection);
  assert(result != -1);
  throw std::runtime_error("TcpConnector::connect, " + message);
}

}

TcpConnector::TcpConnector() : dispatcher(nullptr) {
}

TcpConnector::TcpConnector(Dispatcher& dispatcher) : dispatcher(&dispatcher), context(nullptr) {
}

TcpConnector::TcpConnector(TcpConnector&& other) : dispatcher(other.dispatcher) {
  if (other.dispatcher != nullptr) {
    assert(other.context == nullptr);
    context = nullptr;
    other.dispatcher = nullptr;
  }
}

TcpConnector::~TcpConnector() {
}

TcpConnector& TcpConnector::operator=(TcpConnector&& other) {
  dispatcher = other.dispatcher;
  if (other.dispatcher != nullptr) {
    assert(other.context == nullptr);
    context = nullptr;
    other.dispatcher = nullptr;
  }

  return *this;
}

TcpConnection TcpConnector::connect(const Ipv4Address& address, uint16_t port) {
  assert(dispatcher != nullptr);
  assert(context == nullptr);
  if (dispatcher->interrupted()) {
    throw InterruptedException();
  }

  int connection = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (connection == -1) {
    throw std::runtime_error("TcpConnector::connect, socket failed, " + lastErrorMessage());
  }

  const std::string bindError = bindNonBlocking(connection);
  if (!bindError.empty()) {
    closeAndThrow(connection, bindError);
  }

  sockaddr_in addressData;
  addressData.sin_family = AF_INET;
  addressData.sin_port = htons(port);
  addressData.sin_addr.s_addr = htonl(address.getValue());
  int result = ::connect(connection, reinterpret_cast<sockaddr *>(&addressData), sizeof addressData);
  if (result != -1) {
    return TcpConnection(*dispatcher, connection);
  }

  if (errno != EINPROGRESS) {
    closeAndThrow(connection, std::string());
  }

  ContextPair contextPair;
  TcpConnectorContextExt connectorContext;
  connectorContext.interrupted = false;
  connectorContext.context = dispatcher->getCurrentContext();
  connectorContext.connection = connection;

  contextPair.readContext = nullptr;
  contextPair.writeContext = &connectorContext;

  epoll_event connectEvent;
  connectEvent.events = EPOLLOUT | EPOLLRDHUP | EPOLLERR | EPOLLONESHOT;
  connectEvent.data.ptr = &contextPair;
  if (epoll_ctl(dispatcher->getEpoll(), EPOLL_CTL_ADD, connection, &connectEvent) == -1) {
    closeAndThrow(connection, "epoll_ctl failed, " + lastErrorMessage());
  }

  context = &connectorContext;
  dispatcher->getCurrentContext()->interruptProcedure = [&] {
    TcpConnectorContextExt* connectorContext1 = static_cast<TcpConnectorContextExt*>(context);
    if (!connectorContext1->interrupted) {
      if (close(connectorContext1->connection) == -1) {
        throw std::runtime_error("TcpListener::stop, close failed, " + lastErrorMessage());
      }

      connectorContext1->interrupted = true;
      dispatcher->pushContext(connectorContext1->context);
    }
  };

  dispatcher->dispatch();
  dispatcher->getCurrentContext()->interruptProcedure = nullptr;
  assert(dispatcher != nullptr);
  assert(connectorContext.context == dispatcher->getCurrentContext());
  assert(contextPair.readContext == nullptr);
  assert(context == &connectorContext);
  context = nullptr;
  connectorContext.context = nullptr;
  if (connectorContext.interrupted) {
    throw InterruptedException();
  }

  if (epoll_ctl(dispatcher->getEpoll(), EPOLL_CTL_DEL, connection, nullptr) == -1) {
    closeAndThrow(connection, "epoll_ctl failed, " + lastErrorMessage());
  }

  if ((connectorContext.events & (EPOLLERR | EPOLLHUP)) != 0) {
    closeAndThrow(connection, "connection failed");
  }

  int retval = -1;
  socklen_t retValLen = sizeof(retval);
  int s = getsockopt(connection, SOL_SOCKET, SO_ERROR, &retval, &retValLen);
  if (s == -1 || retval != 0) {
    closeAndThrow(connection, "getsockopt failed, " + lastErrorMessage());
  }

  return TcpConnection(*dispatcher, connection);
}

}
