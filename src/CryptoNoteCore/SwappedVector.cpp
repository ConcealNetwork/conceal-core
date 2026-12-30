// Copyright (c) 2011-2017 The Cryptonote developers
// Copyright (c) 2017-2018 The Circle Foundation & Conceal Devs
// Copyright (c) 2018-2026 Conceal Network & Conceal Devs
//
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "SwappedVector.h"

#include <algorithm>
#include <ctime>
#include <stdexcept>

#include <boost/filesystem.hpp>

#include "Common/Util.h"

namespace swapped_vector {
namespace {
const uint64_t SCAN_REPORT_INTERVAL = 100000;
const size_t COPY_BUFFER_SIZE = 1024 * 1024;

struct FileState {
  bool exists = false;
  uint64_t size = 0;
};

// False when the file exists but cannot be opened for reading and writing.
bool probeFile(const std::string& fileName, FileState& state) {
  boost::system::error_code ec;
  const boost::filesystem::file_status status = boost::filesystem::status(fileName, ec);
  if (status.type() == boost::filesystem::file_not_found) {
    return true;
  }
  if (!boost::filesystem::is_regular_file(status)) {
    return false;
  }

  std::fstream file(fileName, std::ios::in | std::ios::out | std::ios::binary);
  if (!file) {
    return false;
  }

  state.exists = true;
  state.size = boost::filesystem::file_size(fileName, ec);
  return !ec;
}

// Reads the record count, and the leading entries that are complete, not zero, and inside the items
// file. Leaves the plan without a count when the index has no complete header, or when the items
// file is too small for that many records.
void readIndex(const std::string& indexFileName, const std::string& itemFileName, uint64_t fileSize,
               uint64_t minimumRecordSize, const Report& report, RepairPlan& plan) {
  std::ifstream file(indexFileName, std::ios::binary);
  uint64_t count = 0;
  if (fileSize < sizeof count || !file.read(reinterpret_cast<char*>(&count), sizeof count)) {
    report(indexFileName + " is missing or has no complete header");
    return;
  }
  if (count > plan.itemsFileSize / minimumRecordSize) {
    report(indexFileName + " lists " + std::to_string(count) +
           " records, more than the stored bytes can hold; it is ignored");
    return;
  }

  plan.hasListedCount = true;
  plan.listedCount = count;
  const uint64_t storedEntries = (fileSize - sizeof count) / sizeof(uint32_t);
  const size_t toRead = static_cast<size_t>(std::min(count, storedEntries));
  std::vector<uint32_t> entries(toRead);
  if (toRead > 0) {
    file.read(reinterpret_cast<char*>(entries.data()),
              static_cast<std::streamsize>(toRead * sizeof(uint32_t)));
  }

  if (storedEntries < count) {
    const uint64_t missing = count - storedEntries;
    plan.dropSummaries.push_back(std::to_string(missing) + ": incomplete blockindexes.dat");
  }

  uint64_t offset = 0;
  size_t usable = 0;
  for (size_t index = 0; index < entries.size(); ++index) {
    const uint32_t itemSize = entries[index];
    if (itemSize == 0) {
      plan.dropSummaries.push_back("1: zero size entry at height " + std::to_string(index));
      break;
    }
    if (offset + itemSize > plan.itemsFileSize) {
      if (storedEntries >= count && index < count) {
        report(itemFileName + " is shorter than " + indexFileName + " expects (" +
               std::to_string(count) + " records listed, " + std::to_string(plan.itemsFileSize) +
               " bytes in " + itemFileName + ")");
      }
      plan.dropSummaries.push_back("1: incomplete in " + itemFileName + " at height " +
                                   std::to_string(index));
      break;
    }
    plan.sizes.push_back(itemSize);
    offset += itemSize;
    usable = index + 1;
  }
  plan.end = offset;
}

bool isLastRecordValid(std::istream& items, const RepairPlan& plan, const RecordCheck& check) {
  const size_t last = plan.sizes.size() - 1;
  RecordPosition position;
  position.index = last;
  position.offset = plan.end - plan.sizes[last];
  position.previousOffset = last == 0 ? 0 : position.offset - plan.sizes[last - 1];
  position.limit = plan.sizes[last];
  return check(items, position) == plan.sizes[last];
}

bool isFirstRecordValid(std::istream& items, const RepairPlan& plan, const RecordCheck& check) {
  RecordPosition position;
  position.limit = plan.sizes.front();
  return check(items, position) == plan.sizes.front();
}

// Adds the records after the planned ones, up to the first that fails or to the listed count.
// Records past that count were removed by a rollback, and still pass the check.
void scanRecords(std::istream& items, const RecordCheck& check, const Report& report,
                 RepairPlan& plan) {
  const uint64_t maximumCount = plan.hasListedCount ? plan.listedCount : UINT64_MAX;
  RecordPosition position;
  position.index = plan.sizes.size();
  position.previousOffset = plan.sizes.empty() ? 0 : plan.end - plan.sizes.back();
  position.offset = plan.end;
  while (position.index < maximumCount && position.offset < plan.itemsFileSize) {
    position.limit = plan.itemsFileSize - position.offset;
    const uint64_t size = check(items, position);
    if (size == 0) {
      break;
    }

    plan.sizes.push_back(static_cast<uint32_t>(size));
    position.previousOffset = position.offset;
    position.offset += size;
    ++position.index;
    if (position.index % SCAN_REPORT_INTERVAL == 0) {
      report("Rebuilding the index: " + std::to_string(position.index) + " records, " +
             std::to_string(position.offset * 100 / plan.itemsFileSize) + "% of the file");
    }
  }
  plan.end = position.offset;
}

// A suffix that no earlier repair of these files has used.
std::string unusedSuffix(const std::string& tailPrefix, const std::string& corruptPrefix) {
  boost::system::error_code ec;
  uint64_t timestamp = static_cast<uint64_t>(std::time(nullptr));
  while (boost::filesystem::exists(tailPrefix + std::to_string(timestamp), ec) ||
         boost::filesystem::exists(corruptPrefix + std::to_string(timestamp), ec)) {
    ++timestamp;
  }
  return std::to_string(timestamp);
}

bool copyTail(const std::string& itemFileName, uint64_t begin, uint64_t end,
              const std::string& tailFileName) {
  std::ifstream items(itemFileName, std::ios::binary);
  std::ofstream tail(tailFileName, std::ios::binary | std::ios::trunc);
  std::vector<char> buffer(COPY_BUFFER_SIZE);
  items.seekg(static_cast<std::streamoff>(begin));
  while (begin < end && items && tail) {
    const uint64_t size = std::min<uint64_t>(buffer.size(), end - begin);
    items.read(buffer.data(), static_cast<std::streamsize>(size));
    tail.write(buffer.data(), items.gcount());
    begin += static_cast<uint64_t>(items.gcount());
  }
  tail.close();
  return begin == end && !tail.fail();
}

bool writeIndex(const std::string& fileName, const std::vector<uint32_t>& sizes) {
  std::ofstream file(fileName, std::ios::binary | std::ios::trunc);
  const uint64_t count = sizes.size();
  file.write(reinterpret_cast<const char*>(&count), sizeof count);
  file.write(reinterpret_cast<const char*>(sizes.data()),
             static_cast<std::streamsize>(sizes.size() * sizeof(uint32_t)));
  file.close();
  return !file.fail();
}

// Leaves the old index in place when any step fails.
bool replaceIndex(const std::string& fileName, bool exists, const std::string& corruptFileName,
                  const std::vector<uint32_t>& sizes) {
  const std::string temporaryFileName = fileName + ".tmp";
  bool replaced = writeIndex(temporaryFileName, sizes);
  if (replaced && exists) {
    replaced = !tools::replace_file(fileName, corruptFileName);
  }
  if (replaced && tools::replace_file(temporaryFileName, fileName)) {
    replaced = false;
    if (exists) {
      tools::replace_file(corruptFileName, fileName);
    }
  }
  if (!replaced) {
    boost::system::error_code ec;
    boost::filesystem::remove(temporaryFileName, ec);
  }
  return replaced;
}
} // namespace

RecordStream::RecordStream(std::istream& in, uint64_t limit) : m_in(in), m_remaining(limit) {}

size_t RecordStream::readSome(void* data, size_t size) {
  m_in.read(static_cast<char*>(data),
            static_cast<std::streamsize>(std::min<uint64_t>(size, m_remaining)));
  const size_t readSize = static_cast<size_t>(m_in.gcount());
  m_remaining -= readSize;
  return readSize;
}

uint64_t RecordStream::remaining() const {
  return m_remaining;
}

RecordSerializer::RecordSerializer(RecordStream& stream)
    : BinaryInputStreamSerializer(stream, stream.remaining()), m_stream(stream) {}

bool RecordSerializer::beginArray(size_t& size, common::StringView name) {
  BinaryInputStreamSerializer::beginArray(size, name);
  if (size > m_stream.remaining()) {
    throw std::runtime_error("array is larger than its record");
  }
  return true;
}

uint64_t RepairPlan::droppedCount() const {
  return listedCount > sizes.size() ? listedCount - sizes.size() : 0;
}

bool planRepair(const std::string& itemFileName, const std::string& indexFileName,
                const RecordCheck& check, uint64_t minimumRecordSize, const Report& report,
                RepairPlan& plan) {
  plan = RepairPlan();
  FileState itemsState;
  FileState indexState;
  if (!probeFile(itemFileName, itemsState)) {
    report("Cannot open " + itemFileName + " for reading and writing");
    return false;
  }
  if (!probeFile(indexFileName, indexState)) {
    report("Cannot open " + indexFileName + " for reading and writing");
    return false;
  }
  if (itemsState.size == 0 && !indexState.exists) {
    return true;
  }

  plan.itemsFileSize = itemsState.size;
  plan.indexExists = indexState.exists;
  readIndex(indexFileName, itemFileName, indexState.size, minimumRecordSize, report, plan);
  std::ifstream items(itemFileName, std::ios::binary);
  if (plan.hasListedCount) {
    if (plan.sizes.size() == plan.listedCount &&
        (plan.sizes.empty() || isLastRecordValid(items, plan, check))) {
      plan.indexedCount = plan.sizes.size();
      return true;
    }
    if (plan.sizes.size() == plan.listedCount && !plan.sizes.empty()) {
      report("The last record listed in " + indexFileName + " does not match " + itemFileName);
    }
  }

  plan.isDamaged = true;
  while (!plan.sizes.empty() && !isLastRecordValid(items, plan, check)) {
    plan.dropSummaries.push_back("1: damaged tail record at height " +
                                 std::to_string(plan.sizes.size() - 1));
    plan.end -= plan.sizes.back();
    plan.sizes.pop_back();
  }
  plan.indexedCount = plan.sizes.size();

  const uint64_t indexedBeforeScan = plan.sizes.size();
  const bool isStartValid = plan.sizes.empty() || isFirstRecordValid(items, plan, check);
  if (isStartValid) {
    scanRecords(items, check, report, plan);
    plan.recoveredPastIndex = plan.sizes.size() - indexedBeforeScan;
    if (plan.recoveredPastIndex > 0) {
      report("Recovered " + std::to_string(plan.recoveredPastIndex) +
             " records from blocks.dat past the index");
    }
  }
  if (plan.itemsFileSize != 0 && (!isStartValid || plan.sizes.empty())) {
    report("The first record of " + itemFileName +
           " is damaged or belongs to another network; both files are unchanged");
    return false;
  }
  return true;
}

bool applyRepair(const std::string& itemFileName, const std::string& indexFileName,
                 const RepairPlan& plan, const Report& report) {
  if (!plan.isDamaged) {
    return true;
  }

  const std::string tailPrefix = itemFileName + ".tail-";
  const std::string corruptPrefix = indexFileName + ".corrupt-";
  const std::string suffix = unusedSuffix(tailPrefix, corruptPrefix);
  const std::string tailFileName = tailPrefix + suffix;
  const bool hasTail = plan.end < plan.itemsFileSize;
  boost::system::error_code ec;

  if (hasTail && !copyTail(itemFileName, plan.end, plan.itemsFileSize, tailFileName)) {
    report("Cannot save the end of " + itemFileName + " to " + tailFileName +
           "; both files are unchanged");
    boost::filesystem::remove(tailFileName, ec);
    return false;
  }
  if (!replaceIndex(indexFileName, plan.indexExists, corruptPrefix + suffix, plan.sizes)) {
    report("Cannot replace " + indexFileName + "; both files are unchanged");
    boost::filesystem::remove(tailFileName, ec);
    return false;
  }
  if (hasTail) {
    boost::filesystem::resize_file(itemFileName, plan.end, ec);
    if (ec) {
      report("Cannot shorten " + itemFileName + ": " + ec.message());
      return false;
    }
    report("Moved " + std::to_string(plan.itemsFileSize - plan.end) + " bytes from the end of " +
           itemFileName + " to " + tailFileName +
           " (safe to delete after a successful start)");
  }
  if (plan.indexExists) {
    report("Previous index saved as " + corruptPrefix + suffix +
           " (safe to delete after a successful start)");
  }

  if (plan.hasListedCount) {
    for (const std::string& summary : plan.dropSummaries) {
      report("dropped " + summary);
    }
  }
  report("Recovered " + itemFileName + ": kept " + std::to_string(plan.sizes.size()) + " records");
  if (!plan.hasListedCount && !plan.sizes.empty()) {
    report("The index had no usable record count, so records removed by an earlier rollback may be "
           "in use again. Kept height: " +
           std::to_string(plan.sizes.size() - 1));
  }
  return true;
}
} // namespace swapped_vector