// Copyright (c) 2012-2017 The Cryptonote developers
// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/lexical_cast.hpp>
#include "gtest/gtest.h"

#include "Common/MemoryInputStream.h"
#include "P2p/LevinProtocol.h"
#include "P2p/P2pProtocolDefinitions.h"
#include "Serialization/KVBinaryCommon.h"
#include "Serialization/KVBinaryInputStreamSerializer.h"
#include "Serialization/KVBinaryOutputStreamSerializer.h"
#include "Serialization/SerializationOverloads.h"
#include "Serialization/SerializationTools.h"

using namespace cn;

namespace cn {

struct TestElement {
  std::string name;
  uint32_t nonce;
  std::array<uint8_t, 16> blob;
  std::vector<uint32_t> u32array;

  bool operator == (const TestElement& other) const {
    return 
      name == other.name && 
      nonce == other.nonce &&
      blob == other.blob && 
      u32array == other.u32array;
  }

  void serialize(ISerializer& s) {
    s(name, "name");
    s(nonce, "nonce");
    s.binary(blob.data(), blob.size(), "blob");
    serializeAsBinary(u32array, "u32array", s);
  }
};

struct TestStruct {
  uint8_t u8;
  uint32_t u32;
  uint64_t u64;
  std::vector<TestElement> vec1;
  std::vector<TestElement> vec2;
  TestElement root;

  bool operator == (const TestStruct& other) const {
    return
      root == other.root &&
      u8 == other.u8 &&
      u32 == other.u32 &&
      u64 == other.u64 &&
      vec1 == other.vec1 &&
      vec2 == other.vec2;
  }

  void serialize(ISerializer& s) {
    s(root, "root");
    s(vec1, "vec1");
    s(vec2, "vec2");
    s(u8, "u8");
    s(u32, "u32");
    s(u64, "u64");
  }

};

}

typedef std::chrono::high_resolution_clock hclock;

class HiResTimer {
public:
  HiResTimer() : 
    start(hclock::now()) {}

  std::chrono::duration<double> duration() {
    return hclock::now() - start;
  }

private:
  hclock::time_point start;
};

TEST(KVSerialize, Simple) {
  TestElement testData1, testData2;

  testData1.name = "hello";
  testData1.nonce = 12345;
  testData1.u32array.resize(128);

  testData2.name = "bye";
  testData2.nonce = 54321;

  std::string buf = cn::storeToBinaryKeyValue(testData1);
  ASSERT_TRUE(cn::loadFromBinaryKeyValue(testData2, buf));
  EXPECT_EQ(testData1, testData2);
}

TEST(KVSerialize, BigCollection) {
  TestStruct ts1;

  ts1.u8 = 100;
  ts1.u32 = 0xff0000;
  ts1.u64 = 1ULL << 60;
  ts1.root.name = "hello";

  TestElement sample;
  sample.nonce = 101;
  ts1.vec1.resize(0x10000 >> 2, sample);

  TestStruct ts2;

  std::string buf = cn::storeToBinaryKeyValue(ts1);
  ASSERT_TRUE(cn::loadFromBinaryKeyValue(ts2, buf));
  EXPECT_EQ(ts1, ts2);
}

namespace {

void appendStorageHeader(BinaryArray& body) {
  KVBinaryStorageBlockHeader hdr;
  hdr.m_signature_a = PORTABLE_STORAGE_SIGNATUREA;
  hdr.m_signature_b = PORTABLE_STORAGE_SIGNATUREB;
  hdr.m_ver = PORTABLE_STORAGE_FORMAT_VER;

  const size_t offset = body.size();
  body.resize(offset + sizeof(hdr));
  std::memcpy(body.data() + offset, &hdr, sizeof(hdr));
}

BinaryArray buildNestedObjects(size_t nestedLevels) {
  BinaryArray body;
  appendStorageHeader(body);

  const uint8_t countOne = static_cast<uint8_t>((1u << 2) | PORTABLE_RAW_SIZE_MARK_BYTE);
  const uint8_t countZero = static_cast<uint8_t>(PORTABLE_RAW_SIZE_MARK_BYTE);

  for (size_t i = 0; i < nestedLevels; ++i) {
    body.push_back(countOne);
    body.push_back(1);
    body.push_back(static_cast<uint8_t>('a'));
    body.push_back(BIN_KV_SERIALIZE_TYPE_OBJECT);
  }
  body.push_back(countZero);
  return body;
}

BinaryArray buildNestedArrays(size_t nestedLevels) {
  BinaryArray body;
  appendStorageHeader(body);

  const uint8_t countOne = static_cast<uint8_t>((1u << 2) | PORTABLE_RAW_SIZE_MARK_BYTE);
  const uint8_t countZero = static_cast<uint8_t>(PORTABLE_RAW_SIZE_MARK_BYTE);

  if (nestedLevels == 0) {
    body.push_back(countZero);
    return body;
  }

  body.push_back(countOne);
  body.push_back(1);
  body.push_back(static_cast<uint8_t>('a'));
  body.push_back(static_cast<uint8_t>(BIN_KV_SERIALIZE_FLAG_ARRAY | BIN_KV_SERIALIZE_TYPE_ARRAY));

  for (size_t i = 1; i < nestedLevels; ++i) {
    body.push_back(countOne);
  }
  body.push_back(countZero);
  return body;
}

}

TEST(KVSerialize, ObjectNestingDepthBoundary) {
  const BinaryArray atLimit = buildNestedObjects(21);
  common::MemoryInputStream atLimitStream(atLimit.data(), atLimit.size());
  EXPECT_NO_THROW({
    KVBinaryInputStreamSerializer serializer(atLimitStream);
  });

  const BinaryArray overLimit = buildNestedObjects(22);
  common::MemoryInputStream overLimitStream(overLimit.data(), overLimit.size());
  EXPECT_THROW({
    KVBinaryInputStreamSerializer serializer(overLimitStream);
  }, std::runtime_error);
}

TEST(KVSerialize, ArrayNestingDepthBoundary) {
  const BinaryArray atLimit = buildNestedArrays(31);
  common::MemoryInputStream atLimitStream(atLimit.data(), atLimit.size());
  EXPECT_NO_THROW({
    KVBinaryInputStreamSerializer serializer(atLimitStream);
  });

  const BinaryArray overLimit = buildNestedArrays(32);
  common::MemoryInputStream overLimitStream(overLimit.data(), overLimit.size());
  EXPECT_THROW({
    KVBinaryInputStreamSerializer serializer(overLimitStream);
  }, std::runtime_error);
}

TEST(KVSerialize, LevinDecodeRejectsDeepNesting) {
  COMMAND_HANDSHAKE::request req{};
  req.node_data.version = 1;
  req.node_data.peer_id = 42;
  req.node_data.local_time = 123456789;
  req.node_data.my_port = 15000;
  req.payload_data.current_height = 100;

  const BinaryArray encoded = LevinProtocol::encode(req);
  COMMAND_HANDSHAKE::request decoded{};
  ASSERT_TRUE(LevinProtocol::decode(encoded, decoded));
  EXPECT_EQ(req.node_data.version, decoded.node_data.version);
  EXPECT_EQ(req.node_data.peer_id, decoded.node_data.peer_id);
  EXPECT_EQ(req.payload_data.current_height, decoded.payload_data.current_height);

  const BinaryArray overDeepObjects = buildNestedObjects(22);
  COMMAND_HANDSHAKE::request rejected{};
  EXPECT_FALSE(LevinProtocol::decode(overDeepObjects, rejected));

  const BinaryArray extremeObjects = buildNestedObjects(10000);
  EXPECT_FALSE(LevinProtocol::decode(extremeObjects, rejected));

  const BinaryArray overDeepArrays = buildNestedArrays(32);
  EXPECT_FALSE(LevinProtocol::decode(overDeepArrays, rejected));
}
