// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "gtest/gtest.h"

#include <sstream>
#include <string>
#include <system_error>

#include "HTTP/HttpLimits.h"
#include "HTTP/HttpParser.h"
#include "HTTP/HttpParserErrorCodes.h"
#include "HTTP/HttpRequest.h"
#include "HTTP/HttpResponse.h"

using cn::error::HttpParserErrorCodes;

namespace {

std::string requestWithLength(const std::string& contentLength, const std::string& body = "") {
  return "POST /json_rpc HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Length: " + contentLength + "\r\n\r\n" + body;
}

std::string responseWithBody(size_t bodySize) {
  return "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(bodySize) + "\r\n\r\n" + std::string(bodySize, 'b');
}

std::error_code parseRequest(const std::string& raw, cn::HttpRequest& request) {
  std::stringstream stream(raw);
  cn::HttpParser parser;
  try {
    parser.receiveRequest(stream, request);
  } catch (const std::system_error& e) {
    return e.code();
  }
  return std::error_code();
}

std::error_code parseRequest(const std::string& raw) {
  cn::HttpRequest request;
  return parseRequest(raw, request);
}

std::error_code parseResponse(const std::string& raw, cn::HttpResponse& response) {
  std::stringstream stream(raw);
  cn::HttpParser parser;
  try {
    parser.receiveResponse(stream, response);
  } catch (const std::system_error& e) {
    return e.code();
  }
  return std::error_code();
}

std::string withHeaderLines(size_t lines) {
  std::string raw = "GET /getinfo HTTP/1.1\r\n";
  for (size_t i = 0; i < lines; ++i) {
    raw += "X-H" + std::to_string(i) + ": v\r\n";
  }
  return raw + "\r\n";
}

}

TEST(HttpParserLimits, AcceptsNormalRequest) {
  cn::HttpRequest request;
  ASSERT_FALSE(parseRequest(requestWithLength("5", "hello"), request));
  EXPECT_EQ("POST", request.getMethod());
  EXPECT_EQ("/json_rpc", request.getUrl());
  EXPECT_EQ("hello", request.getBody());
}

TEST(HttpParserLimits, AcceptsContentLengthWithSurroundingWhitespace) {
  cn::HttpRequest request;
  ASSERT_FALSE(parseRequest(requestWithLength("5 \t", "hello"), request));
  EXPECT_EQ("hello", request.getBody());
}

TEST(HttpParserLimits, AcceptsBodyAtRequestCap) {
  const size_t cap = static_cast<size_t>(cn::HTTP_MAX_REQUEST_BODY_BYTES);
  cn::HttpRequest request;
  ASSERT_FALSE(parseRequest(requestWithLength(std::to_string(cap), std::string(cap, 'a')), request));
  EXPECT_EQ(cap, request.getBody().size());
}

TEST(HttpParserLimits, RejectsOneByteOverRequestCap) {
  EXPECT_EQ(make_error_code(HttpParserErrorCodes::CONTENT_TOO_LARGE),
            parseRequest(requestWithLength(std::to_string(cn::HTTP_MAX_REQUEST_BODY_BYTES + 1))));
}

TEST(HttpParserLimits, RejectsMalformedContentLength) {
  const char* values[] = {"-1", "+5", "123abc", "0x10", "5, 5", "", "18446744073709551616", "99999999999999999999999"};
  for (const char* value : values) {
    EXPECT_EQ(make_error_code(HttpParserErrorCodes::BAD_REQUEST), parseRequest(requestWithLength(value))) << value;
  }
}

TEST(HttpParserLimits, RejectsLargestUint64AsTooLarge) {
  EXPECT_EQ(make_error_code(HttpParserErrorCodes::CONTENT_TOO_LARGE),
            parseRequest(requestWithLength("18446744073709551615")));
}

TEST(HttpParserLimits, RejectsConflictingContentLength) {
  const std::string raw = "POST /json_rpc HTTP/1.1\r\nContent-Length: 5\r\nContent-Length: 6\r\n\r\nhello!";
  EXPECT_EQ(make_error_code(HttpParserErrorCodes::BAD_REQUEST), parseRequest(raw));
}

TEST(HttpParserLimits, AcceptsRepeatedEqualContentLength) {
  cn::HttpRequest request;
  const std::string raw = "POST /json_rpc HTTP/1.1\r\nContent-Length: 5\r\nContent-Length: 5\r\n\r\nhello";
  ASSERT_FALSE(parseRequest(raw, request));
  EXPECT_EQ("hello", request.getBody());
}

TEST(HttpParserLimits, RejectsTransferEncoding) {
  const std::string raw = "POST /json_rpc HTTP/1.1\r\nTransfer-Encoding: chunked\r\nHost: x\r\n\r\n5\r\nhello\r\n0\r\n\r\n";
  EXPECT_EQ(make_error_code(HttpParserErrorCodes::BAD_REQUEST), parseRequest(raw));
}

TEST(HttpParserLimits, RejectsOverLongRequestLine) {
  const std::string raw = "GET /" + std::string(cn::HTTP_MAX_START_LINE_BYTES, 'u') + " HTTP/1.1\r\nHost: x\r\n\r\n";
  EXPECT_EQ(make_error_code(HttpParserErrorCodes::BAD_REQUEST), parseRequest(raw));
}

TEST(HttpParserLimits, RejectsOverLongHeaderField) {
  const std::string raw =
      "GET /getinfo HTTP/1.1\r\nX-Big: " + std::string(cn::HTTP_MAX_HEADER_FIELD_BYTES, 'v') + "\r\nHost: x\r\n\r\n";
  EXPECT_EQ(make_error_code(HttpParserErrorCodes::BAD_REQUEST), parseRequest(raw));
}

TEST(HttpParserLimits, HeaderLineCap) {
  EXPECT_FALSE(parseRequest(withHeaderLines(cn::HTTP_MAX_HEADER_LINES)));
  EXPECT_EQ(make_error_code(HttpParserErrorCodes::BAD_REQUEST), parseRequest(withHeaderLines(cn::HTTP_MAX_HEADER_LINES + 1)));
}

TEST(HttpParserLimits, KeepsAiDiscoveryCap) {
  const std::string raw = "POST /registeraiprovider HTTP/1.1\r\nContent-Length: " + std::to_string(16 * 1024 + 1) + "\r\n\r\n";
  EXPECT_EQ(make_error_code(HttpParserErrorCodes::CONTENT_TOO_LARGE), parseRequest(raw));
}

TEST(HttpParserLimits, ResponseAcceptsMeasuredBlockBatchSize) {
  const size_t bodySize = 5 * 1024 * 1024;
  cn::HttpResponse response;
  ASSERT_FALSE(parseResponse(responseWithBody(bodySize), response));
  EXPECT_EQ(cn::HttpResponse::STATUS_200, response.getStatus());
  EXPECT_EQ(bodySize, response.getBody().size());
}

TEST(HttpParserLimits, ResponseAcceptsBodyAboveRequestCap) {
  const size_t bodySize = static_cast<size_t>(cn::HTTP_MAX_REQUEST_BODY_BYTES) + 1024 * 1024;
  cn::HttpResponse response;
  ASSERT_FALSE(parseResponse(responseWithBody(bodySize), response));
  EXPECT_EQ(bodySize, response.getBody().size());
}

TEST(HttpParserLimits, ResponseRejectsAboveResponseCap) {
  cn::HttpResponse response;
  const std::string raw =
      "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(cn::HTTP_MAX_RESPONSE_BODY_BYTES + 1) + "\r\n\r\n";
  EXPECT_EQ(make_error_code(HttpParserErrorCodes::CONTENT_TOO_LARGE), parseResponse(raw, response));
}

TEST(HttpParserLimits, ResponseRejectsTransferEncoding) {
  cn::HttpResponse response;
  const std::string raw = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nServer: x\r\n\r\n5\r\nhello\r\n0\r\n\r\n";
  EXPECT_EQ(make_error_code(HttpParserErrorCodes::BAD_REQUEST), parseResponse(raw, response));
}

TEST(HttpParserLimits, PrintsAndParsesNewStatuses) {
  cn::HttpResponse badRequest;
  badRequest.setStatus(cn::HttpResponse::STATUS_400);
  std::ostringstream badOut;
  badOut << badRequest;
  EXPECT_EQ(0u, badOut.str().find("HTTP/1.1 400 Bad Request\r\n"));

  cn::HttpResponse tooLarge;
  tooLarge.setStatus(cn::HttpResponse::STATUS_413);
  std::ostringstream largeOut;
  largeOut << tooLarge;
  EXPECT_EQ(0u, largeOut.str().find("HTTP/1.1 413 Content Too Large\r\n"));

  cn::HttpResponse parsed;
  ASSERT_FALSE(parseResponse(largeOut.str(), parsed));
  EXPECT_EQ(cn::HttpResponse::STATUS_413, parsed.getStatus());
}

TEST(HttpParserLimits, ServerReadSilenceIsSixtySeconds) {
  EXPECT_EQ(std::chrono::seconds(60), cn::HTTP_SERVER_READ_SILENCE);
}
