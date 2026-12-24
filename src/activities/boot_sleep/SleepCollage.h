#pragma once

#include <string>

class GfxRenderer;

namespace SleepCollage {
// Renders the 3-layer artistic book-pile collage onto a PSRAM canvas (when available)
// and copies it to the renderer framebuffer. Returns false if allocation fails or no
// current book is available so the caller can fall back to the default sleep screen.
bool render(const GfxRenderer& renderer, const std::string& currentBookPath, const std::string& bookTitle,
            const std::string& bookAuthor, const std::string& heroCoverPath);
}  // namespace SleepCollage
