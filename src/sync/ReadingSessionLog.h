#pragma once

#include <cstdint>
#include <string>

class ReaderSession;
class SyncRequest;

// Append-only history of measured reading sessions on the SD card
// (/.crosspoint/reading_sessions.jsonl, one JSON object per line):
//   doc    32-hex sync document id      start  Unix time of the first counted page
//   secs   active reading seconds       tz     UTC offset in minutes at the start
//   from/to  whole-book progress in basis points (0..10000)
//   path   SD path of the book when read   title  book title, at most 80 bytes
//   words / word_secs  optional local reading-speed sample
// Path, title and reading speed stay on the device.
// The file is never trimmed, so the full history can be uploaded to a new account.
namespace readingSessionLog {

bool append(const std::string& document, const std::string& bookPath, const std::string& title, int64_t startTime,
            uint32_t seconds, uint16_t startProgressBp, uint16_t endProgressBp);

// Called under the reader's render lock after a measured page turn.
void rememberReadingPace(const std::string& bookPath, const ReaderSession& session);
// Latest measured session pace, including the current session while it is in memory.
// Dashboard rendering uses the same lock. Returns zero when a sample is unavailable.
uint16_t latestWordsPerMinute();

// Uploads sessions the configured account has not acknowledged, oldest first.
// One call sends a bounded number; the rest follow on later syncs.
bool upload(SyncRequest& sync);

}  // namespace readingSessionLog
