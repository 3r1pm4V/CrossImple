#include <gtest/gtest.h>

#include <map>
#include <string>

#include "Epub/AtomicThumbWriter.h"

namespace {

struct FakeFile {
  std::string path;
  std::string data;
  std::map<std::string, std::string>* fs = nullptr;
  bool writeMode = false;
  bool open = false;

  bool close() {
    if (open && writeMode && fs != nullptr) {
      (*fs)[path] = data;
    }
    open = false;
    return true;
  }
};

struct FakeStorage {
  std::map<std::string, std::string> files;

  bool exists(const char* path) const { return files.find(path) != files.end(); }

  bool remove(const char* path) { return files.erase(path) > 0; }

  bool rename(const char* oldPath, const char* newPath) {
    auto it = files.find(oldPath);
    if (it == files.end()) return false;
    if (exists(newPath)) return false;  // Simulate SdFat failing rename over existing file.
    files[newPath] = it->second;
    files.erase(it);
    return true;
  }

  bool openFileForRead(const char*, const std::string& path, FakeFile& out) {
    auto it = files.find(path);
    if (it == files.end()) return false;
    out.path = path;
    out.data = it->second;
    out.fs = &files;
    out.writeMode = false;
    out.open = true;
    return true;
  }

  bool openFileForWrite(const char*, const std::string& path, FakeFile& out) {
    out.path = path;
    out.data.clear();
    out.fs = &files;
    out.writeMode = true;
    out.open = true;
    return true;
  }
};

TEST(ThumbAtomicCleanup, ConverterFailureLeavesNoDestOrTempFile) {
  FakeStorage storage;
  storage.files["/cache/cover.jpg"] = "jpgbytes";
  const std::string destPath = "/cache/thumb_300x450.bmp";
  const std::string tmpPath = destPath + ".tmp";

  const bool ok = EpubAtomicThumb::writeAtomicBmpWithTemp<FakeStorage, FakeFile>(
      storage, "EBP", "/cache/cover.jpg", destPath, [](FakeFile&, FakeFile& out) {
        out.data = "partial_bmp";
        return false;
      });

  EXPECT_FALSE(ok);
  EXPECT_FALSE(storage.exists(destPath.c_str()));
  EXPECT_FALSE(storage.exists(tmpPath.c_str()));
}

TEST(ThumbAtomicCleanup, ConverterSuccessReplacesExistingDestWithoutTempLeftover) {
  FakeStorage storage;
  storage.files["/cache/cover.png"] = "pngbytes";
  const std::string destPath = "/cache/thumb_300x450.bmp";
  const std::string tmpPath = destPath + ".tmp";
  storage.files[destPath] = "old_bmp";

  const bool ok = EpubAtomicThumb::writeAtomicBmpWithTemp<FakeStorage, FakeFile>(
      storage, "EBP", "/cache/cover.png", destPath, [](FakeFile&, FakeFile& out) {
        out.data = "new_valid_bmp";
        return true;
      });

  EXPECT_TRUE(ok);
  EXPECT_TRUE(storage.exists(destPath.c_str()));
  EXPECT_EQ(storage.files[destPath], "new_valid_bmp");
  EXPECT_FALSE(storage.exists(tmpPath.c_str()));
}

}  // namespace
