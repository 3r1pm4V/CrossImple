#pragma once

#include <BitmapHelpers.h>

class HalFile;
class Print;

class BmpToBmpConverter {
 public:
  // Scales a BMP to the target display dimensions (crop or fit), then runs one Atkinson
  // pass into a 2-bit BMP. 1-bit sources stay 1-bit so B/W images keep the B/W refresh path.
  static bool bmpFileToBmpStream(HalFile& bmpFile, Print& bmpOut, int targetWidth, int targetHeight, bool crop,
                                 ImageToneProfile toneProfile, bool forceOneBit = false);
};
