#pragma once

#include <string>

namespace EpubAtomicThumb {

/**
 * Write a converted BMP to `destPath + ".tmp"`, close both files, remove any stale
 * `destPath`, and rename the temp file into place. Removes `.tmp` on any failure.
 */
template <typename StorageT, typename FileT, typename ConvertFn>
bool writeAtomicBmpWithTemp(StorageT& storage, const char* tag, const std::string& srcPath,
                            const std::string& destPath, ConvertFn&& convert) {
  FileT srcFile;
  if (!storage.openFileForRead(tag, srcPath, srcFile)) {
    return false;
  }

  const std::string tmpPath = destPath + ".tmp";
  if (storage.exists(tmpPath.c_str())) {
    storage.remove(tmpPath.c_str());
  }

  FileT outFile;
  if (!storage.openFileForWrite(tag, tmpPath, outFile)) {
    srcFile.close();
    return false;
  }

  bool success = convert(srcFile, outFile);
  // Close both files before renaming or cleaning up on SdFat.
  const bool srcClosed = srcFile.close();
  const bool outClosed = outFile.close();
  success = success && srcClosed && outClosed;

  if (success) {
    if (storage.exists(destPath.c_str()) && !storage.remove(destPath.c_str())) {
      success = false;
    } else if (!storage.rename(tmpPath.c_str(), destPath.c_str())) {
      success = false;
    }
  }

  if (!success) {
    storage.remove(tmpPath.c_str());
  }
  return success;
}

}  // namespace EpubAtomicThumb
