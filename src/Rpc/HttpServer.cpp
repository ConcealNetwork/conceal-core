// Copyright (c) 2012-2016, The CryptoNote developers, The Bytecoin developers
// Copyright (c) 2014-2016 XDN developers
// Copyright (c) 2016-2018 Karbowanec developers
// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
//
// Part of this file comes from the Karbo project.
//
// Karbo is free software: you can redistribute it and/or modify
// it under the terms of the GNU Lesser General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Karbo is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU Lesser General Public License for more details.
//
// You should have received a copy of the GNU Lesser General Public License
// along with Karbo.  If not, see <http://www.gnu.org/licenses/>.

#include "HttpServer.h"
#include <boost/scope_exit.hpp>

#include <Common/Base64.h>
#include <HTTP/HttpLimits.h>
#include <HTTP/HttpParser.h>
#include <HTTP/HttpParserErrorCodes.h>
#include <System/InterruptedException.h>
#include <System/TcpStream.h>
#include <System/Ipv4Address.h>

using namespace logging;

namespace {
	void fillUnauthorizedResponse(cn::HttpResponse& response) {
		response.setStatus(cn::HttpResponse::STATUS_401);
		response.addHeader("WWW-Authenticate", "Basic realm=\"RPC\"");
		response.addHeader("Content-Type", "text/plain");
		response.setBody("Authorization required");
	}

	// End of stream and socket errors get no reply.
	bool parseErrorStatus(const std::error_code& code, cn::HttpResponse::HTTP_STATUS& status) {
		if (code.category() != cn::error::HttpParserErrorCategory::INSTANCE) {
			return false;
		}

		switch (code.value()) {
		case cn::error::CONTENT_TOO_LARGE:
			status = cn::HttpResponse::STATUS_413;
			return true;
		case cn::error::BAD_REQUEST:
		case cn::error::UNEXPECTED_SYMBOL:
		case cn::error::EMPTY_HEADER:
			status = cn::HttpResponse::STATUS_400;
			return true;
		default:
			return false;
		}
	}

	// Best effort: the rest of the request body is not drained, so a client still sending may never read it.
	void writeParseError(std::iostream& stream, const std::error_code& code) {
		cn::HttpResponse::HTTP_STATUS status;
		if (!parseErrorStatus(code, status)) {
			return;
		}

		cn::HttpResponse response;
		response.setStatus(status);
		response.addHeader("Connection", "close");
		response.addHeader("Content-Type", "text/plain");
		stream.clear();
		stream << response;
		stream.flush();
	}
}

namespace cn {

HttpServer::HttpServer(platform_system::Dispatcher& dispatcher, logging::ILogger& log)
  : m_dispatcher(dispatcher), workingContextGroup(dispatcher), logger(log, "HttpServer") {

}

void HttpServer::start(const std::string& address, uint16_t port, const std::string& user, const std::string& password) {
  m_listener = platform_system::TcpListener(m_dispatcher, platform_system::Ipv4Address(address), port);
  workingContextGroup.spawn(std::bind(&HttpServer::acceptLoop, this));
  
  		if (!user.empty() || !password.empty()) {
			m_credentials = tools::base_64::encode(user + ":" + password);
		}
}

void HttpServer::stop() {
  workingContextGroup.interrupt();
  workingContextGroup.wait();
}

void HttpServer::acceptLoop() {
  try {
    platform_system::TcpConnection connection; 
    bool accepted = false;

    while (!accepted) {
      try {
        connection = m_listener.accept();
      } catch (platform_system::InterruptedException&) {
        throw;
      } catch (std::exception& e) {
        logger(WARNING) << "Exception while trying to accept the loop, trying again.";
        continue;
      }

      if (m_connections.size() >= HTTP_MAX_SERVER_CONNECTIONS) {
        logger(DEBUGGING) << "Refusing RPC connection, " << m_connections.size() << " already open";
        connection = platform_system::TcpConnection();
        continue;
      }

      accepted = true;
    }

    m_connections.insert(&connection);
    BOOST_SCOPE_EXIT_ALL(this, &connection) { 
      m_connections.erase(&connection); };

	workingContextGroup.spawn(std::bind(&HttpServer::acceptLoop, this));

	//auto addr = connection.getPeerAddressAndPort();
	auto addr = std::pair<platform_system::Ipv4Address, uint16_t>(static_cast<platform_system::Ipv4Address>(0), 0);
	uint32_t peerValue = 0;
	try {
		addr = connection.getPeerAddressAndPort();
		peerValue = addr.first.getValue();
	} catch (std::runtime_error&) {
		logger(WARNING) << "Could not get IP of connection";
	}

    logger(DEBUGGING) << "Incoming connection from " << addr.first.toDottedDecimal() << ":" << addr.second;

    platform_system::TcpStreambuf streambuf(connection, &m_dispatcher, HTTP_SERVER_READ_SILENCE);
    std::iostream stream(&streambuf);
    HttpParser parser;

    for (;;) {
      HttpRequest req;
      HttpResponse resp;
	  resp.addHeader("Access-Control-Allow-Origin", "*");
	  resp.addHeader("Content-Type", "application/json");
	
      try {
        parser.receiveRequest(stream, req);
      } catch (const std::system_error& e) {
        writeParseError(stream, e.code());
        throw;
      }
      req.setPeerAddress(peerValue);
				if (authenticate(req)) {
					processRequest(req, resp);
				}
				else {
					logger(WARNING) << "Authorization required " << addr.first.toDottedDecimal() << ":" << addr.second;
					fillUnauthorizedResponse(resp);
				}

      stream << resp;
      stream.flush();

      if (stream.peek() == std::iostream::traits_type::eof()) {
        break;
      }
    }

    logger(DEBUGGING) << "Closing connection from " << addr.first.toDottedDecimal() << ":" << addr.second << " total=" << m_connections.size();

  } catch (platform_system::InterruptedException&) {
    throw;
  } catch (std::exception& e) {
    logger(DEBUGGING) << "Connection error: " << e.what();
  }
}

bool HttpServer::authenticate(const HttpRequest& request) const {
	if (!m_credentials.empty()) {
		auto headerIt = request.getHeaders().find("authorization");
		if (headerIt == request.getHeaders().end()) {
			return false;
		}

		if (headerIt->second.substr(0, 6) != "Basic ") {
			return false;
		}

		if (headerIt->second.substr(6) != m_credentials) {
			return false;
		}
	}

	return true;
}

size_t HttpServer::get_connections_count() const {
	return m_connections.size();
}

}
