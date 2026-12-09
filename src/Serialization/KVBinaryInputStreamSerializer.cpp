// Copyright (c) 2011-2017 The Cryptonote developers
// Copyright (c) 2017-2018 The Circle Foundation & Conceal Devs
// Copyright (c) 2018-2023 Conceal Network & Conceal Devs
//
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "KVBinaryInputStreamSerializer.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <stdexcept>
#include <Common/StreamTools.h>
#include "KVBinaryCommon.h"

using namespace common;
using namespace cn;

namespace {

template <typename T>
T readPod(common::IInputStream& s) {
  T v;
  read(s, &v, sizeof(T));
  return v;
}

template <typename T, typename JsonT = T>
JsonValue readPodJson(common::IInputStream& s) {
  JsonValue jv;
  jv = static_cast<JsonT>(readPod<T>(s));
  return jv;
}

template <typename T>
JsonValue readIntegerJson(common::IInputStream& s) {
  return readPodJson<T, int64_t>(s);
}

size_t readVarint(common::IInputStream& s) {
  uint8_t b = read<uint8_t>(s);
  uint8_t size_mask = b & PORTABLE_RAW_SIZE_MARK_MASK;
  size_t bytesLeft = 0;

  switch (size_mask){
  case PORTABLE_RAW_SIZE_MARK_BYTE:
    bytesLeft = 0;
    break;
  case PORTABLE_RAW_SIZE_MARK_WORD:
    bytesLeft = 1;
    break;
  case PORTABLE_RAW_SIZE_MARK_DWORD:
    bytesLeft = 3;
    break;
  case PORTABLE_RAW_SIZE_MARK_INT64:
    bytesLeft = 7;
    break;
  }

  size_t value = b;

  for (size_t i = 1; i <= bytesLeft; ++i) {
    size_t n = read<uint8_t>(s);
    value |= n << (i * 8);
  }

  value >>= 2;
  return value;
}

std::string readString(common::IInputStream& s) {
  auto size = readVarint(s);
  if (size > 128*1024*1024) {
    throw std::runtime_error("string size is too big");
  }

  std::string str;
  str.resize(size);
  if (size) {
    read(s, &str[0], size);
  }
  return str;
}

JsonValue readStringJson(common::IInputStream& s) {
  return JsonValue(readString(s));
}

void readName(common::IInputStream& s, std::string& name) {
  uint8_t len = readPod<uint8_t>(s);
  if (len) {
    name.resize(len);
    read(s, &name[0], len);
  }
}

// Bound recursive KVBinary nesting. Parsing runs on a dispatcher fiber stack
// (512 KB on Linux/OS X; 16 KB commit / 2 MB reserve on Windows) before command
// handlers run.
constexpr size_t MAX_PARSE_DEPTH = 64;

// Bound total JsonValue container insertions (array elements plus section entries)
// materialized per parse. Caps heap growth from declared counts independently of
// wire size.
constexpr size_t MAX_PARSE_ELEMENTS = 2 * 1024 * 1024;

JsonValue loadValue(common::IInputStream& stream, uint8_t type, size_t depth,
                    size_t& elementBudget);
JsonValue loadSection(common::IInputStream& stream, size_t depth, size_t& elementBudget);
JsonValue loadEntry(common::IInputStream& stream, size_t depth, size_t& elementBudget);
JsonValue loadArray(common::IInputStream& stream, uint8_t itemType, size_t depth,
                    size_t& elementBudget);


JsonValue loadSection(common::IInputStream& stream, size_t depth, size_t& elementBudget) {
  if (depth >= MAX_PARSE_DEPTH) {
    throw std::runtime_error("KVBinary nesting depth exceeded");
  }

  JsonValue sec(JsonValue::OBJECT);
  size_t count = readVarint(stream);
  if (count > elementBudget) {
    throw std::runtime_error("KVBinary element budget exceeded");
  }
  std::string name;

  while (count--) {
    if (elementBudget == 0) {
      throw std::runtime_error("KVBinary element budget exceeded");
    }
    --elementBudget;
    readName(stream, name);
    sec.insert(name, loadEntry(stream, depth + 1, elementBudget));
  }

  return sec;
}

JsonValue loadValue(common::IInputStream& stream, uint8_t type, size_t depth,
                    size_t& elementBudget) {
  if (depth >= MAX_PARSE_DEPTH) {
    throw std::runtime_error("KVBinary nesting depth exceeded");
  }

  switch (type) {
  case BIN_KV_SERIALIZE_TYPE_INT64:  return readIntegerJson<int64_t>(stream);
  case BIN_KV_SERIALIZE_TYPE_INT32:  return readIntegerJson<int32_t>(stream);
  case BIN_KV_SERIALIZE_TYPE_INT16:  return readIntegerJson<int16_t>(stream);
  case BIN_KV_SERIALIZE_TYPE_INT8:   return readIntegerJson<int8_t>(stream);
  case BIN_KV_SERIALIZE_TYPE_UINT64: return readIntegerJson<uint64_t>(stream);
  case BIN_KV_SERIALIZE_TYPE_UINT32: return readIntegerJson<uint32_t>(stream);
  case BIN_KV_SERIALIZE_TYPE_UINT16: return readIntegerJson<uint16_t>(stream);
  case BIN_KV_SERIALIZE_TYPE_UINT8:  return readIntegerJson<uint8_t>(stream);
  case BIN_KV_SERIALIZE_TYPE_DOUBLE: return readPodJson<double>(stream);
  case BIN_KV_SERIALIZE_TYPE_BOOL:   return JsonValue(read<uint8_t>(stream) != 0);
  case BIN_KV_SERIALIZE_TYPE_STRING: return readStringJson(stream);
  case BIN_KV_SERIALIZE_TYPE_OBJECT: return loadSection(stream, depth + 1, elementBudget);
  case BIN_KV_SERIALIZE_TYPE_ARRAY:  return loadArray(stream, type, depth + 1, elementBudget);
  default:
    throw std::runtime_error("Unknown data type");
  }
}

JsonValue loadEntry(common::IInputStream& stream, size_t depth, size_t& elementBudget) {
  if (depth >= MAX_PARSE_DEPTH) {
    throw std::runtime_error("KVBinary nesting depth exceeded");
  }

  uint8_t type = readPod<uint8_t>(stream);

  if (type & BIN_KV_SERIALIZE_FLAG_ARRAY) {
    type &= ~BIN_KV_SERIALIZE_FLAG_ARRAY;
    return loadArray(stream, type, depth + 1, elementBudget);
  }

  return loadValue(stream, type, depth + 1, elementBudget);
}

JsonValue loadArray(common::IInputStream& stream, uint8_t itemType, size_t depth,
                    size_t& elementBudget) {
  if (depth >= MAX_PARSE_DEPTH) {
    throw std::runtime_error("KVBinary nesting depth exceeded");
  }

  JsonValue arr(JsonValue::ARRAY);
  size_t count = readVarint(stream);
  if (count > elementBudget) {
    throw std::runtime_error("KVBinary element budget exceeded");
  }

  while (count--) {
    if (elementBudget == 0) {
      throw std::runtime_error("KVBinary element budget exceeded");
    }
    --elementBudget;
    arr.pushBack(loadValue(stream, itemType, depth + 1, elementBudget));
  }

  return arr;
}


JsonValue parseBinary(common::IInputStream& stream) {
  auto hdr = readPod<KVBinaryStorageBlockHeader>(stream);

  if (
    hdr.m_signature_a != PORTABLE_STORAGE_SIGNATUREA ||
    hdr.m_signature_b != PORTABLE_STORAGE_SIGNATUREB) {
    throw std::runtime_error("Invalid binary storage signature");
  }

  if (hdr.m_ver != PORTABLE_STORAGE_FORMAT_VER) {
    throw std::runtime_error("Unknown binary storage format version");
  }

  size_t elementBudget = MAX_PARSE_ELEMENTS;
  return loadSection(stream, 0, elementBudget);
}

}

KVBinaryInputStreamSerializer::KVBinaryInputStreamSerializer(common::IInputStream& strm) : JsonInputValueSerializer(parseBinary(strm)) {
}

bool KVBinaryInputStreamSerializer::binary(void* value, size_t size, common::StringView name) {
  std::string str;

  if (!(*this)(str, name)) {
    return false;
  }

  if (str.size() != size) {
    throw std::runtime_error("Binary block size mismatch");
  }

  memcpy(value, str.data(), size);
  return true;
}

bool KVBinaryInputStreamSerializer::binary(std::string& value, common::StringView name) {
  return (*this)(value, name); // load as string
}

