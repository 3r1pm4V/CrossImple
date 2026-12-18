#pragma once

#if CROSSINK_TEXT_AA_TRACE

namespace TextAaDiagnostic {

// Append after rendering, when the panel's SPI lock has been released.
class Page {
 public:
  Page(const char* reader, bool textGray, bool images, bool enabled, bool fast, bool inverted, bool queued,
       bool combined, bool deferred, int countdown);
  ~Page();

  Page(const Page&) = delete;
  Page& operator=(const Page&) = delete;

 private:
  const char* reader;
  bool textGray, images, enabled, fast, inverted, queued, combined, deferred;
  int countdown;
  unsigned waveformBefore;
};

}  // namespace TextAaDiagnostic

#endif
