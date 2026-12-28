/****************************************************************************
** Copyright (c) 2001-2014
**
** This file is part of the QuickFIX FIX Engine
**
** This file may be distributed under the terms of the quickfixengine.org
** license as defined by quickfixengine.org and appearing in the file
** LICENSE included in the packaging of this file.
**
** This file is provided AS IS with NO WARRANTY OF ANY KIND, INCLUDING THE
** WARRANTY OF DESIGN, MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE.
**
** See http://www.quickfixengine.org/LICENSE for licensing information.
**
** Contact ask@quickfixengine.org if any conditions of this licensing are
** not clear to you.
**
****************************************************************************/

#ifdef _MSC_VER
#include "stdafx.h"
#else
#include "config.h"
#endif

#include "FileStore.h"
#include "Parser.h"
#include "SessionID.h"
#include "Utility.h"
#include <cstdint>
#include <fstream>
#include <inttypes.h>
#include <memory>
#include <sys/stat.h>

#ifdef _MSC_VER
#define FILE_SEEK _fseeki64
#define FILE_TELL _ftelli64
#else
#define FILE_SEEK fseeko
#define FILE_TELL ftello
#endif

namespace {
auto const seqNumFileFormat = "%" + std::to_string(std::numeric_limits<uint64_t>::digits10 + 1) + "."
                              + std::to_string(std::numeric_limits<uint64_t>::digits10 + 1) + SCNu64;

auto const seqNumPairFileFormat = (seqNumFileFormat + " : " + seqNumFileFormat);

auto constexpr sizeOf64BitSeqNumFile = 43;

struct FileCloser {
  void operator()(FILE *file) const { fclose(file); }
};
using FilePtr = std::unique_ptr<FILE, FileCloser>;

/// Reads a message of the given size that was written in Windows text mode, where each '\n' is
/// stored as "\r\n". Returns the number of bytes the message occupies in the file.
int64_t readTextModeMessage(FILE *file, std::size_t size, std::string &msg) {
  int64_t bytesRead = 0;
  msg.clear();
  int next = getc(file);
  while (msg.size() < size && next != EOF) {
    int const current = next;
    next = getc(file);
    ++bytesRead;
    if (current != '\r' || next != '\n') {
      msg += static_cast<char>(current);
    }
  }
  return bytesRead;
}

/// Checks for a trailing CheckSum field, which is the end of every complete FIX message.
bool endsWithCheckSum(const std::string &msg) {
  auto constexpr length = 8; // <SOH>10=nnn<SOH>
  if (msg.size() < length) {
    return false;
  }
  auto const isDigit = [](char c) { return c >= '0' && c <= '9'; };
  const char *field = msg.data() + msg.size() - length;
  return std::string(field, 4) == "\00110=" && isDigit(field[4]) && isDigit(field[5]) && isDigit(field[6])
         && field[7] == '\001';
}
} // namespace
namespace FIX {
FileStore::FileStore(const UtcTimeStamp &now, std::string path, const SessionID &sessionID)
    : m_cache(now),
      m_msgFile(0),
      m_headerFile(0),
      m_seqNumsFile(0),
      m_sessionFile(0),
      m_msgAppendOffset(-1) {
  file_mkdir(path.c_str());

  if (path.empty()) {
    path = ".";
  }
  const std::string &begin = sessionID.getBeginString().getString();
  const std::string &sender = sessionID.getSenderCompID().getString();
  const std::string &target = sessionID.getTargetCompID().getString();
  const std::string &qualifier = sessionID.getSessionQualifier();

  std::string sessionid = begin + "-" + sender + "-" + target;
  if (qualifier.size()) {
    sessionid += "-" + qualifier;
  }

  std::string prefix = file_appendpath(path, sessionid + ".");

  m_msgFileName = prefix + "body";
  m_headerFileName = prefix + "header";
  m_seqNumsFileName = prefix + "seqnums";
  m_sessionFileName = prefix + "session";

  try {
    open(false);
  } catch (IOException &e) {
    throw ConfigError(e.what());
  }
}

FileStore::~FileStore() {
  if (m_msgFile) {
    fclose(m_msgFile);
  }
  if (m_headerFile) {
    fclose(m_headerFile);
  }
  if (m_seqNumsFile) {
    fclose(m_seqNumsFile);
  }
  if (m_sessionFile) {
    fclose(m_sessionFile);
  }
}

void FileStore::open(bool deleteFile) {
  if (m_msgFile) {
    fclose(m_msgFile);
  }
  if (m_headerFile) {
    fclose(m_headerFile);
  }
  if (m_seqNumsFile) {
    fclose(m_seqNumsFile);
  }
  if (m_sessionFile) {
    fclose(m_sessionFile);
  }

  m_msgFile = 0;
  m_headerFile = 0;
  m_seqNumsFile = 0;
  m_sessionFile = 0;

  if (deleteFile) {
    file_unlink(m_msgFileName.c_str());
    file_unlink(m_headerFileName.c_str());
    file_unlink(m_seqNumsFileName.c_str());
    file_unlink(m_sessionFileName.c_str());
  }

  populateCache();
  // Binary mode keeps the stored bytes, and therefore the offsets, identical on all platforms
  m_msgFile = file_fopen(m_msgFileName.c_str(), "rb+");
  if (!m_msgFile) {
    m_msgFile = file_fopen(m_msgFileName.c_str(), "wb+");
  }
  if (!m_msgFile) {
    throw ConfigError("Could not open body file: " + m_msgFileName + " " + error_strerror());
  }

  m_headerFile = file_fopen(m_headerFileName.c_str(), "r+");
  if (!m_headerFile) {
    m_headerFile = file_fopen(m_headerFileName.c_str(), "w+");
  }
  if (!m_headerFile) {
    throw ConfigError("Could not open header file: " + m_headerFileName + " " + error_strerror());
  }

  m_seqNumsFile = file_fopen(m_seqNumsFileName.c_str(), "r+");
  if (!m_seqNumsFile) {
    m_seqNumsFile = file_fopen(m_seqNumsFileName.c_str(), "w+");
  }
  if (!m_seqNumsFile) {
    throw ConfigError("Could not open seqnums file: " + m_seqNumsFileName + " " + error_strerror());
  }

  bool setCreationTime = false;
  m_sessionFile = file_fopen(m_sessionFileName.c_str(), "r");
  if (!m_sessionFile) {
    setCreationTime = true;
  } else {
    fclose(m_sessionFile);
  }

  m_sessionFile = file_fopen(m_sessionFileName.c_str(), "r+");
  if (!m_sessionFile) {
    m_sessionFile = file_fopen(m_sessionFileName.c_str(), "w+");
  }
  if (!m_sessionFile) {
    throw ConfigError("Could not open session file " + error_strerror());
  }
  if (setCreationTime) {
    setSession();
  }

  setNextSenderMsgSeqNum(getNextSenderMsgSeqNum());
  setNextTargetMsgSeqNum(getNextTargetMsgSeqNum());

  m_msgAppendOffset = seekMsgFileToEnd();
  if (FILE_SEEK(m_headerFile, 0, SEEK_END)) {
    throw IOException("Cannot seek to end of " + m_headerFileName);
  }
}

int64_t FileStore::seekMsgFileToEnd() {
  if (FILE_SEEK(m_msgFile, 0, SEEK_END)) {
    throw IOException("Cannot seek to end of " + m_msgFileName);
  }
  int64_t offset = FILE_TELL(m_msgFile);
  if (offset < 0) {
    throw IOException("Unable to get file pointer position from " + m_msgFileName);
  }
  return offset;
}

bool FileStore::isTextModeMessage(FILE *msgFile, const StoredMessage &message, int64_t nextOffset) const {
  int64_t const occupied = nextOffset - message.offset;
  if (occupied <= static_cast<int64_t>(message.size)) {
    return false;
  }

  std::string msg;
  if (FILE_SEEK(msgFile, message.offset, SEEK_SET)) {
    throw IOException("Unable to seek in file " + m_msgFileName);
  }
  int64_t const textModeSize = readTextModeMessage(msgFile, message.size, msg);
  if (ferror(msgFile)) {
    throw IOException("Unable to read from file " + m_msgFileName);
  }
  if (msg.size() != message.size || textModeSize == static_cast<int64_t>(message.size)) {
    return false;
  }
  if (textModeSize == occupied) {
    return true;
  }

  // The message is followed by bytes that are not in the header file, which happens if the process
  // stopped between writing the two files. Only the correct interpretation ends with a CheckSum.
  if (!endsWithCheckSum(msg)) {
    return false;
  }
  if (FILE_SEEK(msgFile, message.offset, SEEK_SET)) {
    throw IOException("Unable to seek in file " + m_msgFileName);
  }
  if (fread(&msg[0], sizeof(char), message.size, msgFile) != message.size) {
    throw IOException("Unable to read from file " + m_msgFileName);
  }
  return !endsWithCheckSum(msg);
}

void FileStore::populateCache() {
  FilePtr headerFile(file_fopen(m_headerFileName.c_str(), "r+"));
  if (headerFile) {
    FilePtr msgFile(file_fopen(m_msgFileName.c_str(), "rb"));
    auto previous = m_offsets.end();
    auto const detectTextMode = [&](int64_t nextOffset) {
      if (msgFile && previous != m_offsets.end()) {
        previous->second.isTextMode = isTextModeMessage(msgFile.get(), previous->second, nextOffset);
      }
    };

    SEQNUM msgSeqNum;
    int64_t offset;
    std::size_t size;

    while (FILE_FSCANF(headerFile.get(), "%" SCNu64 ",%" SCNi64 ",%zu ", &msgSeqNum, &offset, &size) == 3) {
      detectTextMode(offset);
      previous = m_offsets.insert_or_assign(m_offsets.end(), msgSeqNum, StoredMessage{offset, size, false});
    }

    if (msgFile) {
      if (FILE_SEEK(msgFile.get(), 0, SEEK_END)) {
        throw IOException("Cannot seek to end of " + m_msgFileName);
      }
      detectTextMode(FILE_TELL(msgFile.get()));
    }
  }

  struct stat seqNumsFileStat;
  FILE *seqNumsFile = file_fopen(m_seqNumsFileName.c_str(), "r+");

  if (seqNumsFile && stat(m_seqNumsFileName.c_str(), &seqNumsFileStat) == 0) {
    if (seqNumsFileStat.st_size == sizeOf64BitSeqNumFile) {
      SEQNUM sender, target;
      if (FILE_FSCANF(seqNumsFile, "%" SCNu64 " : %" SCNu64, &sender, &target) == 2) {
        m_cache.setNextSenderMsgSeqNum(sender);
        m_cache.setNextTargetMsgSeqNum(target);
      }
    } else // try old int seq num file format
    {
      int sender, target;
      if (FILE_FSCANF(seqNumsFile, "%d : %d", &sender, &target) == 2) {
        m_cache.setNextSenderMsgSeqNum(sender);
        m_cache.setNextTargetMsgSeqNum(target);
      }
    }
    fclose(seqNumsFile);
  }

  FILE *sessionFile = file_fopen(m_sessionFileName.c_str(), "r+");
  if (sessionFile) {
    char time[22];
#ifdef HAVE_FSCANF_S
    int result = FILE_FSCANF(sessionFile, "%s", time, 22);
#else
    int result = FILE_FSCANF(sessionFile, "%s", time);
#endif
    if (result == 1) {
      m_cache.setCreationTime(UtcTimeStampConvertor::convert(time));
    }
    fclose(sessionFile);
  }
}

MessageStore *FileStoreFactory::create(const UtcTimeStamp &now, const SessionID &sessionID) {
  if (m_path.size()) {
    return new FileStore(now, m_path, sessionID);
  }

  std::string path;
  Dictionary settings = m_settings.get(sessionID);
  path = settings.getString(FILE_STORE_PATH);
  return new FileStore(now, path, sessionID);
}

void FileStoreFactory::destroy(MessageStore *pStore) { delete pStore; }

bool FileStore::set(SEQNUM msgSeqNum, const std::string &msg) EXCEPT(IOException) {
  int64_t offset = m_msgAppendOffset < 0 ? seekMsgFileToEnd() : m_msgAppendOffset;
  std::size_t size = msg.size();

  if (fprintf(m_headerFile, "%" SCNu64 ",%" PRId64 ",%zu ", msgSeqNum, offset, size) < 0) {
    throw IOException("Unable to write to file " + m_headerFileName);
  }
  m_offsets.insert_or_assign(m_offsets.end(), msgSeqNum, StoredMessage{offset, size, false});
  // Stays unknown if the write fails, so that the next call finds the real end of the file
  m_msgAppendOffset = -1;
  fwrite(msg.c_str(), sizeof(char), size, m_msgFile);
  if (ferror(m_msgFile)) {
    throw IOException("Unable to write to file " + m_msgFileName);
  }
  if (fflush(m_msgFile) == EOF) {
    throw IOException("Unable to flush file " + m_msgFileName);
  }
  m_msgAppendOffset = offset + static_cast<int64_t>(size);
  if (fflush(m_headerFile) == EOF) {
    throw IOException("Unable to flush file " + m_headerFileName);
  }
  return true;
}

void FileStore::get(SEQNUM begin, SEQNUM end, std::vector<std::string> &result) const EXCEPT(IOException) {
  result.clear();
  std::string msg;
  for (auto i = begin; i <= end && i != 0; ++i) {
    if (get(i, msg)) {
      result.push_back(msg);
    }
  }
}

SEQNUM FileStore::getNextSenderMsgSeqNum() const EXCEPT(IOException) { return m_cache.getNextSenderMsgSeqNum(); }

SEQNUM FileStore::getNextTargetMsgSeqNum() const EXCEPT(IOException) { return m_cache.getNextTargetMsgSeqNum(); }

void FileStore::setNextSenderMsgSeqNum(SEQNUM value) EXCEPT(IOException) {
  m_cache.setNextSenderMsgSeqNum(value);
  setSeqNum();
}

void FileStore::setNextTargetMsgSeqNum(SEQNUM value) EXCEPT(IOException) {
  m_cache.setNextTargetMsgSeqNum(value);
  setSeqNum();
}

void FileStore::incrNextSenderMsgSeqNum() EXCEPT(IOException) {
  m_cache.incrNextSenderMsgSeqNum();
  setSeqNum();
}

void FileStore::incrNextTargetMsgSeqNum() EXCEPT(IOException) {
  m_cache.incrNextTargetMsgSeqNum();
  setSeqNum();
}

UtcTimeStamp FileStore::getCreationTime() const EXCEPT(IOException) { return m_cache.getCreationTime(); }

void FileStore::reset(const UtcTimeStamp &now) EXCEPT(IOException) {
  try {
    m_cache.reset(now);
    m_offsets.clear();
    open(true);
    setSession();
  } catch (std::exception &e) {
    throw IOException(e.what());
  }
}

void FileStore::refresh() EXCEPT(IOException) {
  try {
    m_cache.reset(UtcTimeStamp::now());
    m_offsets.clear();
    open(false);
  } catch (std::exception &e) {
    throw IOException(e.what());
  }
}

void FileStore::setSeqNum() {
  rewind(m_seqNumsFile);
  fprintf(m_seqNumsFile, seqNumPairFileFormat.c_str(), getNextSenderMsgSeqNum(), getNextTargetMsgSeqNum());
  if (ferror(m_seqNumsFile)) {
    throw IOException("Unable to write to file " + m_seqNumsFileName);
  }
  if (fflush(m_seqNumsFile)) {
    throw IOException("Unable to flush file " + m_seqNumsFileName);
  }
}

void FileStore::setSession() {
  rewind(m_sessionFile);
  fprintf(m_sessionFile, "%s", UtcTimeStampConvertor::convert(m_cache.getCreationTime()).c_str());
  if (ferror(m_sessionFile)) {
    throw IOException("Unable to write to file " + m_sessionFileName);
  }
  if (fflush(m_sessionFile)) {
    throw IOException("Unable to flush file " + m_sessionFileName);
  }
}

bool FileStore::get(SEQNUM msgSeqNum, std::string &msg) const EXCEPT(IOException) {
  NumToOffset::const_iterator find = m_offsets.find(msgSeqNum);
  if (find == m_offsets.end()) {
    return false;
  }
  const StoredMessage &message = find->second;
  m_msgAppendOffset = -1;
  if (FILE_SEEK(m_msgFile, message.offset, SEEK_SET)) {
    throw IOException("Unable to seek in file " + m_msgFileName);
  }
  size_t result = 0;
  if (message.isTextMode) {
    readTextModeMessage(m_msgFile, message.size, msg);
    result = msg.size();
  } else {
    msg.resize(message.size);
    result = fread(&msg[0], sizeof(char), message.size, m_msgFile);
  }
  if (ferror(m_msgFile) || result != message.size) {
    throw IOException("Unable to read from file " + m_msgFileName);
  }
  return true;
}

} // namespace FIX
