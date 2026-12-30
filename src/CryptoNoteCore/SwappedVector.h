// Copyright (c) 2011-2017 The Cryptonote developers
// Copyright (c) 2017-2018 The Circle Foundation & Conceal Devs
// Copyright (c) 2018-2023 Conceal Network & Conceal Devs
//
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#pragma once

#include <cstdint>
#include <cstddef>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <list>
#include <map>
#include <algorithm>
#include <string>
#include <utility>
#include <vector>
#include <cstdio>
#include <functional>
#include "Common/StdInputStream.h"
#include "Common/StdOutputStream.h"
#include "Serialization/BinaryInputStreamSerializer.h"
#include "Serialization/BinaryOutputStreamSerializer.h"

// Repair of the items and indexes files, used by the recovering SwappedVector::open.
namespace swapped_vector {
// Upper bound for one record while its bytes are not trusted, several times the largest valid
// block.
constexpr uint64_t MAX_RECORD_SIZE = 16 * 1024 * 1024;

using Report = std::function<void(const std::string&)>;

struct RecordPosition {
  uint64_t index = 0;
  uint64_t previousOffset = 0;
  uint64_t offset = 0;
  // Bytes from offset that the record may use.
  uint64_t limit = 0;
};

// Returns the size of the record at the position, or 0 when it is damaged.
using RecordCheck = std::function<uint64_t(std::istream&, const RecordPosition&)>;

// Ends after limit bytes, so a damaged record cannot read into the next one.
class RecordStream : public common::IInputStream {
public:
  RecordStream(std::istream& in, uint64_t limit);
  size_t readSome(void* data, size_t size) override;
  uint64_t remaining() const;

private:
  std::istream& m_in;
  uint64_t m_remaining;
};

// Refuses an array with more items than the record has bytes left. Arrays are allocated at their
// declared size before they are read, so garbage could otherwise exhaust the memory.
class RecordSerializer : public cn::BinaryInputStreamSerializer {
public:
  explicit RecordSerializer(RecordStream& stream);
  bool beginArray(size_t& size, common::StringView name) override;

private:
  RecordStream& m_stream;
};

// Returns the number of bytes parsed into item, or 0 when they are not a record.
template <class T>
uint64_t readRecord(std::istream& file, uint64_t offset, uint64_t limit, T& item) {
  limit = std::min(limit, MAX_RECORD_SIZE);
  file.clear();
  file.seekg(static_cast<std::streamoff>(offset));
  RecordStream stream(file, limit);
  RecordSerializer archive(stream);
  try {
    T parsed;
    serialize(parsed, archive);
    std::swap(item, parsed);
  } catch (const std::exception&) {
    return 0;
  }
  return limit - stream.remaining();
}

// The records that a repair keeps.
struct RepairPlan {
  bool isDamaged = false;
  bool indexExists = false;
  // False when the index has no usable record count. The scan then has no upper limit.
  bool hasListedCount = false;
  uint64_t listedCount = 0;
  // Leading records of sizes that come from the index. The scan found the others.
  uint64_t indexedCount = 0;
  std::vector<uint32_t> sizes;
  // Sum of sizes.
  uint64_t end = 0;
  uint64_t itemsFileSize = 0;
  uint64_t recoveredPastIndex = 0;
  std::vector<std::string> dropSummaries;

  uint64_t droppedCount() const;
};

// Finds the longest usable run of records from the start. Never writes. Records after the usable
// index entries must pass the check, and a plausible record count in the index limits them.
// minimumRecordSize must not be 0. False when the files cannot be used.
bool planRepair(const std::string& itemFileName, const std::string& indexFileName,
                const RecordCheck& check, uint64_t minimumRecordSize, const Report& report,
                RepairPlan& plan);

// Leaves healthy files alone. Otherwise writes the planned index and moves the bytes after the kept
// records aside. When it fails the files are unchanged, unless only shortening the items file
// failed.
bool applyRepair(const std::string& itemFileName, const std::string& indexFileName,
                 const RepairPlan& plan, const Report& report);
} // namespace swapped_vector

template<class T> class SwappedVector {
public:
  using value_type = T;
  // Decides whether an item that parsed belongs at the index. previous is null for the first item.
  using ItemCheck = std::function<bool(const T* previous, const T& item, uint64_t index)>;

  class const_iterator {
  public:
    using difference_type = ptrdiff_t;
    using iterator_category = std::random_access_iterator_tag;
    using pointer = const T *;
    using reference = const T &;
    using value_type = T;

    const_iterator() = default;

    const_iterator(SwappedVector* swappedVector, size_t index) : m_swappedVector(swappedVector), m_index(index) {
    }

    bool operator!=(const const_iterator& other) const {
      return m_index != other.m_index;
    }

    bool operator<(const const_iterator& other) const {
      return m_index < other.m_index;
    }

    bool operator<=(const const_iterator& other) const {
      return m_index <= other.m_index;
    }

    bool operator==(const const_iterator& other) const {
      return m_index == other.m_index;
    }

    bool operator>(const const_iterator& other) const {
      return m_index > other.m_index;
    }

    bool operator>=(const const_iterator& other) const {
      return m_index >= other.m_index;
    }

    const_iterator& operator++() {
      ++m_index;
      return *this;
    }

    const_iterator operator++(int) {
      const_iterator i = *this;
      ++m_index;
      return i;
    }

    const_iterator& operator--() {
      --m_index;
      return *this;
    }

    const_iterator operator--(int) {
      const_iterator i = *this;
      --m_index;
      return i;
    }

    const_iterator& operator+=(difference_type n) {
      m_index += n;
      return *this;
    }

    const_iterator& operator-=(difference_type n) {
      m_index -= n;
      return *this;
    }

    const_iterator operator+(difference_type n) const {
      return const_iterator(m_swappedVector, m_index + n);
    }

    friend const_iterator operator+(difference_type n, const const_iterator& i) {
      return const_iterator(i.m_swappedVector, n + i.m_index);
    }

    difference_type operator-(const const_iterator& other) const {
      return m_index - other.m_index;
    }

    const_iterator& operator-(difference_type n) const {
      return const_iterator(m_swappedVector, m_index - n);
    }

    const T& operator*() const {
      return (*m_swappedVector)[m_index];
    }

    const T* operator->() const {
      return &(*m_swappedVector)[m_index];
    }

    const T& operator[](difference_type offset) const {
      return (*m_swappedVector)[m_index + offset];
    }

    size_t index() const {
      return m_index;
    }

  private:
    SwappedVector* m_swappedVector;
    size_t m_index;
  };

  SwappedVector();
  SwappedVector(const SwappedVector&) = delete;
  ~SwappedVector();
  SwappedVector& operator=(const SwappedVector&) = delete;

  bool open(const std::string& itemFileName, const std::string& indexFileName, size_t poolSize);
  // Repairs damaged files before opening them. No item may be smaller than minimumItemSize.
  bool open(const std::string& itemFileName, const std::string& indexFileName, size_t poolSize,
            const ItemCheck& isValid, uint64_t minimumItemSize,
            const swapped_vector::Report& report);
  // Finds what that open would keep, without writing.
  static bool planRepair(const std::string& itemFileName, const std::string& indexFileName,
                         const ItemCheck& isValid, uint64_t minimumItemSize,
                         const swapped_vector::Report& report, swapped_vector::RepairPlan& plan);
  void close();

  bool empty() const;
  uint64_t size() const;
  const_iterator begin();
  const_iterator end();
  const T& operator[](uint64_t index);
  const T& front();
  const T& back();
  void clear();
  void pop_back();
  void push_back(const T& item);
  void replace(uint64_t index, const T &item);

private:
  struct ItemEntry;
  struct CacheEntry;

  struct ItemEntry {
  public:
    T item;
    typename std::list<CacheEntry>::iterator cacheIter;
  };

  struct CacheEntry {
  public:
    typename std::map<uint64_t, ItemEntry>::iterator itemIter;
  };

  std::fstream m_itemsFile;
  std::fstream m_indexesFile;
  size_t m_poolSize;
  std::vector<uint64_t> m_offsets;
  uint64_t m_itemsFileSize;
  std::map<uint64_t, ItemEntry> m_items;
  std::list<CacheEntry> m_cache;
  uint64_t m_cacheHits = 0;
  uint64_t m_cacheMisses = 0;

  T* prepare(uint64_t index);
};

template<class T> SwappedVector<T>::SwappedVector() = default;

template<class T> SwappedVector<T>::~SwappedVector() {
  close();
}

template<class T> bool SwappedVector<T>::open(const std::string& itemFileName, const std::string& indexFileName, size_t poolSize) {
  if (poolSize == 0) {
    return false;
  }

  m_itemsFile.open(itemFileName, std::ios::in | std::ios::out | std::ios::binary);
  m_indexesFile.open(indexFileName, std::ios::in | std::ios::out | std::ios::binary);
  if (m_itemsFile && m_indexesFile) {
    uint64_t count;
    m_indexesFile.read(reinterpret_cast<char*>(&count), sizeof count);
    if (!m_indexesFile) {
      return false;
    }

    std::vector<uint64_t> offsets;
    uint64_t itemsFileSize = 0;
    for (uint64_t i = 0; i < count; ++i) {
      uint32_t itemSize;
      m_indexesFile.read(reinterpret_cast<char*>(&itemSize), sizeof itemSize);
      if (!m_indexesFile) {
        return false;
      }

      offsets.emplace_back(itemsFileSize);
      itemsFileSize += itemSize;
    }

    m_offsets.swap(offsets);
    m_itemsFileSize = itemsFileSize;
  } else {
    m_itemsFile.open(itemFileName, std::ios::out | std::ios::binary);
    m_itemsFile.close();
    m_itemsFile.open(itemFileName, std::ios::in | std::ios::out | std::ios::binary);
    m_indexesFile.open(indexFileName, std::ios::out | std::ios::binary);
    uint64_t count = 0;
    m_indexesFile.write(reinterpret_cast<char*>(&count), sizeof count);
    if (!m_indexesFile) {
      return false;
    }

    m_indexesFile.close();
    m_indexesFile.open(indexFileName, std::ios::in | std::ios::out | std::ios::binary);
    m_offsets.clear();
    m_itemsFileSize = 0;
  }

  m_poolSize = poolSize;
  m_items.clear();
  m_cache.clear();
  m_cacheHits = 0;
  m_cacheMisses = 0;
  return true;
}

template<class T> bool SwappedVector<T>::open(const std::string& itemFileName, const std::string& indexFileName,
                                                size_t poolSize, const ItemCheck& isValid,
                                                uint64_t minimumItemSize,
                                                const swapped_vector::Report& report) {
  swapped_vector::RepairPlan plan;
  return planRepair(itemFileName, indexFileName, isValid, minimumItemSize, report, plan) &&
         swapped_vector::applyRepair(itemFileName, indexFileName, plan, report) &&
         open(itemFileName, indexFileName, poolSize);
}

template<class T> bool SwappedVector<T>::planRepair(const std::string& itemFileName,
                                                    const std::string& indexFileName,
                                                    const ItemCheck& isValid,
                                                    uint64_t minimumItemSize,
                                                    const swapped_vector::Report& report,
                                                    swapped_vector::RepairPlan& plan) {
  // The item before the checked one. A forward scan finds it here instead of reading it again.
  T previous;
  uint64_t previousOffset = 0;
  bool hasPrevious = false;

  const auto check = [&](std::istream& file,
                         const swapped_vector::RecordPosition& position) -> uint64_t {
    if (position.index != 0 && !(hasPrevious && previousOffset == position.previousOffset)) {
      const uint64_t previousSize = position.offset - position.previousOffset;
      hasPrevious = swapped_vector::readRecord(file, position.previousOffset, previousSize,
                                               previous) == previousSize;
      previousOffset = position.previousOffset;
      if (!hasPrevious) {
        return 0;
      }
    }

    T item;
    const uint64_t size = swapped_vector::readRecord(file, position.offset, position.limit, item);
    if (size == 0 || !isValid(position.index == 0 ? nullptr : &previous, item, position.index)) {
      return 0;
    }

    std::swap(previous, item);
    previousOffset = position.offset;
    hasPrevious = true;
    return size;
  };

  return swapped_vector::planRepair(itemFileName, indexFileName, check, minimumItemSize, report,
                                    plan);
}

template<class T> void SwappedVector<T>::close() {
  if (m_indexesFile.is_open())
  {
    m_indexesFile.close();
  }
  if (m_itemsFile.is_open())
  {
    m_itemsFile.close();
  }
  std::cout << "SwappedVector cache hits: " << m_cacheHits << ", misses: " << m_cacheMisses << " (" << std::fixed << std::setprecision(2) << static_cast<double>(m_cacheMisses) / (m_cacheHits + m_cacheMisses) * 100 << "%)" << std::endl;
}

template<class T> bool SwappedVector<T>::empty() const {
  return m_offsets.empty();
}

template<class T> uint64_t SwappedVector<T>::size() const {
  return m_offsets.size();
}

template<class T> typename SwappedVector<T>::const_iterator SwappedVector<T>::begin() {
  return const_iterator(this, 0);
}

template<class T> typename SwappedVector<T>::const_iterator SwappedVector<T>::end() {
  return const_iterator(this, m_offsets.size());
}

template<class T> const T& SwappedVector<T>::operator[](uint64_t index) {
  auto itemIter = m_items.find(index);
  if (itemIter != m_items.end()) {
    if (itemIter->second.cacheIter != --m_cache.end()) {
      m_cache.splice(m_cache.end(), m_cache, itemIter->second.cacheIter);
    }

    ++m_cacheHits;
    return itemIter->second.item;
  }

  if (index >= m_offsets.size()) {
    throw std::runtime_error("SwappedVector::operator[]");
  }

  if (!m_itemsFile) {
    throw std::runtime_error("SwappedVector::operator[]");
  }

  m_itemsFile.seekg(m_offsets[index]);
  T tempItem;
  
  common::StdInputStream stream(m_itemsFile);
  cn::BinaryInputStreamSerializer archive(stream);
  serialize(tempItem, archive);

  T* item = prepare(index);
  std::swap(tempItem, *item);
  ++m_cacheMisses;
  return *item;
}

template<class T> const T& SwappedVector<T>::front() {
  return operator[](0);
}

template<class T> const T& SwappedVector<T>::back() {
  return operator[](m_offsets.size() - 1);
}

template<class T> void SwappedVector<T>::clear() {
  if (!m_indexesFile) {
    throw std::runtime_error("SwappedVector::clear");
  }

  m_indexesFile.seekp(0);
  uint64_t count = 0;
  m_indexesFile.write(reinterpret_cast<char*>(&count), sizeof count);
  if (!m_indexesFile) {
    throw std::runtime_error("SwappedVector::clear");
  }

  m_offsets.clear();
  m_itemsFileSize = 0;
  m_items.clear();
  m_cache.clear();
}

template<class T> void SwappedVector<T>::pop_back() {
  if (!m_indexesFile) {
    throw std::runtime_error("SwappedVector::pop_back");
  }

  m_indexesFile.seekp(0);
  uint64_t count = m_offsets.size() - 1;
  m_indexesFile.write(reinterpret_cast<char*>(&count), sizeof count);
  if (!m_indexesFile) {
    throw std::runtime_error("SwappedVector::pop_back");
  }

  m_itemsFileSize = m_offsets.back();
  m_offsets.pop_back();
  auto itemIter = m_items.find(m_offsets.size());
  if (itemIter != m_items.end()) {
    m_cache.erase(itemIter->second.cacheIter);
    m_items.erase(itemIter);
  }
}

template<class T> void SwappedVector<T>::push_back(const T& item) {
  uint64_t itemsFileSize;

  {
    if (!m_itemsFile) {
      throw std::runtime_error("SwappedVector::push_back");
    }

    m_itemsFile.seekp(m_itemsFileSize);

    common::StdOutputStream stream(m_itemsFile);
    cn::BinaryOutputStreamSerializer archive(stream);
    serialize(const_cast<T&>(item), archive);

    itemsFileSize = m_itemsFile.tellp();
  }

  {
    if (!m_indexesFile) {
      throw std::runtime_error("SwappedVector::push_back");
    }

    m_indexesFile.seekp(sizeof(uint64_t) + sizeof(uint32_t) * m_offsets.size());
    uint32_t itemSize = static_cast<uint32_t>(itemsFileSize - m_itemsFileSize);
    m_indexesFile.write(reinterpret_cast<char*>(&itemSize), sizeof itemSize);
    if (!m_indexesFile) {
      throw std::runtime_error("SwappedVector::push_back");
    }

    m_indexesFile.seekp(0);
    uint64_t count = m_offsets.size() + 1;
    m_indexesFile.write(reinterpret_cast<char*>(&count), sizeof count);
    if (!m_indexesFile) {
      throw std::runtime_error("SwappedVector::push_back");
    }
  }

  m_offsets.push_back(m_itemsFileSize);
  m_itemsFileSize = itemsFileSize;

  T* newItem = prepare(m_offsets.size() - 1);
  *newItem = item;
}

template<class T> void SwappedVector<T>::replace(uint64_t index, const T& item) {
  if (!m_itemsFile)
  {
    throw std::runtime_error("SwappedVector::replace");
  }

  m_itemsFile.seekp(m_offsets[index]);

  common::StdOutputStream stream(m_itemsFile);
  cn::BinaryOutputStreamSerializer archive(stream);
  serialize(const_cast<T &>(item), archive);
}

template<class T> T* SwappedVector<T>::prepare(uint64_t index) {
  if (m_items.size() == m_poolSize) {
    auto cacheIter = m_cache.begin();
    m_items.erase(cacheIter->itemIter);
    m_cache.erase(cacheIter);
  }

  auto itemIter = m_items.insert(std::make_pair(index, ItemEntry()));
  CacheEntry cacheEntry = { itemIter.first };
  auto cacheIter = m_cache.insert(m_cache.end(), cacheEntry);
  itemIter.first->second.cacheIter = cacheIter;
  return &itemIter.first->second.item;
}
