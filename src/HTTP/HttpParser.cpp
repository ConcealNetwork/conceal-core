// Copyright (c) 2011-2017 The Cryptonote developers
// Copyright (c) 2017-2018 The Circle Foundation & Conceal Devs
// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
//
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "HttpParser.h"

#include <algorithm>
#include <limits>
#include <stdexcept>

#include "HttpLimits.h"
#include "HttpParserErrorCodes.h"
#include "P2p/AiDiscoveryLimits.h"

namespace {

void throwIfNotGood(std::istream& stream) {
  if (!stream.good()) {
    if (stream.eof()) {
      throw std::system_error(make_error_code(cn::error::HttpParserErrorCodes::END_OF_STREAM));
    } else {
      throw std::system_error(make_error_code(cn::error::HttpParserErrorCodes::STREAM_NOT_GOOD));
    }
  }
}

void throwBadRequest(const char* what) {
  throw std::system_error(make_error_code(cn::error::HttpParserErrorCodes::BAD_REQUEST), what);
}

void throwContentTooLarge(const char* what) {
  throw std::system_error(make_error_code(cn::error::HttpParserErrorCodes::CONTENT_TOO_LARGE), what);
}

// Digits only, with optional surrounding spaces or tabs. No sign, list, or trailing junk.
uint64_t parseContentLength(const std::string& value) {
  const size_t first = value.find_first_not_of(" \t");
  if (first == std::string::npos) {
    throwBadRequest("Empty Content-Length");
  }
  const size_t last = value.find_last_not_of(" \t");

  uint64_t length = 0;
  for (size_t i = first; i <= last; ++i) {
    const char c = value[i];
    if (c < '0' || c > '9') {
      throwBadRequest("Content-Length is not a decimal number");
    }
    const uint64_t digit = static_cast<uint64_t>(c - '0');
    if (length > (std::numeric_limits<uint64_t>::max() - digit) / 10) {
      throwBadRequest("Content-Length does not fit in 64 bits");
    }
    length = length * 10 + digit;
  }

  return length;
}

void addHeader(cn::HttpRequest::Headers& headers, const std::string& name, const std::string& value) {
  if (name == "content-length") {
    auto it = headers.find(name);
    if (it != headers.end() && it->second != value) {
      throwBadRequest("Conflicting Content-Length headers");
    }
  }
  headers[name] = value;
}

}

namespace cn {

  HttpResponse::HTTP_STATUS HttpParser::parseResponseStatusFromString(const std::string &status)
  {
    if (status == "200 OK" || status == "200 Ok")
    {
      return cn::HttpResponse::STATUS_200;
    }
    else if (status.substr(0, 4) == "400 ")
    {
      return cn::HttpResponse::STATUS_400;
    }
    else if (status.substr(0, 4) == "413 ")
    {
      return cn::HttpResponse::STATUS_413;
    }
    else if (status.substr(0, 4) == "401 ")
    {
      return cn::HttpResponse::STATUS_401;
    }
    else if (status.substr(0, 4) == "403 ")
    {
      return cn::HttpResponse::STATUS_403;
    }
    else if (status == "404 Not Found")
    {
      return cn::HttpResponse::STATUS_404;
    }
    else if (status == "500 Internal Server Error")
    {
      return cn::HttpResponse::STATUS_500;
    }
    else
    {
      throw std::system_error(make_error_code(cn::error::HttpParserErrorCodes::UNEXPECTED_SYMBOL),
                              "Unknown HTTP status code is given");
    }
  }

void HttpParser::receiveRequest(std::istream& stream, HttpRequest& request) {
  size_t lineBudget = HTTP_MAX_START_LINE_BYTES;
  readWord(stream, request.method, lineBudget);
  lineBudget -= request.method.size();
  readWord(stream, request.url, lineBudget);
  lineBudget -= request.url.size();

  std::string httpVersion;
  readWord(stream, httpVersion, lineBudget);

  readHeaders(stream, request.headers);

  size_t bodyLen = getBodyLen(request.headers, HTTP_MAX_REQUEST_BODY_BYTES);
  size_t discoveryCap = 0;
  if (aiDiscoveryRpcBodyCap(request.url, discoveryCap) && bodyLen > discoveryCap) {
    throwContentTooLarge("AI discovery HTTP body exceeds receive cap");
  }
  if (bodyLen) {
    readBody(stream, request.body, bodyLen);
  }
}


void HttpParser::receiveResponse(std::istream& stream, HttpResponse& response) {
  std::string httpVersion;
  readWord(stream, httpVersion, HTTP_MAX_START_LINE_BYTES);
  
  std::string status;
  char c;
  
  stream.get(c);
  while (stream.good() && c != '\r') { //Till the end
    if (httpVersion.size() + status.size() >= HTTP_MAX_START_LINE_BYTES) {
      throwBadRequest("HTTP status line exceeds the cap");
    }
    status += c;
    stream.get(c);
  }

  throwIfNotGood(stream);

  if (c == '\r') {
    stream.get(c);
    if (c != '\n') {
      throw std::runtime_error("Parser error: '\\n' symbol is expected");
    }
  }

  response.setStatus(parseResponseStatusFromString(status));

  HttpRequest::Headers headers;
  readHeaders(stream, headers);
  for (const auto& header : headers) {
    response.addHeader(header.first, header.second);
  }

  size_t length = getBodyLen(headers, HTTP_MAX_RESPONSE_BODY_BYTES);

  std::string body;
  if (length) {
    readBody(stream, body, length);
  }

  response.setBody(body);
}


void HttpParser::readWord(std::istream& stream, std::string& word, size_t maxBytes) {
  char c;

  stream.get(c);
  while (stream.good() && c != ' ' && c != '\r') {
    if (word.size() >= maxBytes) {
      throwBadRequest("HTTP start line exceeds the cap");
    }
    word += c;
    stream.get(c);
  }

  throwIfNotGood(stream);

  if (c == '\r') {
    stream.get(c);
    if (c != '\n') {
      throw std::system_error(make_error_code(cn::error::HttpParserErrorCodes::UNEXPECTED_SYMBOL));
    }
  }
}

void HttpParser::readHeaders(std::istream& stream, HttpRequest::Headers& headers) {
  std::string name;
  std::string value;
  size_t lines = 0;
  bool more = true;

  while (more) {
    if (++lines > HTTP_MAX_HEADER_LINES) {
      throwBadRequest("Too many HTTP header lines");
    }
    more = readHeader(stream, name, value);
    addHeader(headers, name, value);
    name.clear();
    value.clear();
  }
}

bool HttpParser::readHeader(std::istream& stream, std::string& name, std::string& value) {
  char c;
  bool isName = true;

  stream.get(c);
  while (stream.good() && c != '\r') {
    if (c == ':') {
      if (stream.peek() == ' ') {
        stream.get(c);
      }

      if (name.empty()) {
        throw std::system_error(make_error_code(cn::error::HttpParserErrorCodes::EMPTY_HEADER));
      }

      if (isName) {
        isName = false;
        stream.get(c);
        continue;
      }
    }

    if (name.size() + value.size() + 1 >= HTTP_MAX_HEADER_FIELD_BYTES) {
      throwBadRequest("HTTP header field exceeds the cap");
    }

    if (isName) {
      name += c;
      stream.get(c);
    } else {
      value += c;
      stream.get(c);
    }
  }

  throwIfNotGood(stream);

  stream.get(c);
  if (c != '\n') {
    throw std::system_error(make_error_code(cn::error::HttpParserErrorCodes::UNEXPECTED_SYMBOL));
  }

  std::transform(name.begin(), name.end(), name.begin(), ::tolower);

  c = stream.peek();
  if (c == '\r') {
    stream.get(c).get(c);
    if (c != '\n') {
      throw std::system_error(make_error_code(cn::error::HttpParserErrorCodes::UNEXPECTED_SYMBOL));
    }

    return false; //no more headers
  }

  return true;
}

size_t HttpParser::getBodyLen(const HttpRequest::Headers& headers, uint64_t maxBytes) {
  // Chunked framing is not implemented. Ignoring it would desynchronize a keep-alive stream.
  if (headers.find("transfer-encoding") != headers.end()) {
    throwBadRequest("Transfer-Encoding is not supported");
  }

  auto it = headers.find("content-length");
  if (it == headers.end()) {
    return 0;
  }

  const uint64_t bytes = parseContentLength(it->second);
  if (bytes > maxBytes) {
    throwContentTooLarge("HTTP body exceeds the receive cap");
  }

  return static_cast<size_t>(bytes);
}

void HttpParser::readBody(std::istream& stream, std::string& body, size_t bodyLen) {
  char buffer[4096];

  while (bodyLen > 0) {
    stream.read(buffer, static_cast<std::streamsize>(std::min(bodyLen, sizeof(buffer))));
    const size_t received = static_cast<size_t>(stream.gcount());
    body.append(buffer, received);
    bodyLen -= received;
    if (!stream.good()) {
      break;
    }
  }

  throwIfNotGood(stream);
}

}
