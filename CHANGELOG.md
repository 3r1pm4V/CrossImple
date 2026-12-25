## [v0.81] - 2026-12-25

### Dashboard Time Left Consistency Fix
- Updated `estimatedTimeLeft()` in `DashboardTheme.cpp` and `DashboardNoelTheme.cpp` (reviewed with OpenCode) to compute directly from `totalReadingSeconds` and current `progressPercent` first (`totalReadingSeconds * (1 - progress) / progress`), only falling back to cached `estimatedTimeLeftSeconds` when current inputs are unavailable.

## [v0.80] - 2026-12-25

### Hand-Drawn & Playpen Sans Rollout Across All Themes (Step 2)
- Extracted shared `ThemeHomeHelpers.h` (`formatCompactDuration`, `stripParentheticals`, `drawBookTitleAndAuthor`, `drawCoverWithSketchBorder`) to eliminate copy-paste across themes.
- Applied `SketchDraw`, `Playpen Sans`, and `"2h 40m"` duration formatting to **Afternoon Sun**, **Library Card**, **Editorial**, **Minimal**, **Desktop**, **Lyra** (and variants), **RoundedRaff**, and **Classic** (`BaseTheme`), preserving each theme's unique layout and backgrounds.
- Fixed `LyraTheme` to only cache `coverBuffer` when a real cover is rendered.

## [v0.79] - 2026-12-25

### Dashboard Layout (`300×450`) & Cover Cache Reliability
- **Layout (Part A)**: Scaled Dashboard cover to `300×450` (2:3 ratio) with `125 px` right stats column, anchored streak row `16 px` above Dock, and evenly distributed remaining vertical space across cover, title, author, and divider.
- **Cover Cache (Part B)**:
  - Added atomic `.tmp` + `rename` writes in `Epub::generateThumbBmpInternal` for JPG/PNG cover BMPs.
  - Prevented `DashboardTheme::drawRecentBookCover` from caching the missing-cover placeholder in RAM `coverBuffer`.
  - Enabled retry on next Home entry (`HomeActivity::onEnter`) when `!coverRendered`, plus detailed `LOG_INF` diagnostics (path, requested `w×h`, `exists`, `freeHeap`).

## [v0.78] - 2026-12-25

### Dashboard Layout, Stats Column & Kanji MiniCache Fix
- **Kanji Fix (`FilenameFontSystem.cpp`)**: Fixed `miniCache_.fontData.is2Bit = true` to match `HalScalableFont`'s 2-bit packed glyph bitmaps (previously hardcoded `false`, causing 2-bit Kanji bitmaps to be decoded as 1-bit).
- **Dashboard Stats Column (`DashboardTheme.h/.cpp`)**: Reduced cover from `296×444` to `276×414` (2:3 ratio) and widened stats column from `105` to `125 px` (`140 px` on X3); stepped down font size (`PLAYPEN_12` → `PLAYPEN_10` → `SMALL_FONT`) instead of `"..."` truncation for large values like `"128h 59m"` / `"2h 40m"` / `"Dec 16"` / `"Est. Finish"`.
- **Single-Line Author & Dynamic Footer**: Enforced 1-line author subtitle with parenthetical stripping (`(...)`, `（...）`, `[...]`) and UTF-8 `"..."` truncation; positioned `SketchDraw` divider and streak row dynamically below actual title+author height with `>= 8 px` clearance above Dock.

## [v0.77] - 2026-12-25

### Dashboard Hand-Drawn Polish & Playpen Sans (Stages 1–5)
- **Stage 1 (`DashboardTheme` & `DockStyle`)**: Removed dotted dividers from Dock frame, unified time formatting to `"2h 40m"`, added diagnostic logging for `TimeLeft` inputs and missing covers, and thickened Japanese Kanji author subtitles (+1 px bold pass on 1-bit CJK fallback).
- **Stage 4 (`SketchDraw`)**: Tuned wave period to `70 px` (60–80 px range) with `2 px` stroke and deterministic `±1 px` wobble; added `SketchDraw` footer divider in `DashboardTheme`.
- **Stage 5 (`Playpen Sans`)**: Added OFL-licensed `Playpen Sans` (`assets/fonts/playpen_sans/` + `OFL.txt`), generated Latin+Vietnamese+punctuation `EpdFont` headers (`playpen_10_*`, `playpen_12_*` via `fontconvert.py`), registered `PLAYPEN_10_FONT_ID` / `PLAYPEN_12_FONT_ID` with CJK fallback in `FilenameFontSystem`, and wired them into `DashboardTheme` with overflow truncation.

## [v0.76] - 2026-12-25

### SketchDraw Module & Dashboard Sketch Prototype
- Embedded approved Stage 1 Dock icons (`dock_play_32 = 9675176`, `dock_home_32 = 9675158`, etc.) in `dockIcons.h`.
- Added deterministic zero-heap `SketchDraw.h` primitives (`drawSketchLine`, `drawSketchRoundedRect`, `fillSketchRoundedRect`, `drawSketchProgressBar`, `drawSketchCircle`, `drawSketchSelection`).
- Applied `SketchDraw` to `DockStyle.h` and `DashboardTheme` (Stage 3 pilot) for visual verification.

## [v0.75] - 2026-12-25

### Dock Icon Set & Visual Polish
- Added custom bold hand-crafted 32×32 `dockIcons.h` (`dock_back_32`, `dock_up_32`, `dock_down_32`, `dock_left_32`, `dock_right_32`, `dock_confirm_32`, `dock_cancel_32`, `dock_play_32`, `dock_book_32`, `dock_menu_32`, `dock_settings_32`, `dock_download_32`, `dock_retry_32`) shared across Home and all sub-screen Docks.
- Updated `DockStyle` frame to a 2 px border with subtle 22 px dotted vertical slot dividers and 5 px inner selection padding to harmonize with the bolder icon strokes.

## [v0.74] - 2026-12-25

### Dock Icons Portrait Orientation & Sub-screen Coverage
- Fixed 32×32 Lucide icons in `BaseTheme::drawButtonHintsDock` (`icon_back_32`, `icon_home_32`, `icon_arrow_up_32`, `icon_arrow_down_32`, `icon_arrows_left_32`, `icon_arrows_right_32`, `icon_wifi_32`) to render via `freeink::ui::GfxRendererTarget::bitmap` (`Mask1` row-major Portrait orientation) instead of `GfxRenderer::drawIcon` (which applied a 90° landscape-to-portrait swap).
- Passed explicit `DockAction` enums across `OptionPopup` and remaining Settings, Library, OPDS, Network, and Utility sub-screens so standard actions render as icons instead of text fallbacks.

## [v0.73] - 2026-12-25

### Dock UI & Layout Unification
- Extended unified bottom Dock (`DockStyle.h`, 54 px height, `68 + bottomInset` reserve) across **all** themes (`Classic`, `RoundedRaff`, `Lyra`, `Lyra 3 Covers`, `Lyra Carousel`, `Cover Grid`, `Dashboard`, `Desktop`) so sub-screens and Home match `Afternoon Sun` / `Minimal` / `Editorial`.
- Added `DockAction` icon mappings in `HomeActivity`.

## [v0.72] - 2026-12-25

### Dock UI & Layout Unification
- Unified bottom Dock geometry across Home and sub-screens (`DockStyle.h`: height 54, bottom pad 14, side pad 16, corner radius 14, 1px border, 4 equal slots, 32x32 icons, selected slot radius 10) with `viewableInsets` support.
- Added `DockAction` enum icon selection in `MappedInputManager` and `BaseTheme::drawButtonHintsDock` (no `tr()` label string comparisons), preserving button remapping, long-press, `TouchRegistry`, and `PortraitInverted`.
- Restricted Dock rendering to Home-dock themes (`Minimal`, `Editorial`, `LibraryCard`, `AfternoonSun`); restored original 4-button hints on non-Dock themes (`Classic`, `RoundedRaff`, `Lyra`, `Dashboard`, `Desktop`).
- Migrated direct `buttonHintsHeight` readers (`LibraryActivity`, `CatalogScreens`, `BleSettingsActivity`, `MetalioBtAudioActivity`, `MetalioTtsActivity`) to `UITheme::getButtonHintsReserve(renderer)` (`68 + bottomInset`).

## [v0.71] - 2026-12-24

### Giao diện (UI)
- **Dùng bộ Icon Lucide 32×32 chính thức & đường nét mượt (`BaseTheme::drawButtonHintsDock`)**:
  - Thay các icon tự vẽ răng cưa bằng bộ icon Lucide 32×32 có sẵn trong firmware (`icon_home_32`, `icon_back_32`, `icon_arrow_up_32`, `icon_arrow_down_32`, `icon_arrows_left_32`, `icon_arrows_right_32`, `icon_wifi_32`) và vẽ nét chéo mượt bằng `drawLine` cho `Confirm`, `Cancel`, `Download`, đạt độ sắc nét đồng bộ với thanh Dock màn hình Home.

## [v0.70] - 2026-12-24

### Giao diện (UI)
- **Đồng bộ tỷ lệ Dock & Icon 32×32 nét đậm với màn hình Home (`BaseTheme::drawButtonHintsDock`)**:
  - Tăng chiều cao Dock màn hình con lên `44px` với khoảng thở đáy `4px`, và phóng to toàn bộ icon từ `24×24` (nét 2px) lên **`32×32` (nét 3px)** đồng bộ hoàn toàn với độ đậm và tỷ lệ icon trên thanh Dock màn hình Home.

## [v0.69] - 2026-12-24

### Giao diện (UI)
- **Thanh Dock kèm Icon đồng bộ cho toàn bộ màn hình con (`BaseTheme::drawButtonHintsDock`)**:
  - Hợp nhất cụm 4 nút đáy màn hình ở tất cả các theme (`BaseTheme`, `MinimalTheme`, `LyraTheme`, `RoundedRaffTheme`) thành 1 thanh Dock bo tròn nguyên khối đồng bộ với màn hình Home.
  - Tự động nhận diện chức năng (`Back`, `Home`, `Cancel`, `Select/Done/Save/Confirm`, `Read/Open`, `Up`, `Down`, `Left/Prev`, `Right/Next`, `+`, `-`, `Delete/Clear`, `Download/Update`, `Retry`, `Connect`) để vẽ icon vector 24×24 sắc nét; các nhãn đặc thù khác tự động hiển thị chữ căn giữa gọn gàng.

## [v0.68] - 2026-12-24

### Đã tối ưu (Optimized)
- **Đọc nhanh tiến độ % từ `book.bin` (`BookMetadataCache::readProgressSizes`, `RecentBookProgress`)**: Port từ CrossPoint `#4634` — đọc thẳng kích thước spine cần thiết từ `book.bin` thay vì gọi `BookMetadataCache::load()` (tránh đọc toàn bộ metadata strings và bảng window).
- **Cấp phát động bộ đệm prefix TTF trong PSRAM (`HalScalableFont::computeTtfPrefixBytes`)**: Port từ CrossPoint `#4583` — đọc bảng thư mục `sfnt` của file `.ttf` để cấp phát đúng kích thước bảng lookup (`cmap`, `loca`, `hmtx`, `kern`...) thay vì cấp cứng 1 MB/face, giải phóng nhiều MB PSRAM khi dùng font TTF nhiều style.

## [v0.67] - 2026-12-24

### Đã tối ưu (Optimized)
- **Dựng sẵn 4 trang đầu khi mở chương ở chế độ Incremental (`EpubReaderActivity`)**: Mở rộng `initialReadyTarget = target + 3` trong lần build tương tác đầu tiên để đảm bảo có sẵn 4 trang liên tiếp ngay khi vào chương, không bị bật popup Indexing ở trang thứ 3 khi `render()` giữ `RenderLock`.

## [v0.66] - 2026-12-24

### Đã tối ưu (Optimized)
- **Bộ đệm dựng trang Incremental (`EpubReaderActivity`)**: Nâng ngưỡng ưu tiên dàn trang phía trước từ `+2` lên `+6` trang trước khi chạy `prewarmSomeMore()`, tăng tốc build nền lên `2` trang/lượt trên X4 Classic, và nâng `PARTIAL_REBUILD_START_MARGIN` từ `15` lên `20` để đọc liên tục nhiều trang đầu không bị khựng chờ.

## [v0.65] - 2026-12-24

### Đã sửa (Fixed)
- **Gộp helper `ReaderUtils::refreshCountdownAfterPopup()`**: Sửa `EpubReaderActivity::showBuildPopup()` (nhánh Incremental) vốn vẫn đặt cứng `pagesUntilFullRefresh = 1`, đồng bộ cùng `showIndexingPopup()` và `ReaderActivity::initialRefreshCountdown()` để tôn trọng `REFRESH_NEVER` và tránh `HALF_REFRESH` ngoài ý muốn.
- **Sửa `BookCacheUtils::pruneEmptyBookCacheDirectories()`**: Dùng `clearBookCacheDirectoryPreservingStats()` thay cho `Storage.removeDir()` (vốn thất bại nếu thư mục cache không có `progress.bin` nhưng vẫn chứa `cover.bmp`/`book.bin`), và mở rộng vùng ứng viên (`maxDeletePerRun * 3`) để không bị kẹt bởi các thư mục có `progress.bin` ở đầu danh sách.

## [v0.64] - 2026-12-24

### Đã sửa (Fixed)
- **Tôn trọng tắt Refresh định kỳ (`REFRESH_NEVER`) sau popup Indexing**: Không ép `pagesUntilFullRefresh = 2` (gây `HALF_REFRESH` ở trang kế tiếp) khi người dùng đang tắt Refresh định kỳ (`SETTINGS.getRefreshFrequency() == INT_MAX`).

## [v0.63] - 2026-12-23

### Đã sửa & tối ưu (Fixed & Optimized)
- **Mở sách EPUB (`Home → EpubReader`)**: Giữ `FAST_REFRESH` cho trang đầu tiên ngay sau popup *Đang mở / Đang lập chỉ mục* (`ReaderActivity::openingPopupShown` + `pagesUntilFullRefresh = 2`), dời lượt `HALF_REFRESH` dọn màn hình sang trang 2 để loại bỏ ~1.2–1.5 giây chờ `HALF_REFRESH` khi vừa bấm vào sách.
- **Cache Home (`HomeActivity`)**: Bổ sung `uiScale`, `orientation` và kích thước màn hình vào key cache ảnh bìa/nền trong PSRAM; mở rộng `recentCacheMatches` kiểm tra toàn bộ các sách gần đây đang hiển thị thay vì chỉ sách đầu.
- **Ngắt dòng TXT NFD (`TxtReaderActivity`)**: Snap `bestBreak` về biên grapheme khi gặp dấu tổ hợp NFD.
- **SD Nav Profiler (`ActivityManager`)**: Bắt đúng nhánh `PopHome` immediate, bỏ `snprintf` khỏi critical section, tách rõ `time_to_first_render_ms` và `render_ms`.
- **Lưu tiến trình khi bấm nguồn (`ActivityManager::goToSleep`, `SleepActivity`, `EpubReaderUtils`, `SleepCollage`, `BookCacheUtils`)**:
  - Đảo thứ tự trong `goToSleep()` để luôn lưu tiến trình (`exitActivity()`) **trước** khi `SleepActivity::onEnter()` thao tác SD/decode ảnh màn hình chờ (chỉ chụp framebuffer RAM trước cho chế độ `OVERLAY`).
  - Thêm `resetTaskWatchdogIfSubscribed()` trong `goToSleep()` và vòng lặp `SleepCollage` để tránh reset WDT khi `/.crosspoint` có nhiều thư mục.
  - Bỏ `Storage.exists()` thừa trong `readProgressSlot()`, log chi tiết heap khi `saveProgress()` lỗi.
  - Tự động dọn tối đa 10 thư mục cache rỗng (không có tiến trình/stats, không nằm trong Recent Books) khi khởi động nguội nếu `/.crosspoint` vượt quá 60 thư mục.

## [v0.62] - 2026-12-23

### Đã tối ưu (Optimized)
- **Reader → Home (`HomeActivity::invalidateBookCache`)**: Chỉ làm mới dữ liệu cache (tiến độ, stats, tên chương) của đúng cuốn sách vừa đọc thay vì xoá toàn bộ `HomeSessionCache`, tránh đọc lại metadata/bìa cả danh sách sách gần đây từ SD khi thoát Reader về Home.
- **Vẽ màn hình Home (`HomeSessionCache` PSRAM Cover Buffer)**: Giữ snapshot vùng ảnh bìa/nền Home trong PSRAM xuyên suốt phiên chuyển màn hình (`FileBrowser / Library / Settings / Reader → Home`), bỏ qua việc mở/giải mã lại file BMP và lượt grayscale lặp lại mỗi lần quay về Home.

## [v0.61] - 2026-12-23

### Đã tối ưu (Optimized)
- **Chuyển màn hình Home ↔ File Browser / Reader → Home**:
  - Cache kết quả `BookmarkStore::hasAnyBookmarks()` và `ClippingStore::hasAnyClippings()` theo phiên (chỉ quét lại khi có thay đổi) để bỏ 2 lượt quét thư mục SD mỗi lần về Home.
  - Lưu `finishedCache` của `FileBrowserActivity` xuyên suốt phiên chạy (chỉ xoá khi thoát sách hoặc đổi trạng thái sách) để vào lại File Browser không đọc lại stats từng cuốn.
  - Lưu cache cấp phiên (`HomeSessionCache`) cho danh sách sách gần đây, stats, tiến độ đọc và số trang khi quay về Home mà dữ liệu sách gần đây chưa thay đổi.

## [v0.60] - 2026-12-23

### Đã tối ưu (Optimized)
- **Home (`HomeActivity`)**: Kích hoạt cache theo từng sách gần đây (`stats`, `progress`, `chapterTitle`, `pageProgress`) thay vì đọc SD lặp lại mỗi lần bấm chuyển sách.
- **Thư viện (`LibraryActivity`, `LibraryIndexFile`)**: Chuyển `applyFilter()` sang quét tuần tự theo chunk 32 bản ghi + cache bitmask trạng thái đã đọc xong (`completedBits`) để loại bỏ seek ngẫu nhiên trên SD.
- **Lật trang EPUB (`EpubReaderActivity`, `Section`, `Page`)**:
  - Kiểm tra và blit `nextPageFrameCache` *trước* `section->loadPage()` để bỏ qua đọc SD, deserialize, đếm từ và `clearScreen()` khi prefetch hit.
  - Dùng PSRAM snapshot 48 KB khi `buildSomeMore()` mượn framebuffer thay vì render lại cả trang.
  - Chỉ chạy `refreshChapterGroupEstimate()` khi status bar hiển thị số trang chương.
  - Cache bảng `referenceTextOffset` LUT trong `Section` (mở file 1 lần/chương thay vì mỗi lần lật trang) và cache cờ `hasImages()` / `hasText()` trong `Page`.
- **Đọc TXT (`TxtReaderActivity`)**: Tái dùng member scratch 8 KB cho `renderPage()`, bỏ `line.substr` lặp lại và dùng binary search trên biên grapheme khi ngắt dòng.
- **Prewarm Font (`FontCacheManager`)**: Thay linear search `O(n²)` trong `recordText()` bằng bảng băm open-addressing 1024 slot `O(1)`.

## [v0.59] - 2026-12-23

### Đã sửa (Fixed)
- **Nút step trong Drawer (`EpubReaderDrawerActivity::onStepEvent`)**: Sửa lỗi gọi lặp `adjustActiveSlider` khiến mỗi lần bấm `+`/`-` ở mục `Vị trí dòng kẻ (px)` nhảy 2 bước thay vì 1; ẩn mục `Vị trí dòng kẻ (px)` khi `Nền trang` đang tắt.
- **Độ chính xác nền trang & Preview (`ReaderUtils.h`, `TouchReaderPreviewModel.h`, `EpubReaderActivity.cpp`, `TxtReaderActivity.cpp`)**: Dùng chung helper làm tròn `CrossPointSettings::scaledLineHeight`, ưu tiên buffer đường kẻ cho dòng chữ trước filler (`kMaxUnderlines = 128`), đồng bộ pha filler/fallback, tránh `clearScreen()` của opening feedback xoá mất nền trang TXT, bỏ giới hạn 64 dòng TXT, dùng member buffer + `sourceYOffset` + `imageRanges` cho preview, và đồng bộ `README.md` sang `v0.59`.

## [v0.58] - 2026-12-23

### Đã sửa (Fixed)
- **Cache trang kế tiếp (`EpubReaderActivity::computeDynamicSig`)**: Bổ sung `SETTINGS.pageBackgroundOffset` vào `dynamicSig` để trang dựng sẵn trong PSRAM (`nextPageFrameCache`) cập nhật đúng ngay khi thay đổi vị trí dòng kẻ.
- **Offset âm trong `ReaderUtils::drawPageBackground`**: Kẹp tối thiểu `baselineY + 1` khi người dùng kéo offset âm để đường kẻ không bị bộ lọc `insideGlyphBody` xoá mất.

## [v0.57] - 2026-12-23

### Đã sửa (Fixed)
- **Preview nền trang đọc sách (`EpubReaderDrawerActivity`)**: Dùng trực tiếp bố cục dòng của trang đang đọc (`renderSource` + `collectSourceBgLines`) để vẽ preview nền trang khi thay đổi `Nền trang` hoặc `Vị trí dòng kẻ (px)`, giúp preview khớp 1:1 với trang đọc thực tế.

## [v0.56] - 2026-12-23

### Đã thêm (Added)
- **Tùy chỉnh vị trí dòng kẻ nền theo pixel (`pageBackgroundOffset`)**: Bổ sung mục `Vị trí dòng kẻ (px)` (`-5 px` đến `+10 px`, mặc định `0 px` theo Cách 1) trong tab Layout của menu đọc sách, áp dụng cho toàn bộ 8 chế độ nền (chấm, gạch đứt, dòng kẻ, ô ly) kèm preview trực tiếp.

## [v0.55] - 2026-12-23

### Đã cải thiện (Improved)
- **Vị trí đường kẻ nền đọc sách (`ReaderUtils::drawPageBackground`)**: Chốt vị trí đường kẻ tại `baselineY + max(4, ascender / 5)` (ngay dưới dấu nặng tiếng Việt, đồng đều từ tiêu đề, các dòng giữa đến dòng cuối trang).

## [v0.54] - 2026-12-23

### Đã sửa (Fixed)
- **Nền trang đọc sách (`ReaderUtils::drawPageBackground`)**: Khắc phục lỗi mất đường kẻ dòng cuối trang, đồng bộ khoảng hở dưới chân chữ giữa mọi dòng (không cắt vào chân chữ `g, p, q, y` và dấu nặng tiếng Việt), bỏ đường kẻ sát thanh trạng thái trên cùng, giới hạn lưới ô ly dọc trong vùng nội dung, tăng độ đậm nét hiển thị trên E-ink (`2px`/`3px` và chấm `2x2px`), và đồng bộ làm tròn chiều cao dòng + icon minh hoạ ở preview `EpubReaderDrawerActivity`.

## Chưa phát hành (Unreleased)

### Đã thêm (Added)
- **Theme Editorial (`EditorialTheme`)**: Giao diện trang chủ và màn hình ngủ phong cách tạp chí với ảnh bìa lớn, thanh tiến độ phân đoạn, số trang/tổng số trang, thống kê đọc 7 ngày và thanh điều hướng dưới màn hình (hỗ trợ cả xoay dọc và xoay ngang).
- **Bản đo X4 Classic**: Bản build `x4-classic-sd-profile` ghi thời gian mở và lật trang EPUB, chuẩn bị ảnh và trạng thái cache vào `/x4-reader-profile.csv` trên thẻ SD.
- **X4 Classic**: Giữ nút trái hoặc phải dưới màn hình để xem trang đích, rồi thả để nhảy. Nút Back quay lại vị trí trước khi mở chú thích.
- **USB Drive trên X4 Classic**: Hiện mức pin và trạng thái sạc, rồi mở lại sách đang đọc sau khi thoát USB Drive.
- **Tắt làm mới định kỳ trên X4 Classic (`Off` / `REFRESH_NEVER`)**: Mở tùy chọn `Off` cho tần suất làm mới trang trên X4 Classic để đọc chữ `FAST_REFRESH` liên tục, chỉ dọn bóng ma khi vào/rời trang ảnh (XTC/XTCH vẫn giữ chu kỳ dọn 15 trang).

### Đã cải thiện (Improved)
- Khi đọc EPUB, máy vẽ hai lớp chữ xám trong một lượt nếu đủ PSRAM và dùng chung bộ đệm đọc glyph theo lô. Danh mục cài đặt được giải phóng sau khi dùng, còn danh mục font tải về được đọc theo từng họ font.
- **Pin trên X4 Classic**: Khóa nhanh giảm xung CPU và đưa cảm biến nghiêng về chế độ chờ. Khi rảnh, máy có thể ngủ nhẹ và thức dậy bằng phím. Mạch analog của màn hình tắt giữa các lượt đọc sau một khoảng nghỉ.
- **Dàn trang EPUB trên X4 Classic**: Dùng PSRAM cho HTML của chương và gom các lượt ghi bộ đệm trang. Chuẩn bị thêm trang lúc rảnh và nhường khi người đọc bấm nút.
- **Màn hình ngủ Ảnh ghép bìa sách (`SleepCollage`)**: Chuyển nền từ xoắn ốc đều sang đống sách xếp chồng ngẫu nhiên 3 lớp có tăng dần tương phản, xoay nhẹ bìa sách đang đọc nằm trên cùng kèm cạnh trang sách và bóng đổ, đồng thời bỏ thẻ thông tin chữ ở đáy màn hình.
- **Port tối ưu & sửa lỗi từ CrossPoint (`#4575`, `#4652`, `#4654`, `#4734`, `#4755`)**: Tăng tốc giải mã/dither/vẽ ảnh trên ESP32-S3 qua `lib/ImageOps/` (assembly `.S` cho S3, fallback C++ cho C3) trong `Bitmap`, `GfxRenderer`, `PngToBmpConverter` và `ImageBlock`; bỏ qua dòng ngoài dải khi vẽ chữ grayscale theo dải; gom đọc dòng BMP qua `RowWindow`; bỏ kiểm tra Adler32 khi giải mã ảnh bìa PNG; và dùng `WIFI_FAST_SCAN` tránh timeout trên router dual-band.

## [v0.34] - 2026-12-02

### Đã thêm (Added)
- **Màn hình ngủ Ảnh ghép bìa sách**: Ghép các bìa sách đã lưu, làm nổi bật bìa sách đang đọc và hiển thị tiến độ đọc.
- **Hiển thị tốc độ đọc (WPM) trên Theme Desktop**: Bổ sung chỉ số từ/phút (`STR_STATS_WORDS_PER_MIN`) vào thẻ thống kê bên trái trên màn hình chính Desktop.

### Đã sửa (Fixed)
- **Menu EPUB và Ảnh ghép bìa sách**: Nút Back không còn điều chỉnh giá trị trong menu. Khi dựng ảnh ghép, mỗi bìa chỉ được đọc và lấy mẫu một lần, và tiêu đề được ẩn nếu không đủ chỗ.
- **Sách gần đây và Ảnh ghép bìa sách**: Mở nhanh sách mới hoặc sách ở vị trí khác vẫn đưa sách lên đầu danh sách gần đây. Ảnh ghép ưu tiên bìa tùy chỉnh hoặc bìa đầy đủ, căn giữa bìa nhỏ theo kích thước thật và hiển thị logo nếu vẽ bìa thất bại.
- **Cảm ứng khi chuyển màn hình trên Metalio E-Ink 4**: Chặn thao tác chạm còn giữ từ màn hình trước và nhận nhấc tay nhanh hơn khi bộ điều khiển CST816S ngừng phản hồi.
- **Cải thiện thao tác trên Metalio E-Ink 4**: Mở rộng vùng chạm của bốn nút dưới màn hình và ưu tiên mở menu EPUB khi đang dàn trang nền.
- **Giảm nháy màn hình trên Metalio E-Ink 4**: Dùng làm mới nhanh khi vào hoặc thoát chế độ ngủ và khi chuyển màn hình trong mục Truyền tệp.
- **Tối ưu RAM, tốc độ, sleep/wake & màn hình ngủ Book Collage trên Xteink X4 Classic (`x4-classic`)**: Chuyển bộ đệm tạm BW 48 KB trong `GfxRenderer::storeBwBuffer()` sang PSRAM trên thiết bị có PSRAM; phản hồi ngay khi nhấn nút (`onPress` / `onPressAndContinuous`) cho điều hướng theo hướng trong `SettingsActivity` và `EpubReaderDrawerActivity`; bật `allowFastInitialRefresh` khi mở sách đã cache từ Home/Thư viện/File Browser và khi wake từ sleep để tránh nháy đen `HALF_REFRESH`; triển khai `restoreVisibleFrame()` trong `FreeInkDisplay` / `Uc8279X4Driver` và lưu `sleep_frame.bin` trước khi sleep trên `x4-classic` để nạp lại khung hình trước vào `DTM1` khi wake giúp chuyển về Home/Reader bằng `FAST_REFRESH` không nháy đen; dùng `FAST_REFRESH` cho các màn hình ngủ 1-bit (`Collage`, `Minimal`, `Dashboard`, `Default`, `Blank`) trên `x4-classic` và giữ `HALF_REFRESH` + `ImageToneProfile::Legacy` (trên UC8279) cho màn hình ngủ 4-level grayscale (`Custom`, `Cover`); vẽ bìa trung tâm Book Collage bằng box-average + Floyd-Steinberg 1-bit trên nền 64 thẻ phủ kín góc màn hình.
- **Tối ưu vào/thoát EPUB và prefetch chương kế tiếp (`TASK-11`)**: Chỉ vẽ feedback mở sách một lần, bỏ khởi tạo optimizer-index lặp lại và nạp hyphenation theo nhu cầu; bỏ các lượt ghi state/stats/link stack khi không đổi và tái dùng danh sách sách gần đây ở Home khi metadata khớp; trên X3/máy không PSRAM, silent prefetch chỉ thử một lần, không xóa cache font SD và khôi phục framebuffer hiện tại.

## [v0.33] - 2026-12-02

### Đã thêm (Added)
- **Thanh điều khiển âm thanh trong trình đọc trên Metalio E-Ink 4**: Khi MP3 hoặc Read-Aloud đang chạy, thanh trạng thái EPUB hiển thị trạng thái phát và các nút play/pause, bài trước/sau, dừng, âm lượng, giọng đọc và đầu ra Bluetooth; chạm dòng trạng thái mở nhanh màn hình điều khiển đầy đủ. Thanh chỉ có trên `metalio-eink4` và ưu tiên xử lý chạm trước thao tác ẩn status bar.

### Đã sửa (Fixed)
- **Tối ưu vào/thoát EPUB và prefetch chương kế tiếp (`TASK-11`)**: Chỉ vẽ feedback mở sách một lần, bỏ khởi tạo hyphenation chưa cần, tránh lưu state/stats/link stack khi không đổi, tái sử dụng danh sách sách gần đây còn hợp lệ ở Home; trên X3 không PSRAM, prefetch không giải phóng cache font SD hay retry safe mode, khôi phục framebuffer và không thử lại mỗi frame nếu lần đầu thất bại. Giữ nguyên `textAntiAliasing=0`, `fastPageTurn=1`.
- **Tối ưu vòng lặp chính, hiệu năng EPUB/SD & SDK (`TASK-07` → `TASK-10`)**:
  - Đẩy task stack `metalio_tts`/`metalio_audio` sang PSRAM (có fallback), poll UART2 Bluetooth định kỳ trên `metalio-eink4`, cập nhật redraw `AudioPlayerActivity` khi đổi chế độ BT/tốc độ.
  - Loại bỏ dead code & khóa render rỗng trong `main.cpp`, cache `now = millis()`, giới hạn tilt 20 Hz, chỉ cập nhật `fadingFix` khi đổi.
  - Tái sử dụng handle ZIP EPUB khi cold-indexing, tái sử dụng directory handle khi quét thư viện SD, gộp đọc bitmap `SdCardFont` vào PSRAM 16 KB, và tắt tạm frontlight ngay khi bắt đầu sleep.
  - Port từ `Free-Ink/freeink-sdk`: giảm Flash (`FreeInkFont`, shared icon assets, bỏ BMI270 thừa), nhận diện panel X4 Pro BOE 4.28" từ `VER ID`, và cải thiện ổn định BLE page turner.

## [v0.32] - 2026-12-01

### Đã thêm (Added)
- **Thanh điều khiển âm thanh trong trình đọc trên Metalio E-Ink 4**: Khi MP3 hoặc Read-Aloud đang chạy, thanh trạng thái EPUB hiển thị trạng thái phát và các nút play/pause, bài trước/sau, dừng, âm lượng, giọng đọc và đầu ra Bluetooth; chạm dòng trạng thái mở nhanh màn hình điều khiển đầy đủ. Thanh chỉ có trên `metalio-eink4` và ưu tiên xử lý chạm trước thao tác ẩn status bar.
- **Trình đọc sách nói & Read-Aloud ngoại tuyến cho Metalio E-Ink 4 (`FREEINK_DEVICE_METALIO_EINK4`)**:
  - Hỗ trợ đọc thành tiếng (TTS) ngoại tuyến bằng `lib/vtts`, `lib/sonic` và các model giọng đọc cục bộ trong `/voices/` trên thẻ SD, phát qua loa tích hợp hoặc tai nghe Bluetooth (`MetalioBtAudioActivity`).
  - Hỗ trợ phát tệp âm thanh `.mp3` / `.wav` cục bộ từ `FileBrowserActivity` qua `AudioPlayerActivity` và `MetalioAudioPlayer`, đồng thời điều khiển phát nhạc trực tiếp trong menu vuốt xuống (`EpubReaderDrawerActivity`) khi đang đọc sách (chỉ bật cho `metalio-eink4`, không ảnh hưởng các target khác).

### Đã sửa (Fixed)
- **Tối ưu vòng lặp chính và tiết kiệm điện**: Loại bỏ nhánh wake/dead code và khóa render rỗng, dùng chung timestamp trong mỗi vòng lặp, chỉ cập nhật fading-fix khi cấu hình đổi, giới hạn kiểm tra tilt ở 20 Hz và chỉ poll UART Bluetooth trên Metalio E-Ink 4 khi đang ở chế độ phát tai nghe.
- **Cô lập build cho các target khác (`default` ESP32-C3, simulator)**: Gating `vtts`/`sonic` và `src/audio/` chỉ biên dịch cho `metalio-eink4`.
- **An toàn chuyển chương, luồng & bộ nhớ cho Read-Aloud / Audio**: Sửa lỗi chuyển chương khi hết trang, thoát trình đọc dừng audio, timeout ghi I2S có giới hạn, flush Sonic cuối đoạn/bài, chuyển buffer xử lý và task stack (`metalio_tts`, `metalio_audio`) sang PSRAM (có fallback internal RAM), poll UART2 Bluetooth định kỳ trong `main.cpp` (chỉ trên `metalio-eink4`), cập nhật redraw khi đổi chế độ BT/tốc độ trong `AudioPlayerActivity`, dùng `Storage`/`HalFile` có mutex và dừng audio trước khi bật USB MSC.
- **Tối ưu hiệu năng từ upstream CrossInk / CrossPoint (`TASK-09`)**:
  - Tái sử dụng handle file ZIP EPUB đang mở khi cold-indexing (`ZipFile`, `Epub` — từ CrossPoint PR #4619).
  - Tái sử dụng directory handle và dữ liệu tác giả đã stage khi quét thư viện SD (`LibraryBuilder` — từ CrossPoint PR #4603).
  - Gộp các lần đọc bitmap font SD liền kề vào buffer 16 KB PSRAM khi prewarm (`SdCardFont`, không bật anti-aliasing).
  - Nhận diện đúng tên file font style trên thẻ SD và tắt tạm frontlight ngay khi bắt đầu vào sleep (`HalFrontlight::setOutputSuspended`).
- **Tối ưu & sửa lỗi từ `Free-Ink/freeink-sdk` (`TASK-10`)**:
  - Giảm dung lượng Flash nhờ dùng chung icon assets, bỏ code BMI270 không dùng, tắt các tính năng FreeType thừa và bỏ bảng Adobe Glyph List cho CFF trong `FreeInkFont`.
  - Nhận diện panel **X4 Pro BOE 4.28"** chỉ từ `VER ID` (`XteinkDetect`) và cải thiện ổn định **BLE page turner** (chấp nhận connection parameters từ remote nhưng giữ supervision timeout của host).

### Đã thêm & Tối ưu (Added & Improved)
- **Đo tốc độ đọc WPM (Words/Min — Từ/phút) thay thế PPM (`BookReadingStats`, `GlobalReadingStats`, `EpubReaderActivity`)**:
  - Đếm chính xác số từ hiển thị trên từng trang EPUB (`forEachVisiblePageWord`) kết hợp thời gian đọc trang hợp lệ (đã lọc warmup, lật nhầm, và thời gian treo máy) để tính **WPM** thực tế, không bị sai lệch theo cỡ chữ hay lề trang.
  - Lưu trữ bền vững vào tệp phụ trợ `word_stats.bin` và `/.crosspoint/global_word_stats.bin` thông qua `two_slot::write` (an toàn khi mất điện, giữ nguyên hoàn toàn định dạng `stats_v6.bin` và `global_stats.bin` v3 để tương thích ngược, kèm kiểm tra `Storage.exists` tránh I/O thừa).
- **Hiển thị WPM trên Giao diện Thống kê (`DashboardTheme`, `BookStatsView`, `SleepActivity`)**:
  - Thay thế chỉ số **Pages/Min (PPM)** bằng **Words/Min (Từ/phút)** trên Dashboard, màn hình Reading Stats (theo từng sách & toàn bộ sách), và màn hình Sleep Reading Stats.
  - Tự động hiển thị `--` đối với sách cũ chưa có dữ liệu từ hoặc truyện tranh XTC.
- **Tối ưu Tốc độ Sleep (Sleep Cover, Cover Overlay & Page Overlay)**:
  - Mở rộng `rendersBeforeExit()` cho `COVER_OVERLAY` và `OVERLAY` (Page Overlay), vẽ màn hình sleep tức thì trước khi Reader ghi dữ liệu xuống thẻ SD.
  - Chuyển làm tươi màn hình Overlay trên X3 sang `HalDisplay::FAST_REFRESH`, loại bỏ độ trễ ~1.7s của `HALF_REFRESH`.
  - Tối ưu `CustomCoverResolver`: kiểm tra tồn tại thư mục `/.crosspoint/custom_cover` và `/custom_cover` trước khi quét danh sách ảnh ứng viên, giảm đáng kể I/O thẻ SD.
- **Tối ưu Tốc độ Wake trên X3 (giữ Deep Sleep tiết kiệm pin)**:
  - **RTC RAM Font Cache (`SdCardFontSystem.cpp`)**: Lưu đường dẫn và thông số font `.cpfont` vào RTC Slow Memory (`RTC_NOINIT_ATTR`) kèm checksum FNV-1a; khi Wake nạp thẳng file font không cần quét lại thư mục `/fonts` và `/.crosspoint/fonts` trên SD.
  - **Wake `FAST_REFRESH` (`main.cpp`)**: Bật `seamlessDisplayInit` và mở khóa `allowFastInitialReaderRefresh` / `FAST_REFRESH` cho cả Home và Reader khi Wake từ Deep Sleep trên X3.
  - **Lazy Optimizer Index (`ReaderActivity.cpp`)**: Bỏ qua quét `ensureOptimizerImageIndex()` khi Wake trực tiếp vào sách (`skipXLocations`).
- **Bản build riêng `x3-cozy` (nhánh `custom/cozy-cover`)**:
  - Sửa lỗi bệt đen ảnh bìa và tăng tốc render Cozy Cover bằng `GfxRenderer::drawBitmapSampled1Bit()` (lấy mẫu 1-đối-1 theo chiều tiến từ SD + ma trận Bayer 4×4, bỏ `Atkinson1BitDitherer`).
- **Chính sách Anti-Aliasing & Hiệu năng E-Ink**:
  - Duy trì mặc định `textAntiAliasing = 0` (Auto OFF) và `fastPageTurn = 1` (Auto ON) để bảo toàn tốc độ lật trang 1-bit tức thì.

## [v0.30] - 2026-11-26

### Đã thêm & Tối ưu (Added & Improved)
- **Tối ưu Tức thì Màn hình Ngủ Cover trên Xteink X3 (ESP32-C3)**:
  - **Phản hồi Sleep Cover < 100ms (`SleepActivity.cpp`)**: Cho phép `rendersBeforeExit` an toàn trên chip C3 khi ảnh bìa sách đã có cache `.bmp`. Màn hình đổi sang bìa sách ngay lập tức khi bấm nút nguồn (nhanh như dòng S3), các tác vụ lưu tiến độ và dọn dẹp Reader sẽ chạy ngầm ở phía sau.
- **Cắt giảm I/O Thẻ nhớ SD & Tối ưu Boot/Wake/Sleep**:
  - **Schema Cache cho `BatteryDiagnosticLog` (`BatteryDiagnosticLog.cpp`)**: Cache trạng thái header CSV (`static bool schemaVerified`), loại bỏ hoàn toàn 2 chu kỳ mở file và đọc header lặp lại ở mỗi lần Wake và Sleep trên tất cả các máy.
  - **`CachedCoverLookup` (`SleepActivity.h`, `SleepActivity.cpp`)**: Giảm số lượt tra cứu và kiểm tra file bìa trên thẻ nhớ SD từ 4 lần xuống còn 1 lần duy nhất trong `SleepActivity`.
  - **Tri-state NVS Wake Policy (`main.cpp`)**: Hàm `readWakeShortPressFromNvs()` trả về giá trị 3 trạng thái (-1/0/1), loại bỏ việc đọc/ghi đè NVS 2 lần lúc boot.
  - **Loại bỏ ghi đè `APP_STATE` dư thừa (`SleepActivity.cpp`, `main.cpp`)**: Cắt bỏ các lệnh `saveToFile()` thừa trong `selectRandomSleepImage()` và lược bỏ giải phóng font cache thừa trước Deep Sleep.
- **Cải tiến Trình Đọc & Giao diện**:
  - Nền trang Lưới ô ly tràn viền (Edge-to-Edge Grid) cho trình đọc EPUB/TXT.
  - Sửa triệt để lỗi đảo màu nền đen màn hình ngủ Reading Stats.

## [v0.29] - 2026-11-23

### Đã thêm & Tối ưu (Added & Improved)
- **Tối ưu Hóa Tốc độ Khởi động, Thức dậy & Vào Ngủ (Boot / Wake / Sleep Lazy Loading)**:
  - **Lazy Loading tài nguyên hệ thống (`I18n`, `HyphenationPackStore`, `filenameFontSystem`)**: Hoãn khởi tạo phân vùng ngôn ngữ (`I18N.ensureInitialized()`), gói ngắt từ (`hyphenationPacks.ensureLoaded()`) và font tên tệp (`filenameFontSystem.initialize()`) cho đến đúng thời điểm thực sự sử dụng, loại bỏ hàng loạt thao tác đọc Flash/SD không cần thiết trong `setup()`.
  - **Tăng tốc Quick Resume khi thức dậy (`main.cpp`)**: Khi thức dậy vào thẳng trang đọc sách với trang được cache sẵn (`WakeAction::QuickResume`), bỏ qua bước nạp trước font đọc từ thẻ nhớ SD (`preloadActiveReaderFontFromSd()`), giúp hiển thị trang sách tức thì.
  - **Giải phóng RAM Font SD trước khi vẽ Màn hình Ngủ & Gộp I/O (`SleepActivity.cpp`, `EpubReaderActivity.cpp`)**: Gọi `sdFontSystem.releaseFontCache()` trước khi render bìa ngủ (giải phóng bộ đệm `.cpfont` / `.ttf` tránh thiếu RAM khi giải mã ảnh bìa trên X3), đồng thời gộp lưu tiến độ đọc + thống kê trước khi vào `SleepActivity` để tránh tranh chấp I/O thẻ nhớ.
- **Tối ưu Hóa Vòng đời Tệp & Đa luồng cho Trình đọc EPUB (`BookMetadataCache`, `Section`, `ReaderActivity`)**:
  - **Chu trình 5 pha tuần tự trong `BookMetadataCache` (`BookMetadataCache.h`, `BookMetadataCache.cpp`)**: Tái cấu trúc quá trình dựng `book.bin` thành 5 pha tuần tự rõ ràng, đảm bảo tại mọi thời điểm chỉ mở tối đa **1 file handle** trên thẻ SD, kết hợp kiểm tra kích thước tối thiểu (`kMinBookBinSize = 37`) để phát hiện sớm file cache bị cụt/hỏng.
  - **An toàn đa luồng tuyệt đối với `bookFileMutex`**: Bảo vệ toàn bộ các thao tác đọc `bookFile` (`getSpineEntry`, `getTocEntry`, `findContentOpfItemByHref`, v.v.) bằng khóa `std::lock_guard<std::mutex> lock(bookFileMutex)`, ngăn chặn xung đột seek/read giữa luồng dựng trang nền và luồng UI.
  - **Đóng sớm File Handle khi dựng Section (`Section.cpp`)**: Tự động đóng tệp tạm `.section.bin.tmp` trước khi gọi parser HTML/EPUB giải nén chương sách (tránh giữ mở đồng thời file đích và file ZIP nguồn), chỉ mở lại ở chế độ append khi ghi footer.
  - **Bỏ qua đọc lại tệp `.xlocation` khi Resume (`ReaderActivity.h`, `ReaderActivity.cpp`)**: Bổ sung `XLocationLoadMode::Skip` khi mở sách ở chế độ `Resume` (vị trí trang/chương đã có sẵn trong `APP_STATE`), giảm thêm lượt truy cập thẻ nhớ SD khi mở lại sách đang đọc.

## [v0.28] - 2026-11-20

### Đã thêm & Tối ưu (Added & Improved)
- **Khắc phục Triệt để Lỗi Layout Desktop Theme trên Máy Dùng Nút Bấm Vật lý (X3, X4 Classic, X4 Pro)**:
  - Sửa lỗi thẻ *Continue Reading* (Sách đang đọc) bị vẽ tràn đè lên 4 tab phím điều hướng (`[ Menu ] [ Browse ] [ Settings ] [ Read ]`) ở đáy màn hình.
  - Tự động trừ vùng đệm `getButtonHintsReserve()` (40px) và căn chỉnh khoảng cách thoáng `8px` giữa thẻ sách và thanh phím bấm; khung hình nền (*Wallpaper*) tự động co giãn theo tỷ lệ màn hình.
- **Tính năng Nền trang (Page Background) Đa dạng cho Trình Đọc Sách (EPUB & TXT)**:
  - Bổ sung menu chọn **Nền trang** với 9 chế độ hoa văn trực quan theo chuẩn dpReader:
    1. Tắt (`TẮT`)
    2. Chấm thưa (Fine dots)
    3. Chấm dày (Dense dots - bullet journal)
    4. Gạch đứt mảnh (Light dash)
    5. Gạch đứt đậm (Heavy dash)
    6. Dòng kẻ mảnh (Thin line)
    7. Dòng kẻ đậm (Thick line)
    8. Lưới ô ly nhỏ (Small grid - 4 ô vuông)
    9. Lưới ô ly lớn (Large grid - 3 ô caro tập học sinh)
  - **Menu trực quan bằng hình vẽ vector**: Thay vì chỉ hiển thị chuỗi ký tự text, menu tự động vẽ các nét minh họa đồ họa thực tế (đường chấm, nét đứt, dòng kẻ, ô lưới caro) trực tiếp vào từng hàng kèm dấu tick `✓` ở mục đang chọn.
  - **Căn chỉnh Y theo chân dòng chữ (Font Baseline)**: Đường kẻ bám chính xác 100% vào chân các ký tự trên trang (`baseline + 1`), không bị cắt ngang thân chữ; tự động bổ sung đường kẻ đệm ở khoảng cách ngắt đoạn (paragraph gaps) và tiếp nối đến cuối trang.
  - **Lưu cấu hình vĩnh viễn**: Lưu trực tiếp vào `/settings.json` trên thẻ nhớ SD, duy trì liên tục giữa các lần mở/thoát sách.
- **Tối ưu Kiến trúc Bộ nhớ ESP32-C3 trên X3 (Bảo vệ RAM Wi-Fi File Transfer)**:
  - Tắt hoàn toàn Bluetooth trên X3 (`CONFIG_BT_ENABLED=n`), giải phóng ~60 KB DRAM nội bộ quý giá, khắc phục triệt để lỗi crash / ngắt kết nối khi truyền file Wi-Fi (`CrossPointWebServerActivity`).
  - Giữ nguyên Bluetooth cho các thiết bị ESP32-S3 (Metalio 4, X4 Pro, X4 Classic) có 8 MB PSRAM.
- **Tích hợp Điều Khiển Lật Trang Không Dây Bluetooth (BLE Page Turner)**:
  - Hỗ trợ remote BLE lật trang cho các thiết bị ESP32-S3 (Metalio 4, X4 Pro, X4 Classic).
  - Thêm menu Cài đặt Bluetooth riêng biệt với công tắc Bật/Tắt và chức năng quét & ghép nối remote.
- **Cô lập & Phục hồi Độ Chuẩn xác Phím Bấm Giữa các Dòng Máy**:
  - Tách biệt hoàn toàn logic phím cảm ứng dạng viên thuốc (pill button) và phím AI của Metalio 4 vào cờ biên dịch `#if FREEINK_DEVICE_METALIO_EINK4 && CROSSINK_APP_CAP_TOUCH`.
  - Khôi phục nguyên bản hành vi phím cạnh và 4 phím trước trên X4 Classic, X3 và X4 Pro, loại bỏ triệt để hiện tượng sai lệch map phím và lỗi kẹt phím nguồn ảo gây chụp ảnh màn hình liên tục khi bấm phím cạnh phải.
- **Tối Ưu Hóa Tốc Độ Toàn Diện cho X3 (Boot, Mở Sách & Về Home Siêu Nhanh)**:
  - **Home I/O Lazy Loading**: Loại bỏ vòng lặp quét đĩa `Storage.exists` cho danh sách sách gần đây trên X3; bỏ quét tìm Bookmark/Clipping lúc vào Home.
  - **Tối ưu Desktop Theme trên X3**: Chuyển hình nền Desktop Theme trên X3 sang 1-bit Dither trực tiếp vào Framebuffer, loại bỏ hoàn toàn quy trình multi-pass 4-gray (chia buffer LSB/MSB) giúp màn hình Home hiển thị tức thì trong 1 lượt (~350ms) không bị chớp nháy.
  - **Tối ưu Mở Sách & Đồng Bộ**: Kiểm tra bộ nhớ `hasCredentials()` trước khi đọc đĩa; kiểm tra sự tồn tại của thư mục bookmark/clipping trước khi quét file con, giảm hơn 8 lần I/O qua bus SPI SD.
  - **Khởi động Nhanh**: Tận dụng ngôn ngữ tích hợp trong ROM Flash (Tiếng Việt & Tiếng Anh) khi `generation == 0`, bỏ qua chu kỳ mở và ánh xạ phân vùng Flash khi thức dậy.
  - **Triệt tiêu Overhead BLE trên X3**: Bao bọc toàn bộ code BLE Page Turner bằng cờ điều kiện `#if !FREEINK_DEVICE_X3`, giải phóng hoàn toàn chu kỳ CPU trong vòng lặp chính `loop()`.

## [v0.26] - 2026-11-16

### Đã thêm & Tối ưu (Added & Improved)
- **Home Theme Mới: `Desktop` (`UI_THEME::DESKTOP`) cho X3, X4 Classic & X4 Pro**:
  - Bố cục tối giản gồm vùng tranh minh họa trên cùng (nạp ngẫu nhiên file `.bmp` từ thư mục `/wallpaper` trên thẻ SD bằng thuật toán Reservoir Sampling `O(1)` RAM), 2 thẻ thống kê cạnh nhau (*Today's reading* kèm chuỗi ngày đọc *streak*, *This week* kèm tổng phút tuần, trung bình ngày và biểu đồ 7 ô vuông `M T W T F S S` tô 4 mức sắc độ từ `DailyReadingStats`), và thẻ *Continue Reading* có bìa sách thu nhỏ `78×114`, `% đã đọc`, thời gian đọc, thanh tiến trình và viền focus `2px`.
  - Hỗ trợ 2 chế độ hiển thị ảnh nền trong **Settings → Display → Ảnh nền Desktop (`Desktop Wallpaper`)**: **`1-bit (Nhanh)`** (tự dither ảnh về 1-bit, vẽ 1 pass `FAST_REFRESH` không chớp) và **`4 mức xám (Mịn)`** (chạy thêm pass `displayGrayBuffer` cho ảnh đa sắc xám ở lần nạp Home đầu tiên).
  - Tự động ẩn tiêu đề và icon `≡` trên máy dùng nút vật lý (**X3**, **X4 Classic**) để tối đa hóa không gian hiển thị; chỉ hiển thị icon chạm `≡` ở góc trên bên phải và thanh 3 icon cảm ứng dưới đáy trên **X4 Pro**.
- **Tích hợp Sẵn Ảnh Stock Wallpaper 4-Gray & 1-Bit (Không Cần Thẻ Nhớ)**:
  - Nhúng trực tiếp ảnh artwork cô gái và thỏ biểu tượng firmware đọc sách bên hồ vào mã nguồn (`DesktopStockWallpaper.h`) với cả 2 mảng: `kBitmap4Gray` (2-bit packed 4 mức xám chuẩn profile `ImageToneProfile::Even`) và `kBitmap1Bit` (Atkinson dithering sắc nét).
  - Khi máy chưa có thư mục `/wallpaper` hoặc thư mục trống, Theme Desktop tự động hiển thị ảnh stock này mà không cần tải thêm bất kỳ file ngoài nào.
- **Khắc phục Triệt để Lỗi Nháy Màn Hình ("Nháy Màn") & Tối ưu Bộ Đệm**:
  - Sửa lỗi kẹt `_inGrayscaleMode` trên driver SSD1677 của **X4 Classic** bằng cách định tuyến chuẩn qua chu trình Overlay Grayscale riêng biệt, ngăn chặn hoàn toàn việc các lần làm tươi sau bị đẩy lên `Half Refresh` kèm chớp đen (`blackPulseClean`).
  - Chấm dứt hiện tượng re-arm grayscale trên mỗi lần bấm phím: khi người dùng di chuyển con trỏ giữa các nút ở đáy màn hình chính, hệ thống giữ nguyên bộ đệm và chỉ cập nhật vi sai (`FAST_REFRESH`) siêu tốc, êm ái.
  - Tối ưu `HomeActivity::storeCoverBuffer()` sử dụng PSRAM (`heap_caps_malloc`) trên **X4 Classic** và **X4 Pro**, đồng thời bổ sung cơ chế fallback vẽ trực tiếp không chớp trên **X3** (ESP32-C3) kể cả khi bộ nhớ SRAM nội bộ bị phân mảnh.
- **Rút gọn & Khử trùng lặp luồng Thumbnail Home (`HomeActivity.cpp`)**:
  - Hợp nhất các nhánh tính kích thước & đường dẫn ảnh bìa (`Minimal`, `Dashboard`, `Desktop`) về `exactHomeCoverDimensions()` và `exactHomeCoverPath()`.

## [v0.25] - 2026-11-12

### Đã gỡ bỏ & Dọn dẹp (Removed & Cleaned Up)
- **Gỡ bỏ Từ điển StarDict (X3, X4 Classic, X4 Pro)**:
  - Loại bỏ toàn bộ hệ thống tra từ điển StarDict (`Dictionary*`, `DictionarySelectActivity`, `DictionaryWordSelectActivity`, `DictionaryDefinitionActivity`, `DictionarySuggestionsActivity`, `LookedUpWordsActivity`, `DictHtmlRenderer`, `LookupHistory`, `WordSelectNavigator`, `TextSelectionOverlay`) cùng các mục cài đặt/menu từ điển liên quan, giúp giải phóng dung lượng Flash lớn và đơn giản hóa trình đọc.
  - Bảo toàn trọn vẹn tính năng **Clippings (`ClipSelectionActivity` / Lưu trích dẫn)**, **Quick Actions**, toàn bộ bộ font tích hợp (`bitter`, `lexenddeca`, `inter_`) và khả năng tương thích ngược schema cấu hình cũ (`SHORT_PWRBTN`, `BookReaderSettingsData`).
- **Tỉa Driver Màn hình & Tách Driver IMU `QMI8658` Thuần cho X3/X4 (Không sửa submodule `freeink-sdk`)**:
  - Thêm [`scripts/prune_freeink_sdk.py`](scripts/prune_freeink_sdk.py) lọc bỏ các driver e-paper không dùng trong `FreeInkDisplay` theo từng dòng máy (`Ed2208M5`, `It8951`, `LgfxEpd`, `M5Official`, `PaperMono`, `Ssd2677`, `Uc8253Murphy`, `Uc8279cA4` và tách chéo driver giữa X3 và X4).
  - Loại khỏi biên dịch `freeink-sdk/libs/hardware/Imu/src/Imu.cpp` (chứa bảng firmware BMI270 `8,712 B`) và thay bằng [`src/platform/ImuQmi8658.cpp`](src/platform/ImuQmi8658.cpp) chỉ dùng cảm biến QMI8658 cho tính năng nghiêng lật trang trên X3 & X4 Classic.
- **Dọn mã thừa & Đồng bộ thương hiệu `CrossImple`**:
  - Xóa mã `BackupStats`/`StatsBackup` không còn đường gọi, giao diện Web Portal plugin cũ (`RunnerPageHtml`, `PluginHostJs`, `runner.*`), 15 header/icon & ảnh `crossink*.png` không sử dụng, và target CI `sticky`/`picco` trong `.github/workflows/release.yml`.
  - Chặn biên dịch `-<simulator/>` trên firmware thật trong `platformio.ini`, đồng bộ URL/tiền tố OTA (`3r1pm4V/CrossImple`, `crossimple_<board>_v`), `ReleaseNotes.h` (`0.25`) và giao diện WebUI về tên **CrossImple**.
- **Kích thước firmware `v0.25` (so với `v0.24`)**:
  - `crossimple_x3_v0.25.bin`: `5,736,896 B` (giảm `134,768 B`, còn trống `816,704 B` trên phân vùng OTA).
  - `crossimple_x4-classic_v0.25.bin`: `5,185,120 B` (giảm `129,328 B`, còn trống `1,368,480 B` trên phân vùng OTA).
  - `crossimple_x4-pro_v0.25.bin`: `5,303,136 B` (giảm `139,200 B`, còn trống `1,250,464 B` trên phân vùng OTA).

## [v0.24] - 2026-11-12

### Đã thêm & Tối ưu (Added & Improved)
- **Hoàn thiện Chuẩn hóa Dấu Tiếng Việt NFD -> NFC Toàn Diện (X3, X4 Classic, X4 Pro)**:
  - Mở rộng cơ chế gộp dấu Unicode tổ hợp (`utf8ComposeNfc`) từ thân sách EPUB sang **trình đọc TXT** (`TxtReaderActivity.cpp`, `Txt.cpp` — giữ nguyên offset byte tệp và ngắt dòng theo cụm chữ có dấu) và **tiêu đề/tác giả/mục lục EPUB** (`ContentOpfParser.cpp`, `TocNcxParser.cpp`, `TocNavParser.cpp`), tái sử dụng bảng `Utf8ComposeTable` có sẵn (~`0 bytes` RAM tĩnh thêm trên X3).
- **Dựng trước Framebuffer Trang Kế tiếp trên PSRAM (X4 Classic & X4 Pro)**:
  - Thêm bộ đệm `NextPageFrameCache` trên PSRAM (`EpubReaderActivity.cpp`, chỉ biên dịch khi `BOARD_HAS_PSRAM`): sau khi đứng yên đọc 400 ms, tự động dựng trước trang văn bản kế tiếp + thanh trạng thái vào bộ đệm 48 KB PSRAM để lật trang tiếp theo tức thì.
- **Bộ lọc Kéo Đậm Nét Chữ Bitmap `1/16 px` cho Font `.ttf`/`.otf` (X4 Classic & X4 Pro)**:
  - Tích hợp thuật toán `applyStrokeFilterFine` trên PSRAM (`HalScalableFont.cpp`) cho tùy chọn **Độ đậm (`Weight`)** trong *TTF Render Options* (`-0.50 px` đến `+1.00 px`), giữ nét/dấu Tiếng Việt sắc nét và không đổi `advance` (mức *Default* giữ nguyên đầu ra `v0.23`).
- **Tăng tốc Sleep Siêu Nhanh với Bìa 1-bit `FAST_REFRESH` & 4 Chế độ Bộ lọc Bìa (X3, X4 Classic, X4 Pro)**:
  - Mở rộng mục *Bộ lọc bìa* (`SLEEP_SCREEN_COVER_FILTER`) thành 4 tùy chọn: **Không** (`NO_FILTER`, mặc định), **Tương phản** (`BLACK_AND_WHITE`), **Đảo ngược** (`INVERTED_BLACK_AND_WHITE`) và **4 mức xám** (`FOUR_LEVEL_GRAYSCALE`).
  - Ba mode 1-bit (`Không`, `Tương phản`, `Đảo ngược`) tự động cache bìa BMP 1-bit (~48 KB) qua `Atkinson1BitDitherer` và vẽ thẳng qua `drawBitmap1Bit()` + `HalDisplay::FAST_REFRESH` (1 pass siêu nhanh ~435 ms trên X3, không chớp full màn hình); chọn **4 mức xám** nếu muốn hiển thị bìa đa sắc xám.
  - Bỏ quét lại `folderFingerprint()` toàn bộ thư mục ảnh ngủ mỗi lần vào sleep (`ImageFolderIndex`), gộp ghi đồng bộ khi thoát reader (`EpubReaderActivity.cpp`, `SyncState.cpp`).
- **Tăng tốc Wake trên X3 & Giảm SD I/O Khởi động (X3, X4 Classic, X4 Pro)**:
  - Trên UC8253 X3, [`HalDisplay::applyX3HalfRefreshResync()`](lib/hal/HalDisplay.cpp) chạy thẳng **1 pass `_half` scrub** cho frame Wake đầu tiên thay vì ép `requestResync` (`_full + 200ms + _fast`), rút ngắn mạnh thời gian chờ màn hình khi đánh thức máy (các lần làm sạch định kỳ/thủ công trong lúc đọc vẫn giữ `requestResync(1)`).
  - Hoãn pre-pin ~230 ký tự tiếng Việt `.cpfont` sang lần prewarm thứ hai trên X3 (`SdCardFont.cpp`), tắt mặc định `customBootscreenEnabled = 0`, và hoãn nạp font `.cpfont` khi Wake về Home (`SdCardFontSystem.cpp`, `main.cpp`).
  - Cache marker `optimizer-images.absent` theo kích thước `.epub` (`Epub.cpp`) để khỏi mở `.epub` duyệt lại ZIP Central Directory mỗi lần Wake; bỏ `pruneMissing()` 18 sách ở `RecentBooksStore::addOrUpdateBook()`, bỏ `Dictionary::isValidDictionary()` khỏi `setup()`, và tránh `APP_STATE.saveToFile()` thừa khi `openEpubPath` không đổi.
  - Dọn bỏ nhánh `MonochromeTextScope` / `monochromeTextThreshold_` / `Plane::BWMonochrome` không còn tác dụng.

## [v0.23] - 2026-11-10

### Đã sửa & Tối ưu (Fixed & Improved)
- **Khắc phục Triệt để Lỗi Thiếu RAM khi Nạp Font `.cpfont` từ Thẻ nhớ (X3, X4 Classic, X4 Pro)**:
  - **Tận dụng 8 MB PSRAM trên X4 Classic & X4 Pro (`SdCardFont.cpp`, `SdCardFont.h`):** Bảng tra cứu khoảng ký tự BMP/Full (`bmpIntervals`, `fullIntervals`) và bộ đệm glyph bitmap (`contentBitmap_`) của font `.cpfont` được phân bổ trực tiếp lên PSRAM, giải phóng hàng chục KB SRAM nội bộ quý giá, giúp các bộ font kích thước lớn (như Mali 1.0 MB - 2.3 MB) nạp mượt mà, không bao giờ bị nghẽn RAM.
  - **Tối ưu Bộ nhớ Tinh gọn cho X3 (`SdCardFontManager.cpp`):** Tự động bỏ qua việc nạp ngầm 2 file font phụ (`loadContentSizes`) trên các thiết bị không có PSRAM (ESP32-C3), bảo toàn nguyên vẹn **24 KB SRAM** quý giá cho trình đọc sách như trên bản v0.16.
  - **Ngăn ngừa Lỗi Tràn RAM khi Ghim Ký tự trên X3 (`SdCardFont.cpp`):** Giới hạn cơ chế pre-pin 230 ký tự tiếng Việt với font cỡ thường (`advanceY <= 28`), tránh cấp phát mảng bitmap quá lớn gây lỗi `STR_MEMORY_ERROR` khi người dùng đọc ở cỡ chữ lớn (18pt, 20pt).
  - **Hạ Ngưỡng Bộ nhớ Quét Danh mục Font (`SdCardFontRegistry.cpp`):** Giảm mức RAM kiểm tra ban đầu từ 34 KB xuống mức tối ưu (reserve 32 families và 4 KB buffer kiểm tra), cho phép quét danh mục font thẻ nhớ mượt mà ngay cả khi đang đọc sách hoặc chạy WebServer.
  - **Loại bỏ Tự động Rollback Font trong Drawer (`EpubReaderDrawerActivity.cpp`):** Không tự ý huỷ bỏ font người dùng đã chọn khi khung xem trước (preview) tạm thời thiếu RAM; đảm bảo thiết lập font luôn được lưu và áp dụng chuẩn xác cho trang sách.
- **Đồng bộ Hoàn hảo Độ nét Chữ & Hinting theo Chuẩn v0.16 (Toàn bộ Thiết bị)**:
  - Khôi phục mặt nạ `Plane::BWMonochrome = 0x0e` trong `GlyphBitmap.h` và `GfxRenderer.cpp`, đảm bảo các pixel coverage mức 1 (>= 25%) không bị gọt mỏng nét khi lật trang.
  - Tắt mặc định `fastPageTurn = 0` / `textAntiAliasing = 0` trên dòng chip S3 (X4 Classic / X4 Pro), đưa trải nghiệm hiển thị sắc nét, đậm đà trở lại như v0.16.
  - Đồng bộ chuẩn FreeType `advance.x` đã hinting trong `HalScalableFont.cpp`, chấm dứt hiện tượng co giãn nét chữ tiếng Việt.

## [v0.22] - 2026-11-09

### Đã thêm & Tối ưu (Added & Improved)
- **Bộ 4 Tối ưu Chuyên sâu dành riêng cho Xteink X3 (`crossimple_x3_v0.22.bin`, giữ nguyên X4 Classic & X4 Pro)**:
  - **Vietnamese Core Pre-Pinning (`SdCardFont.cpp`):** Tự động ghim cố định bảng chữ cái ASCII + 134 ký tự Tiếng Việt có dấu & dấu câu (~230 ký tự, chỉ ~8–10 KB RAM) vào `miniBitmap` ngay từ trang đầu tiên khi RAM trống >= 40 KB, giúp các lần lật trang tiếp theo trên X3 đạt tỷ lệ Cache Hit gần như 100%, **0 lần đọc thẻ nhớ SD** và giảm hao pin thẻ nhớ SPI.
  - **ROM Thuần X3 (`-DFREEINK_DEVICE_X3=1 -DFREEINK_DEVICE_X4=0 -DFORCE_DEVICE_X3=1`):** Tách hẳn driver màn hình `SSD1677` (`800×480`), bảng xung LUT của X4 ver 1 (C3) và bỏ qua bước probe `XteinkDetect` lúc khởi động để tối ưu tốc độ Wake và dung lượng Flash cho X3 *(Lưu ý: File `crossimple_x3_v0.22.bin` dành riêng cho phần cứng Xteink X3)*.
  - **Tắt `ENABLE_SERIAL_LOG` ở bản Release X3 (`-DLOG_LEVEL=0`):** Loại bỏ hàng ngàn chuỗi format log, lệnh ghi FIFO USB-Serial/JTAG trong lúc mở chương EPUB, giải nén ZIP và dựng trang trên chip đơn nhân RISC-V `ESP32-C3`.
  - **Adaptive Idle Polling (`InputWake.cpp` & `main.cpp`):** Tự động giãn tần số quét thang điện trở ADC ngầm từ `10 ms` (100 Hz) xuống `20 ms` (50 Hz) và chu kỳ nghỉ vòng lặp chính từ `50 ms` lên `100 ms` sau 3 giây không chạm phím (phản hồi tức thì ở `2 ms` ngay khi bấm nút), tiết kiệm thêm ~15–20% pin khi đang đọc.
- **Đồng bộ 100% hiển thị Font `.ttf` / `.otf` & `.cpfont` chuẩn `v0.16` (X4 Classic, X4 Pro & X3)**:
  - Khôi phục mặt nạ `Plane::BWMonochrome = 0x0e` trong `GlyphBitmap.h` và `bwLimit = 3` trong `GfxRenderer.cpp`, giữ nguyên trọn vẹn cả 3 mức độ đậm (`1, 2, 3` — từ ngưỡng `>= 25%` coverage) ngay cả khi bật **Lật trang siêu tốc (`Fast Page Turn = ON`)**, loại bỏ triệt để hiện tượng chữ bị gọt mảnh hoặc đứt nét.
  - Chuẩn hóa pipeline FreeType `AF_LATIN_HINTS_STEM_ADJUST` kết hợp `stemDarkening = true` mặc định, lượng tử hóa 4 mức xám `(4, 8, 12)` và làm tròn chiều cao dòng `((height26_6 + 32) >> 6)` giống hệt `v0.16`.
  - Bổ sung cơ chế tự động chuyển đổi `"characterSpacing": 2` (`0px` ở `v0.16`) sang mốc trung tâm mới `5` (`0px` ở `v0.22`) kèm cờ `characterSpacingSchema = 2` trong `settings.json`, khắc phục lỗi chữ bị ép sát `-1.5px` khi nâng cấp từ `v0.16`.
  - Tự động nâng cấp cấu hình `ttf-rendering.json` và tự động dàn trang lại trong trình đọc `TXT` khi thay đổi `TTF Render Options` mà vẫn giữ nguyên vị trí trang đang đọc.
- **Nâng cấp Bộ đệm Font PSRAM lên 2048 Slot (2-Way Set-Associative LRU + MurmurHash3 64-bit)**:
  - Mở rộng `PixelCacheSlots`, `MetricCacheSlots`, `KerningCacheSlots` từ `512` lên `2048` slot trên PSRAM (0 byte RAM nội).
  - Thay hàm modulo tuyến tính bằng bộ trộn bit 64-bit MurmurHash3 (`fmix64`) và cấu trúc 2-Way Set-Associative LRU, loại bỏ triệt để hiện tượng đụng độ băm chu kỳ `0x1E00 = 15 × 512` giữa hai vùng dấu tiếng Việt (`U+00C0..U+00F9` và `U+1EA0..U+1EF9`) cũng như giữa 4 kiểu chữ (`Regular`/`Bold`/`Italic`/`BoldItalic`).

### Đã gỡ bỏ (Removed)
- Gỡ bỏ hoàn toàn mã nguồn của tính năng chia sẻ ngang hàng (Nearby File Transfer, Nearby Stats Sync, Nearby Position Sync) và thư viện liên kết `NearbyTransfer`.
- Gỡ bỏ hoàn toàn hệ thống Plugin (Plugin System, Plugin Hub, Plugin Server, Plugin Reader Events, các API Web `/api/plugin*` và route liên quan).
- Dọn dẹp tàn dư cài đặt cũ: xóa cờ cấu hình `autoBackupStats` và chuỗi dịch tự động sao lưu ngầm không còn dùng.
- Gỡ bỏ các môi trường build thử nghiệm upstream không sử dụng: Picco (`picco`, `picco-debug`) và Sticky (`sticky`, `sticky-debug`, `sticky-simulator`).
- Giảm ~200–220 KB dung lượng Flash và ~1.9 KB RAM tĩnh trên mọi thiết bị.

### Đã thay đổi (Changed)
- Đơn giản hóa thanh điều hướng trang chủ CoverGrid từ 5 tab động thành 4 tab cố định (File Browser, Library, File Transfer, Settings).
- Tinh giản bộ nhớ và mã nguồn của các trình đọc (EPUB, TXT, XTC) khi loại bỏ các hook sự kiện plugin.

## [v0.21] - 2026-11-06

### Added
- **Hỗ trợ Font Tiếng Trung / CJK Dung lượng lớn & Font Fallback Trình đọc sách (X4 Classic & X4 Pro)**:
  - Mở rộng giới hạn font ngoài (`MaxFileBytes`) lên **16 MB** và `MaxFamilyBytes` lên **32 MB** cho cả thẻ nhớ lẫn Web Upload (tương thích hoàn hảo với các bộ font CJK đầy đủ như Noto Sans SC 10-14 MB).
  - Tự động gắn font dự phòng CJK (chọn trong *Cài đặt > Thiết bị > Font dự phòng*) trực tiếp vào trình đọc sách EPUB & TXT. Khi người dùng chọn 1 Font Latin yêu thích (ví dụ Mali) + 1 Font dự phòng CJK, thiết bị sẽ hiển thị song song mượt mà cả tên sách ngoài UI lẫn nội dung tiếng Trung bên trong mà không còn bị lỗi ký tự `????`.
  - Áp dụng kỹ thuật streaming FreeType thông minh: font nhỏ (<= 2 MB) giữ trọn trong PSRAM để lật trang nhanh, font CJK lớn (> 2 MB) tự động stream với bộ đệm tiền tố 1 MB PSRAM, đảm bảo an toàn tuyệt đối cho bộ nhớ.
- **Tinh giản Siêu Sạch theo Tinh thần CrossImple (Clean Pruning)**:
  - Loại bỏ hoàn toàn khỏi giao diện người dùng (UI) và chu trình vận hành các tính năng thừa thãi so với định vị máy đọc sách tinh gọn:
    - Gỡ bỏ hoàn toàn menu và hệ thống **Plugins & Plugin Hub**.
    - Gỡ bỏ tính năng **Chia sẻ & Đồng bộ sách ngang hàng tầm gần (Nearby Book Transfer & Nearby Stats Sync)**.
    - Gỡ bỏ tính năng **Upload thống kê đọc sách lên Cloud (StatsUploadActivity)** và **Tự động sao lưu thống kê ngầm (Auto Backup Stats)**.
  - Giữ lại trọn vẹn và tối ưu các tính năng đọc sách cốt lõi: **KOReader Sync** (Sync Server), **OPDS Catalog Browser**, toàn bộ tùy chỉnh chuyên sâu của **Reader Font & Formatting** (8..44pt, Margin, Spacing, Line Height, Focus/Guide Mode), các bộ **Themes** (Minimal, Dark, Cozy, Pixel,...) và **Phím tắt (Button Remap)**.
- **Chế độ Lật trang 1-Bit Siêu tốc (Monochrome Fast-Turn Mode)**:
  - Khi đọc các trang sách chỉ có chữ thuần túy (`!pageHasImages`), hệ thống tự động bỏ qua toàn bộ chu trình tính toán đa mức xám (grayscale anti-aliasing) và bộ đệm trung gian để dựng trực tiếp qua chế độ làm mới vi sai 1-bit (<150ms).
  - Tốc độ lật trang tức thì, phản hồi siêu nhạy và tối ưu hóa thời lượng pin cho máy E-ink.
  - Có thể bật/tắt linh hoạt trong mục Cài đặt Trình đọc sách (*Reader Settings > Lật trang siêu tốc / Fast Page Turn*).
- **Tự động ngắt WiFi thông minh (Network Idle Auto-Off Timer)**:
  - Tự động phát hiện trạng thái không có hoạt động truyền dữ liệu mạng trong 5 phút ở chế độ Truyền tệp (File Transfer / Web Server / WebDAV / WebSocket).
  - Tự động đóng dịch vụ và tắt nguồn bộ thu phát WiFi (`WiFi.mode(WIFI_OFF)`), bảo vệ thiết bị không bị cạn sạch pin nếu người dùng quên tắt kết nối.
- **Bộ lọc Thư mục Rác Hệ điều hành (OS Junk Blacklist Filter)**:
  - Tích hợp bộ lọc tập trung nhận diện và loại trừ triệt để các thư mục, tập tin rác hệ thống phát sinh khi cắm thẻ nhớ vào máy tính macOS, Windows, Android (`$RECYCLE.BIN`, `.Spotlight-V100`, `.Trashes`, `.fseventsd`, `Android`, `LOST.DIR`, `Thumbs.db`,...).
  - Áp dụng đồng bộ xuyên suốt từ Thư viện (Library Indexer), Duyệt tệp (File Browser) đến bộ duyệt thư mục sách (Folder Book Iterator), giúp danh sách tệp luôn tinh gọn, ngăn ngừa lỗi quét thẻ và giữ trọn tinh thần Simple.
- **Làm mới Toàn trang Thông minh (Smart Contextual Full-Refresh)**:
  - Tự động kích hoạt chu trình làm mới toàn diện (`HALF_REFRESH`) ngay khi lật qua khỏi một trang sách có chứa ảnh minh họa hoặc hình vẽ phức tạp, giúp quét sạch triệt để hiện tượng lưu ảnh / bóng mờ (ghosting).
  - Với các trang chữ thông thường tiếp theo, thiết bị tự động duy trì chu kỳ làm mới theo đúng số trang người dùng đã cài đặt, cân bằng hoàn hảo giữa độ nét chữ và tốc độ đọc.

## [v0.20] - 2026-11-06

### Added
- **Tối ưu Hiệu năng EPUB & Nâng cao Độ ổn định Hệ thống**:
  - **Tối ưu chỉ mục sách lớn (Large EPUB Fast Indexing)**: Cho phép nhảy trang tức thời theo phần trăm (%) mà không cần quét lại toàn bộ các chương sách trước đó; tối ưu hóa bộ nhớ đệm giúp mở mượt mà các tập EPUB dung lượng lớn và hàng ngàn trang.
  - **Khắc phục lỗi tràn RAM danh sách Dấu trang (Bookmark List Crash Fix #892)**: Tái cấu trúc cơ chế nạp danh sách bookmark theo trang, giúp hiển thị mượt mà và ổn định ngay cả với sách có hàng trăm đánh dấu trang.
  - **Khôi phục nhanh khi thức dậy (Quick Resume #870)**: Ghi nhớ và giữ nguyên trang sách hiện tại qua các chu kỳ Sleep/Wake mà không phải dựng lại từ đầu.
  - **Khắc phục lỗi bộ nhớ thấp OPDS HTTPS (#836)**: Tối ưu bộ đệm TLS wolfSSL giúp kết nối và tải sách từ các thư viện OPDS qua giao thức HTTPS bảo mật trên ESP32 mà không lo thiếu heap.
  - **Hoàn thiện ngắt từ đoạn văn dài (Long Paragraph Hyphenation Chunk Split #844)**: Đảm bảo các đoạn văn dài có tính năng gạch nối từ tự động (hyphenation) không bị ngắt quãng hoặc lỗi căn lề giữa chừng.
  - **Bảo toàn chuỗi ngày đọc sách qua nửa đêm (Midnight Reading Streak)**: Ghi nhận chính xác mốc chuyển giao ngày (00:00) trong khi đang đọc để bảo toàn chuỗi đọc liên tục mà không bị đứt đoạn thống kê.
  - **Tối ưu bộ nhớ Web Server & WebDAV**: Giảm dung lượng chiếm dụng RAM khi bật chế độ quản lý file qua trình duyệt web.

- **Nâng cấp Trình đọc sách & Hiển thị Font chữ chuyên nghiệp**:
  - **Hỗ trợ Font nhúng trong EPUB (Embedded Fonts trên ESP32-S3)**: Tự động trích xuất và hiển thị các bộ font nhúng sẵn trong tệp EPUB trên X4 Classic & X4 Pro.
  - **Hỗ trợ Font tĩnh định dạng .otf (Static OTF Font Support)**: Bổ sung khả năng nạp trực tiếp các bộ font OpenType (.otf) tĩnh từ thẻ nhớ SD bên cạnh định dạng .ttf và .cpfont.
  - **Cơ chế UI Fallback Font thông minh**: Tự động hiển thị ký tự thay thế từ font hệ thống dự phòng khi font hiện tại thiếu ký tự (tránh hiện tượng ô vuông/mất chữ).
  - **Thanh trượt giãn cách ký tự (Character Spacing: -5 đến +5) & Giãn cách từ (Word Spacing: -4 đến +4)**: Tinh chỉnh linh hoạt khoảng cách chữ và khoảng cách từ ngay trong menu cài đặt Reader.
  - **Hỗ trợ CSS nâng cao**: Hiển thị chuẩn xác Drop Caps (chữ cái đầu thụt to), bordered/shaded blocks (khung viền/nền xám trích dẫn), và khối `fieldset`.
  - **Biểu tượng đánh dấu sách đã đọc xong (Finished Book Checkmark)**: Hiển thị icon dấu tích trực quan bên cạnh các cuốn sách đã hoàn thành trong Thư viện (Library) và Quản lý tệp (File Browser).
  - **Tự động đảo chiều nút cạnh theo góc xoay (Orient Side Buttons)**: Tự động đảo chiều nút lật trang cạnh bên và nhãn Up/Down trên X4 Classic theo góc xoay màn hình (90°, 180°, 270°).

- **Nâng cấp Hệ thống Đồng bộ (Sync Server)**:
  - **Đại tu KOReader Sync thành Sync Server hoàn chỉnh**: Hỗ trợ đồng bộ đa chiều tiến độ đọc sách, dữ liệu thống kê đọc (Reading Stats) và ghi chú/trích dẫn (Clippings) với máy chủ CrossPoint Sync / KOReader Server.
  - **Đồng bộ hàng loạt một chạm (Sync Books Batch Sync)**: Bổ sung tùy chọn đồng bộ toàn bộ sách trong thư viện chỉ với một thao tác.
  - **Thời gian đọc trung bình hàng ngày (Daily Reading Time - 7-day average)**: Tự động tính toán và hiển thị thời gian đọc trung bình trong 7 ngày gần nhất trên thẻ thống kê.

### Changed
- Đồng bộ toàn diện với nền tảng **CrossPoint Reader v2.0.0** và **CrossInk v2.0.0-rc**.
- Bảo lưu 100% bản sắc tùy biến của **CrossImple**: Font hệ thống Lexica Ultralegible tiếng Việt chuẩn, Chốt bảo vệ nguồn điện nạp Firmware (Battery Guard < 25%), Bộ nhận diện bìa ngoài (CustomCoverResolver), Bảng xung 4 mức xám GrayTone::Middle cho màn hình SSD1677, và cơ chế an toàn Watchdog 15m / Nút nguồn 10s.

## [v0.16] - 2026-11-03

### Added
- **Nâng cấp Font UI hệ thống sang Lexica Ultralegible**: Tích hợp bộ font Lexica Ultralegible (bản fork mở rộng tiếng Việt của Atkinson Hyperlegible) với đầy đủ 100% ký tự có dấu thanh tổ hợp, dấu 2 tầng và nguyên âm có râu. Phân biệt rõ ràng các cặp ký tự dễ nhầm lẫn (I/l/1, 0/O), tăng khoảng mở chữ để chống hiện tượng loang mực (dot gain) trên màn hình E-ink.
- **Chốt bảo vệ nguồn điện khi nạp Firmware (Battery Guard)**: Tự động kiểm tra mức pin trước khi nạp qua thẻ SD (`SdFirmwareUpdateActivity`) hoặc qua mạng OTA (`OtaUpdateActivity`). Nếu pin < 25% và không cắm sạc USB, hệ thống sẽ chặn nạp và cảnh báo người dùng nhằm ngăn ngừa triệt để nguy cơ sập nguồn gây hard-brick chip flash.
- **Bộ nhận diện bìa ngoài (Custom Cover Resolver)**: Tự động phát hiện và gán ảnh bìa ngoài cho sách TXT và EPUB thiếu bìa gốc từ thư mục cùng cấp (`<TenSach>.jpg/.png/.bmp`) hoặc `/.crosspoint/custom_cover/<TenSach>.*` (tự động chuyển đổi và lưu bộ đệm thumbnail 1-bit nhanh).

### Changed
- Cập nhật định danh kho lưu trữ chính thức sang **[CrossImple](https://github.com/3r1pm4V/CrossImple)**.
- Tối ưu hóa bộ giải quyết bìa dạng zero-heap, duy trì kỷ lục RAM siêu nhẹ **19.8% (64,744 bytes)** trên ESP32-C3 / X3.

## [v1.6.1] - 2026-10-03

### Added

- Assign a physical-button-only Home/Reader shortcut that returns from nested reader menus directly to the open book, and otherwise returns Home.
- Turn reading stats tracking on or off for the whole device or individual EPUB and XTC books, while keeping saved history and Time Left estimates.
- Assign separate short-press and long-press actions to the Left/Up and Right/Down side buttons; existing side-button layouts migrate to matching individual actions.
- Assign a side-button shortcut to flip the reading screen 180°, alongside clockwise and counterclockwise turns.
- TTF font support on ESP32-S3 devices. Whole-point sizes from 8pt to 22pt will be automatically available.
- Library replaces Recent Books with a searchable book list, and adds various book metadata sort options.
- Assign Library to power, long-press, button-chord, Home-button, or Quick Actions shortcuts to open the book list directly.
- Customize the top and bottom reader status bars separately, including item positions and progress bars, in EPUB, TXT, and XTC books. Each bar can be previewed where it appears while reading.
- Assign actions to upward and downward slides along either screen edge on touch devices.
- View a selected book's reading stats from its Library or File Browser action menu.
- Reset a book's reader settings from the in-reader Settings tab.
- View chapter pages and book progress in the X4 Pro frontlight drawer while reading.
- Add a Cover Grid Home theme on devices with PSRAM, showing the current book and six recently opened books.
- Show small EPUB images within the surrounding text line instead of separating them from the paragraph.
- Sort web portal files by name or size, browse folder images from the preview, and control file dialogs with Enter and Escape.
- OPDS catalogs show category book counts and clearer folder names.
- EPUB headings and whole text blocks can use different font sizes with built-in scalable fonts and TTF fonts on ESP32-S3 devices.
- Add a Display toggle to swap Library and File Browser on the Minimal and Dashboard home screens.
- Choose Clock, Date, Battery, or Empty for the left, center, and right of the Display status bar; dates are also available in reader status bars and follow the selected date format.

### Changed

- Set Power short-press and long-press to Sleep, Wake, or Sleep/Wake separately; holding Power can always wake the device. Chord shortcuts and the home button can also now sleep the device.
- Brightness and warmth gestures now respond while you drag, with longer swipes allowing finer one-point adjustments.
- Text drawing resolves clipping and screen rotation once per glyph, reducing work when painting menus and book pages.
- Library reuses its index on return visits and after waking from sleep, and refreshes after file changes instead of scanning the card every time.
- Home reads saved EPUB progress and chapter metadata without opening or indexing the book, and stops saved-item checks after the first file.
- Optional EPUB background work yields immediately when rendering is busy, keeping input polling responsive.
- SD-card fonts share identical character lookup tables across styles, reducing memory use and repeated card reads.
- EPUB reader menus now share five tabs across devices. X3, X4, and X4 Classic gain live font and margin previews, Reading Stats, and in-book transfer options.
- The on-screen keyboard now uses wider outlined keys with clearer spacing on touch and button devices.
- Long status titles shorten faster when they do not fit the screen.
- Leaving an EPUB or TXT reader releases rebuildable font buffers for other screens.
- Menu buttons now follow the device layout: Left/Right switch tabs and Up/Down select rows in reader menus and global settings.
- The KOReader Sync progress choice now shows remote and local progress as clear cards with large percentages, progress bars, and an "Ahead" marker on the further position.
- Saving unchanged reading statistics and session state avoids unnecessary SD card writes.
- Large secure downloads reuse their receive buffer to reduce repeated allocations.
- The web portal uses less firmware space when the pinned esbuild minifier is available.
- Built-in fonts use less firmware space while preserving their supported characters, ligatures, kerning, and rendered appearance.
- SD-card reads keep filesystem metadata cached separately from book and font data to reduce repeated card access.
- Repeated EPUB progress saves avoid rewriting identical positions and Home percentages.
- Restoring a position in a long EPUB chapter reads its page lookup table in small batches.
- Library searches skip reading completion history for books that do not match the search.
- Library scans count the books found so far and can be cancelled with Back or a tap, keeping the previous Library. A card with more books than the Library can hold now says so instead of reporting a generic failure.
- Library keeps book metadata as each EPUB is read, so a cancelled or interrupted scan resumes where it stopped instead of starting over.

### Fixed

- File Transfer choices no longer appear preselected when opened on a touch device.
- EPUB paragraphs now inherit first-line indentation from HTML and body styles while retaining paragraph-level overrides.
- Saved clipping lists now show a scrollbar when more clippings are available below the visible rows.
- EPUB Safe Mode no longer pins inherited fonts and page layout as personal book settings.
- The X4 Pro Home button now steps back through dictionary lookup, chapter selection, and nested settings instead of jumping to Home.
- OPDS downloads now use the first listed author for filename templates when a catalog also lists translators or other contributors.
- Retain the CSS spacing supplied by empty inline spans.
- Improve stability when connecting to Wi-Fi for update checks and KOReader authentication on X4 Pro.
- Crash reports now identify the primary CPU core, show task names when available, preserve both cores' backtraces, and include the firmware ELF hash needed to decode them.
- Release clipping index memory after closing a book or clearing its clippings.
- Keep clipped text, exported excerpts, and chapter titles on complete characters when shortened.
- Keep clipping-selection button hints from covering book text.
- Changing a reader font with incremental indexing now returns after the current reading position is ready, instead of waiting for the whole chapter to be re-indexed.
- Release builds use the pinned PlatformIO core during nested ESP-IDF configuration.
- Adding the sleep moon to the last screen no longer flashes white in night mode.
- Waking the reader skips the intermediate loading icon refresh.
- Screenshot folder names keep complete non-English characters when shortened.
- Longer power-on instructions wrap on the finished update screen.
- Sticky now records periodic heap and PSRAM statistics over its ROM logging path.
- RTL EPUBs use reading-order swipe and tap directions.
- Korean text keeps natural syllable spacing when justified and wraps by word.
- Footnote choices can be selected directly on the reading page, with a list fallback for links without a visible target.
- Changing global font or page layout settings from the pull-down panel on touch devices now updates the open book when it inherits those settings.
- KOReader authentication now rejects unexpectedly large server responses to avoid crashes.
- EPUBs rewritten with alternate XML namespace prefixes now open normally instead of jumping straight to End of Book.
- Carousel Home screen reuses cached cover artwork after reading and prepares other positions only when viewed, while keeping progress, reading time, and menu choices current.
- Sleep entry skips unnecessary pauses. PSRAM devices show independent sleep screens before saving reader progress, and Direct grayscale images skip an unused decode.
- Renaming books in the web portal preserves reading progress, stats, bookmarks, clippings, reader settings, and cached content.
- Side-button Orientation Aware, optional keyboard layouts, and the XTC reader's touchscreen and reading stats settings now show toggle switches instead of Yes/No or On/Off labels.
- In-book setting choices now open with the current value highlighted and visible, including fonts and font sizes.
- Changing the Home theme or UI scale through the frontlight drawer no longer leaves overlapping covers or stale controls.
- Fix filename-based KOReader sync failing at split-chapter boundaries in optimized EPUBs that already contain sync mapping data.
- Quick Resume wakes without a full-screen clearing flash when the saved page can be restored.
- Discard stale SD-card cache contents after a failed read to prevent incorrect reads or later writes.
- Back and Home can cancel an active HTTP book or font upload and remove its incomplete file.
- BMP images with extended headers now use the correct palette colors, and incomplete palettes are rejected.
- Touch gestures remain responsive while File Transfer is serving requests.
- Closing a settings submenu restores its row and scroll position.
- The image viewer redraws correctly after menus and the frontlight panel close.
- Previous-page and chapter shortcuts do nothing when already at the beginning of an EPUB or XTC book.
- Reader shortcuts and the frontlight panel save the current reading position before flows that can restart the device.
- Short upscaled images are cached after decoding instead of being repeatedly decoded on refresh.
- OPDS asks before replacing books, validates completed downloads, checks available space, and preserves the old book if a transfer or replacement fails.
- Holding Power to wake from sleep no longer also opens Quick Actions or runs a reader shortcut.
- Recently opened Library books appear without waiting for a full scan, and books with saved history remain in the recent list.
- USB Drive restarts preserve the frontlight state.
- German date-setting labels are translated.
- EPUB metadata indexing uses bounded scratch memory for books with very large chapter counts.
- OPDS pagination returns to the parent catalog correctly, and rename dialogs keep file extensions outside the initial selection.
- Correct X3 battery capacity calibration when the fuel gauge still uses its factory default or an oversized learned capacity.
- Reopen EPUBs on the last page read after following in-book links, and retain the three most recent Back destinations across closing, sleep, and KOReader sync. Transient footnote previews still return to their immediate reading page.
- On X4 Pro and Sticky, Library indexes up to 32,767 books instead of failing on cards with more than 4,096.
- On X3 and X4, Library also indexes up to 32,767 books. Sorting uses the SD card once a library outgrows a fixed memory buffer, so a large library uses no more memory than a small one.
- Keep EPUB text visible after changing TTF rendering options through the frontlight drawer settings.
- Preserve reading time already accumulated when turning off EPUB or XTC reading stats.
- Editing reading stats dates from the frontlight drawer or the XTC reader menu no longer counts the current session's reading time twice, and closing the drawer keeps this session's page turns and reading pace.
- EPUB text re-lays out after changing TTF rendering options from the frontlight drawer even when leaving with the Home/Reader shortcut.
- Support the second X4 Classic display panel variant.
- The frontlight drawer stays within the screen at large UI scales.
- Nested EPUB paragraphs and blocks keep inherited bold and italic styles.
- Keep saved clock and date status-bar positions when the clock is temporarily unavailable at startup.
- Stay in Settings if there is not enough memory to open TTF Rendering.
- Translate month names in Library date headings and device dates.

### Security

- OPDS and download logs hide URL tokens, fragments, and embedded credentials.

## [v1.6.0] - 2026-09-21

### Added

- EPUBs with stable page numbers can jump directly to a specific stable page from the reader menu.
- Hidden folders can be created using the web file manager now when prefixed with a dot.
- Choose whole numbers, one decimal, or two decimals for the book progress percentage in status bar settings.
- Two-finger Screen Rotation can be turned off in Settings > Controls > Taps & Gestures on multi-touch devices.
- Go to % and Go to Stable Page use a numeric keypad for typing an exact destination, including decimal percentages. Touch devices use the keypad exclusively; button-only devices keep the slider by default and hold Confirm/Select to switch to the keypad.
- Files can be renamed from the File Browser action menu while keeping reading progress, bookmarks, clippings, and recent-book entries linked to the new name.
- Firmware builds can include only selected UI languages to reduce flash usage while preserving English fallback.

### Changed

- PNG, XTC, and image-dithering scratch buffers use fewer heap allocations to reduce fragmentation.
- The shared settings catalog keeps its initial allocation instead of retaining unused vector capacity.
- SPI SD-card transfers are batched through the ESP32 hardware FIFO for faster reads.
- SD-card font prewarming releases temporary lookup buffers before allocating large glyph bitmaps.
- UC8179 grayscale images use a slightly longer waveform for stronger midtone separation.
- EPUB image preparation writes extracted data in chunks and reuses two cached images on PSRAM readers.
- Font menus and the web portal use a persistent catalog that loads one family's details at a time, preventing crashes with larger font collections.
- Web portal pages reuse browser-cached content after checking for firmware updates.
- Rapid queued EPUB page turns defer text anti-aliasing and image loading until the final page, making intermediate turns faster.
- Grayscale sleep screen images use the panel's direct grayscale waveform where supported, which folds the base frame into the grayscale pass instead of refreshing the screen separately first.

### Fixed

- The web EPUB optimizer now accepts books that use standard Adobe or IDPF font obfuscation, while leaving DRM-protected books unchanged.
- Frontlight schedule time pickers now use the compact number keypad from Go To screens.
- X4 Classic's left/right tilt direction labels now match the physical page-turn direction.
- Touch keyboards no longer show button-only hold and navigation hints.
- The web settings page no longer offers the Up + Down shortcut on devices that cannot use it.
- OPDS Wi-Fi selection and search entry stay awake while the user is actively choosing or typing.
- USB Drive exits cleanly when a connected host is unplugged without ejecting first.
- EPUB ordered lists show numbers, respect marker-free styles, and retain their container indentation.
- EPUB chapter layout releases rebuildable font caches first, reducing low-memory failures on X3/X4.
- KOReader Sync uploads retain exact text-node positions, including zero offsets and UTF-8 text.
- Saved clipping highlights now retain Focus Reading's custom-font glyphs instead of showing replacement characters.
- EPUB dictionary lookup can select an individual part of a hyphenated word.
- Short Power-button frontlight and touchscreen shortcuts in EPUB books no longer run the configured long-press action.
- Silent restarts now preserve the frontlight state instead of applying wake or schedule settings.
- The Home button now returns from Status Bars to the previous menu instead of leaving the reader.
- OPDS book downloads can follow secure redirects without sharing catalog credentials with the download host.
- Larger EPUB stylesheets work on PSRAM readers, including rules that hide duplicate images.
- JPEG-heavy EPUBs can use PSRAM for decoding on supported readers, leaving internal memory available for reading.
- Importing CrossPoint settings preserves tap and swipe modes without carrying over a stale reader touchscreen lock.
- Saved clippings no longer highlight unrelated single words at page boundaries when matching text after a layout change.
- Quick Lock sleep now respects the configured short Power-button wake behavior.
- Quick Lock now clears when the device wakes after an automatic sleep timeout.
- EPUB content marked with the HTML hidden attribute no longer appears in the reader.
- EPUB paragraphs without source indentation no longer gain a synthetic first-line indent.
- End-of-book selection remains consistent during concurrent redraws.
- Image dithering reports low-memory failures instead of aborting during buffer allocation.
- The debugging monitor plots CrossInk heap and PSRAM logs separately; ZIP failures identify the affected EPUB entry.
- Many progressive JPEG images that store brightness and color in separate scans now render instead of appearing blank.
- PNG sleep overlays preserve four evenly spaced grayscale levels on supported displays.
- Exiting Calibre Wireless on X4 now returns Home with one clean screen refresh instead of repeated blank flashes.
- Manage Fonts no longer crashes after Wi-Fi connects on ESP32-S3 readers.
- Editing font settings from the top drawer's global settings within a book now applies those changes when no per-book font settings exist.
- Per-book reading stats now write to a backup file first.
- Paragraph-alignment previews remain available on text-heavy pages instead of disappearing when the preview sample is full.
- Quick Actions assignments stay visible in button-combo settings, and X4 Classic can use the Up + Down shortcut.
- Sync Progress from the reader menu opens KOReader setup when credentials have not been configured.
- Button-combo settings no longer offer Sleep because the same combo cannot wake the reader.
- EPUB variation selectors no longer appear as missing-glyph boxes after otherwise supported symbols.
- Cancelling Word Spacing on button readers no longer briefly changes the slider value.
- The File Browser now displays decomposed Hangul and accented filenames copied from macOS correctly.

## [v1.5.1] - 2026-09-10

### Added

- Xteink X4 Pro and X4 Classic support, including device-specific firmware and USB Drive access; X4 Pro also supports direct USB file transfers.
- The built-in EPUB optimizer can keep cover art in color while still resizing it to a reader-safe baseline JPEG.
- Custom BMP boot screens, selected in the File Browser or rotated from `/bootscreen` or `/.bootscreen`; sleep screens can also be selected from any folder.
- Quick Lock, assignable button combinations, and shortcuts for Previous Page and Nearby Position Sync. Quick Actions can also be assigned to Power + Up and X4 Pro Home-button gestures.
- Configurable touch page-turn gestures, pinch-to-resize text, two-finger rotation and swipe actions, and a tap-to-hide reader status bar.
- Selectable keyboard layouts, switchable from the keyboard's language key.
- Clippings from dictionary lookups on touch devices, plus selection of text inside EPUB tables.

### Changed

- Touch EPUB readers use a half-height, five-tab menu. Sticky opens the menu with a swipe up and book details with a swipe down; X4 Pro frontlight controls include reading stats and reader shortcuts.
- Screen margins have separate Top/Bottom and Left/Right controls, adjustable up to 200 pixels.
- Night Mode applies system-wide on ESP32-S3 devices; frontlit readers can disable periodic full-screen refreshes.
- Waking keeps the sleep screen visible until the reader or Home is ready, unless a custom boot screen is enabled.
- Font choices show available point sizes, Download Fonts replaces the font-manager label, and Wi-Fi passwords are visible during entry.
- Reader controls, shortcut pickers, touch targets, and File Browser settings are easier to reach; Book Options is last in the button reader menu.
- EPUB indexing, image decoding, fonts, and reading-state updates use fewer resources; the web optimizer prefers natural boundaries when splitting chapters.

### Removed

- The undocumented X4 Pro power-button double-click frontlight toggle.
- Built-in reader-font emoticons and hand gestures; SD-card fonts retain emoji fallback support.

### Fixed

- Clipping highlights stay aligned after font changes, retain multi-paragraph text, and remain readable in Dark Mode. Selection stays on its final page, and browsing saved clippings responds reliably.
- Dictionary lookup respects landscape controls and selected fonts, handles repeated lookups more reliably, and returns to the reader cleanly when dismissed.
- EPUB tables retain column widths and wrap long labels; mixed-direction text, Arabic/Persian shaping, ruby annotations, and footnote styling render correctly.
- EPUB contents links, split-chapter navigation, footnote resumes, and end-of-book exits preserve the intended reading position.
- Large EPUBs, image pages, and SD-font preparation recover more safely from limited memory and SD read errors.
- XTC/XTCH page turns no longer overlap, tables of contents show all entries, and covers retain their grayscale detail. TXT font-size controls and Home progress work reliably.
- Quick Resume, custom sleep images, transparent overlays, and X3/X4 wake refreshes avoid blank screens, grid artifacts, and lingering images.
- Long-press shortcuts no longer trigger an extra action on release; Quick Actions, Quick Lock, and Dark Mode shortcuts respond consistently.
- Touch scrolling, page gestures, font-download cancellation, and reader settings behave reliably across orientations and UI scales.
- KOReader Sync preserves orientation and settings, handles missing remote positions, and avoids repeated screen flashes during network transitions.
- Nearby sync, OPDS search, file listings, and image actions handle input and errors more reliably; Calibre Wireless shows the full IP address.
- S3 sleep, charger detection, and power-button wake behavior are more reliable. USB Drive recovers from storage failures, USB transfers avoid watchdog errors, and updates reject firmware for a different board.
- Book-specific settings stay separate from global defaults, and Recent Books and KOReader credentials survive network restarts.

## [v1.5.0] - 2026-08-08

### Added

- X4 Pro readers can lock the Home button while reading, with a Power-button shortcut to toggle it.
- End-of-book suggestions can now be opened directly by tapping their rows on touch devices.
- Quick Actions lets readers assign up to five favorite reader commands to one Power, Back, or Menu shortcut.

### Fixed

- EPUB tables now lay out a row at a time in both Incremental and Full Section indexing, keeping regular tables readable without whole-table buffering.
- Touch support for Seeed Studio Sticky
- Nearby File Transfer can send EPUB, TXT, XTC, XTCH, PNG, and BMP files directly between two CrossInk devices without a Wi-Fi network.
- Recent Books and image-file long-press actions can send files directly to a nearby CrossInk device.
- Dictionary lookup and lookup history
- EPUB books can use a dedicated SD-card dictionary font while keeping a different reader font.
- EPUB books can set a dedicated dictionary font size independently of the reader font size.
- Dictionary font and size defaults can be set globally from Settings > Reader > Font Options, with per-book choices still taking precedence.
- Reusable dictionary SD-font builder with IPA coverage and per-family ZIP packaging
- RTC-enabled devices can now choose the date format and numeric separator shown in headers from Settings > System > Device.
- The web EPUB optimizer now splits oversized chapters into memory-friendlier sections before sending them to the reader.
- Reader indexing can now use `Incremental` or `Full Section` mode globally or per book; changing modes keeps the current chapter readable and applies when the next chapter needs indexing.
- Look Up Word can now be assigned to short- and long-press Power button shortcuts.
- EPUB readers can now choose from five word-spacing levels, from normal through extra-wide.
- EPUB inline-image pages on X3 now use the grayscale-aware display base before the image grayscale overlay, reducing the moment where images appear too dark before settling.
- EPUB publisher small-caps styling now renders ASCII lowercase text as smaller capital letters without needing extra font files.
- When incremental EPUB indexing runs out of memory at the first unindexed page, the reader now silently restarts once and resumes the book with a fresh heap.

### Changed

- PSRAM-equipped readers now keep EPUB grayscale and image-cache working buffers in external memory, preserving more internal RAM for layout and reducing repeated SD reads on image pages.
- Reader font sizes now persist as actual point sizes, keeping the closest matching size when font families or installed files change.
- SD-card fonts now include the built-in reader fallback stack for common symbols, emoji, and selected CJK glyphs while retaining Noto Sans fallback coverage.
- Downloadable SD-card fonts are now rendered with the same darker anti-aliasing as the built-in reading fonts.
- Full-section EPUB indexing now prepares one-page chapters and direct jumps to a chapter's last page, while avoiding repeated checks after the next chapter is ready.
- EPUB grayscale rendering now reuses its 8 KB strip buffer across stable pages, reducing repeated heap allocation and release during long reading sessions.
- Reading progress is now saved in batches during ordinary page turns, immediately after layout changes, and when leaving a book, reducing repeated SD-card writes without carrying stale pagination into the next session.
- SD-card font discovery now waits until a custom font is selected or font settings are opened, reducing SD-card work during normal startup with built-in fonts.
- EPUB page turns using SD-card fonts now prepare the next page's glyphs while the reader is idle.
- Dictionary lookups now reuse open index files for stem matching, reducing repeated SD-card work after a miss.
- The web file manager now batches directory listings into fewer network packets, improving large-folder response time.
- Firmware releases now identify the supported device type: X3/X4 or Seeed Sticky.
- Image-heavy EPUB chapters now index by reading image headers first and extract each full image only when its page is shown.
- EPUB books with repeated byte-identical stylesheets now parse each unique stylesheet only once when building caches.
- SD-card fonts now reuse their page-sized glyph buffers, reducing heap fragmentation during long reading sessions.
- Firmware builds now prioritize usable heap over oversized system timer stacks and maximum WiFi throughput, leaving more memory for reading and network operations.
- Downloaded-font size range options now show their actual point-size ranges instead of firmware build names.
- KOReader Sync and authentication, OTA updates, and OPDS browsing now restart into a lightweight network mode that leaves reader and Home data unloaded, providing more contiguous memory for WiFi and secure connections.
- The web file manager can now delete non-empty folders recursively and, when hidden files are shown, remove hidden or system-managed SD card items after confirmation.
- SD-font, OPDS catalogs, and other unneeded settings now stay out of memory while reading unless their settings are open.
- EPUB books can now keep more saved clippings without loading every clipping's text into memory while reading.

### Removed

- The font download manager no longer offers a Download All action; fonts can still be downloaded individually or updated together.

### Fixed

- Book menu tab navigation, popup scrolling, customized Reading Stats hints, and short button presses after low-power mode now work reliably.
- Sleep screens now honor the current orientation, avoid X4 transition flashes, fall back to a valid wallpaper when needed, and handle low-memory image decoding without rebooting.
- Choosing Set Cover uses the selected image in place, and Home no longer repeatedly generates missing EPUB covers.
- Finished-book suggestions are now collected before an EPUB is moved to `/Read`.
- Manage Fonts now opens and scans large catalogs more safely on X3/X4, reports low-memory failures instead of restarting, and returns to Font Options when cancelled.
- Network screens refresh cleanly on X4; long errors wrap correctly; saved Wi-Fi networks and KOReader connections recover more reliably after restart or a missing address.
- Translated Wi-Fi and clock labels no longer truncate text or time values, and clock sync no longer risks a reboot while saving settings on memory-constrained X3/X4 devices.
- KOReader Sync no longer crashes during time setup, re-triggers while connecting, or loses precise EPUB positions; CrossPoint-only data stays on the official CrossPoint Sync server.
- Firmware updates reject images for the wrong chip family, and saved Wi-Fi settings safely handle concurrent access and corrupted values.
- EPUB opening, reflow, and background indexing now handle fragmented memory more safely, retry recoverable work, remain responsive to input and setting changes, and show useful errors instead of rebooting or silently returning Home.
- Low-memory EPUB grayscale and sleep rendering now fall back safely without leaving stale display content.
- Full-section indexing preserves more memory for large chapters and cancels speculative work on page turns, keeping the reader responsive.
- SD-card font and clipping work now release temporary data at the right time, preserving memory for reflow, dictionary use, covers, and thumbnails on X3/X4.
- EPUBs with book-specific built-in fonts no longer load an unnecessary global SD-card font, and custom fonts retain ligatures.
- EPUB styling choices apply before style caches load; CSS-heavy books use less temporary memory; and disabling Embedded Style consistently skips unused stylesheet work.
- EPUB layout now keeps CJK ruby and spaces, Russian paragraph continuations, Focus Reading, underline/strikethrough runs, and right-to-left text correct.
- EPUBs with flowing `<br>` elements, image-led or decorative chapter headings, unsupported images, and dense final pages now lay out without excess gaps, clipping, dropped images, or misleading low-memory warnings.
- EPUB footnote and cross-reference previews now show complete notes, including targets in the middle of a paragraph.
- Saved EPUB positions, clipping highlights, and selections now stay accurate after font, orientation, or indexing changes; selections also remain readable in dark mode and on memory-tight pages.
- Dictionary misses can switch dictionaries without leaving the reader, and dictionary read failures now report an error instead of a false “not found.”
- Reader popups, KOReader Wi-Fi labels, Lyra battery headers, and the sleep message now remain correctly oriented and positioned.
- Manual refreshes preserve EPUB and TXT text anti-aliasing; XTC and XTCH status bars show the configured time-left estimate.
- Watchdog panics with captured diagnostics open crash reporting, while reset-only events return normally; power-button wake timing no longer depends on SD-card startup.
- The web file manager and uploads now handle simulator/device ports and stalled connections safely; unsupported settings stay hidden, and the optimizer removes empty chapter stubs without breaking table-of-contents links.

## [v1.4.0.1] - 2026-07-28

### Added

- Updates to support Xteink device detection so the correct display panel driver is used.

## [v1.4.0] - 2026-07-10

### Added

- Dashboard UI theme for the Home screen, showing the current book cover and reading stats.
- Nearby Position Sync for sending or applying the current EPUB position between two CrossInk devices over ESP-NOW.
- Web EPUB optimizer support for CrossInk location metadata, so optimized EPUBs can keep better progress and stable page numbers.
- Reading Stats support for XTC and XTCH books, including reader menus, Home and sleep screen stats, mark finished, delete stats, and preserving stats when clearing book caches.
- Web file manager image previews, so PNG, JPEG, BMP, GIF, and WebP files can be viewed inline before downloading.

### Changed

- Large EPUBs, SD-card font-heavy books, and cover thumbnails now open, index, and generate more reliably under low-memory conditions.
- Home and sleep screens now load more cover and thumbnail data only when needed, reducing reader startup work and reusing cached cover data where possible.
- Built-in reader font choices have been reduced to Lexend Deca and Bitter, reducing firmware size while keeping fallback glyph coverage.

### Removed

- Teensy firmware builds are no longer produced for releases or release candidates.

### Fixed

- EPUB render-mode and Safe Mode toast messages now clear reliably, even when the reader is low on memory.
- EPUB Reading Stats no longer drops unsaved page-turn counts after viewing the stats screen mid-session.
- KOSync is more reliable with many SD-card fonts installed, reducing low-memory failures during secure sync requests and uploads.
- Web file manager actions now handle filenames with special characters safely and reject unsafe rename characters before saving.
- Auto Turn interval settings and related action prompts opened from long-press shortcuts now stay open after releasing the shortcut button.
- EPUB footnote previews no longer show clipped status-bar labels or misleading reader progress indicators, and clipping selection now works from footnote previews.
- Font selection no longer reopens the font preview after choosing a font.
- EPUB chapters with stale publisher style data now rebuild it instead of opening without the book's styling.
- Large SD-card font EPUBs no longer overlap characters after font or line-spacing changes, and clipping selection can fall back to a built-in UI font when needed.
- EPUB cover and thumbnail generation is more reliable with custom SD-card fonts selected and optimized books under low-memory conditions.
- Web EPUB optimizer now preserves more PNG and SVG artwork on-device, including transparent PNGs, dividers, and images in malformed or XML-declared chapters.
- Unsupported SVG images in EPUB chapters are now skipped silently instead of triggering low-memory image warnings.
- Nearby Position Sync now silently restarts back into the reader after using ESP-NOW, matching other WiFi sync flows and reducing post-sync memory fragmentation.
- EPUB page cache loading now uses fewer small heap allocations, reducing fragmentation-related reader failures.
- EPUB grayscale page turns on X3 now use the grayscale-aware display base, reducing the moment where new text appears too dark before the anti-aliased overlay finishes.
- EPUB chapters with many inline anchors, footnote links, malformed XHTML, large publisher styles, or SD-card fonts are less likely to fail or get stuck on the indexing screen.
- EPUB opening and image rendering now recover from more low-memory conditions instead of rebooting, including landscape image pages and books that need lighter render modes.
- EPUB clipping selection now follows right-to-left line order when selecting Hebrew and other RTL text.
- Lyra Carousel no longer shows a blank carousel after returning from WiFi-related File Transfer screens and moving between the menu row and book row.
- Generated SD-card font packages now include the same core glyph coverage as built-in reader fonts.
- Manage Fonts no longer crashes while loading or reloading large SD-card font lists.
- Minimal Home no longer swaps to another recent book when returning from Settings when Back button is mapped to the first button.
- Cancelling a font download now stops on the first Cancel button press instead of needing several presses.
- The `Inverted` sleep cover filter now keeps book covers unchanged on Minimal and Dashboard sleep screens while switching the background to white.
- Rare EPUB open or thumbnail crashes during ZIP decompression are fixed.

## [v1.3.4] - 2026-06-24

### Added

- File Browser now indexes large SD-card folders so directories with many books can be browsed without loading every filename into memory at once.
- EPUB text clipping with saved highlights, clipping lists, and Kindle-style `/My Clippings.txt` export.
- `Create Clipping` is now available as a reader shortcut for short/long Power, long-press Menu, and long-press Back actions.
- Per-book EPUB options for font, layout, styling, reading aids, and render modes, including `CrossInk Default`, `Balanced`, and `Light` modes for difficult books.
- Arena allocator (`lib/Memory/Arena.h`) for burst-then-discard allocation patterns - reduces heap fragmentation during EPUB parsing and page layout over long reading sessions.
- Optimized EPUBs now store location metadata at `META-INF/x-locations.json`.
- X3 SD-card writes now use the RTC for file timestamps when the clock is available.

### Changed

- The EPUB reader menu now splits the growing menu into 3 screens, labels per-book settings as `Book Options`, and avoids showing duplicate `Orientation` controls.
- The `Inverted` sleep cover filter now flips Minimal and Reading Stats sleep screens to black text on a white background.

### Fixed

- Quick Resume no longer shows a blank page after EPUB next-chapter indexing.
- Calibre Wireless transfer status no longer stacks the last received-file message on top of the upload percentage.
- X3 Tilt Direction now labels left/right choices as `Left-Right` and `Right-Left`, with existing left/right preferences migrated to keep the same physical tilt behavior.
- EPUB layout now honors publisher page-break CSS, avoids stretching justified spaces before closing punctuation, and keeps large CSS rule sets in a smaller disk-backed lookup cache.
- EPUB first-open conversion now uses more compact OPF manifest lookups and streams cover-wrapper parsing to avoid large temporary heap buffers on books with huge manifests.
- EPUB chapters that run out of memory now retry with `Balanced`, `Light`, and final `Safe Mode` rendering before showing an error, apply the same fallbacks during next-chapter pre-indexing, and let book action menus reset a book's reader settings if Safe Mode still cannot open it.
- EPUB reader font-size changes now restore the current chapter position by content instead of jumping far backward after re-indexing.
- Reading Stats now use the reader's last live book time-left estimate instead of showing a separate fallback estimate.
- Per-book reading stats now migrate compatible legacy `stats.bin` files into the `stats_v5.bin` flow instead of resetting when only the old filename exists.
- Lyra Carousel Home menu rendering now avoids extra label allocations that could crash builds under low memory.
- Lyra Carousel Home cover refresh no longer risks a reboot when memory is tight after returning to or selecting a recent book.
- EPUB image-heavy chapters no longer risk a reboot while saving their reading cache under low memory.
- TXT readers now stay open when pressing a page-turn button at the end of the file.
- Long-press reader shortcuts that open another screen no longer close or confirm it again when releasing the shortcut button.
- RoundedRaff's header battery icon and percentage now sit lower to avoid clipping at the top edge.
- Lyra Carousel now keeps the Home header current when rendering the menu or restoring cached carousel frames, preventing stale battery and clock values while navigating between books.
- Web file manager multi-delete now handles larger selections without failing after a small batch.
- Portuguese EPUBs now use Portuguese hyphenation rules instead of leaving long words unhyphenated when Hyphenation is enabled.
- Progressive JPEG EPUB covers now render more smoothly in generated cover and thumbnail BMP assets.
- EPUB section layout now flushes long text runs earlier when Focus Reading or Guide Dots are enabled, reducing low-memory failures on difficult books.
- Footnotes in EPUBs with very large shared notes sections no longer cause long stalls when opened.
- Firmware updates now follow GitHub asset redirects before streaming the install.
- Tiled grayscale rendering now serializes display transfers on the shared SPI bus to avoid display glitches during SD activity.

## [v1.3.3] - 2026-06-13

### Added

- `File Browser Display` in `Settings > System > Files & Cache` for choosing one-line or two-line file browser rows across all themes, while preserving Minimal users' existing two-line display on upgrade.
- `Hide File Extension` in `Settings > System > Files & Cache` for expanding file-browser filenames by hiding the right-side extension label.
- Device Name in Settings > System > Device for customizing the KOReader Sync and Nearby Stats Sync device label.
- Additional shortcut options and new ability to add custom shortcuts for Long-press Back Action.
- Delete Reading Stats actions in the EPUB reader and book action menus for clearing one book's stats without deleting its cache.

### Changed

- CrossInk settings now save to `/.crosspoint/crossink-settings.json`, with a one-time fallback migration from `/.crosspoint/settings.json`, so switching between firmware builds is less likely to reset preferences.
- The X3 clock visibility setting is now phrased as `Hide Clock`, with existing `Show Clock` preferences migrated to the matching hide behavior.

### Fixed

- RoundedRaff's date shown in settings now sits lower on X3 devices instead of overlapping the battery.
- Clear Bookmark List now asks for confirmation before deleting a book's bookmarks.
- Clear Reading Cache now preserves per-book reading stats while continuing to leave all-time reading stats untouched.
- Moving finished EPUBs to `/Read` now consistently preserves reading progress, per-book stats, bookmarks, and resume state.
- Book settings option lists now return to the submenu they were opened from when pressing Back.
- Lyra Carousel now refreshes its cached Home icon row after OPDS, Reading Stats, or Bookmarks icons appear or disappear.
- KOReader Sync failure screens now wrap long error messages and shut down WiFi cleanly before returning to the book.
- Sleep Screen > Cover now generates the current book cover on demand instead of falling back to the dark sleep screen when the setting is changed after opening a book.
- File Browser now previews PNG images instead of trying to open them as EPUBs, and hides common macOS and Windows metadata files.
- File Browser now refreshes immediately after falling back to the root folder from a stale saved path.
- File Browser now stops loading oversized folders before low memory can crash the device and shows a memory error instead.
- TXT reader long-press Power page turns now work when Long Power Button is set to Page Turn.
- SD-card font read failures no longer risk a reboot while cleaning up the failed file read.
- Page Overlay sleep screens no longer force EPUB chapters to re-index after waking.
- Page Overlay sleep screens now use the current screen as the overlay background outside the reader instead of trying to rebuild a stale book page.

## [v1.3.2] - 2026-06-10

### Added

- Current date in the top-right Settings header on X3 devices.
- Dark Reader Mode for EPUB and TXT reading screens, plus shortcut actions for the power button and front-button long press.
- File Browser long-press folder action for choosing a custom sleep-image folder instead of only `/.sleep` or `/sleep`.
- Expanded X3 Reading Stats, including streaks, time charts, editable dates, all-time backups, reset controls, an idle-time threshold, and the `Minimal Stats` sleep screen.
- `Reset Reading Pace` in the EPUB reader menu when Time Left is enabled, for clearing only the time-left pace estimate while keeping book reading stats.

### Changed

- Display, Reader, and Controls settings now open list menus instead of cycling through options one by one.
- The X3 clock visibility setting is now phrased as `Hide Clock`, with existing `Show Clock` preferences migrated to the matching hide behavior.
- Reading time and time-left pace tracking now ignore page intervals longer than the configured idle-time threshold.
- Web portal pages now use shared templates, stylesheet, and logo assets, reducing on-device page size and improving browser caching.
- Already-cached EPUBs now open directly to the first page without an extra book-loading popup refresh.
- Reader font-size choices now show point sizes like `10 pt` instead of names like `Tiny`.

### Fixed

- Inverted reader menus now honor orientation-aware side-button navigation.
- EPUB book time-left estimates now wait for more session pace samples and use a progress-based floor after pace data exists, reducing swings from unusually short or long pages.
- Deleting an EPUB book cache now preserves that book's reading stats and pace data.
- X3 clock settings now have clearer UTC offset editing, and `Sync Date/Time` can use saved WiFi networks automatically.
- Home, Lyra Carousel, WiFi setup, and SD-card font flows now release memory more aggressively to avoid freezes or crashes on constrained builds.
- Vietnamese settings labels no longer show replacement diamonds after generated translation offsets shifted.
- KOReader Sync now lands correctly at chapter starts and shows more specific connection guidance.
- EPUB bookmarks saved under the old unstable path hash now show up again, including for books moved to `/Read`.
- SD-card font downloads now use versioned direct S3-hosted HTTP endpoints with CRC validation, avoiding GitHub release redirects and ESP32-C3 TLS stalls when loading the font catalog.
- EPUB text blocks now keep the book's alignment style when an inline image appears before the text.

## [v1.3.1] - 2026-05-28

### Added

- EPUB reading-position improvements, including bookmark anchors, bookmark preview snippets, and optional chapter/book time-left estimates.
- Nearby Reading Stats sync with separate totals for this device and all synced CrossInk readers.
- Per-server OPDS filename settings so downloaded books can use either Author - Title or Title - Author.
- EPUB render heap diagnostics that include the largest allocatable block, not just total free heap.

### Changed

- Moved the X3 reader clock into a new top-centered status bar and moved clock settings to Settings > System > Device.
- Reworked Display, Reader, Controls, in-reader options, and larger System settings groups so related options open as submenus.
- Improved OPDS and font download responsiveness by reducing progress-update overhead and temporarily disabling WiFi power saving during transfers.
- Book selection now shows a loading popup before EPUB indexing or cache loading begins.
- Delayed the automatic finished-book prompt until the reader leaves the chapter where they reach 99%.

### Fixed

- WiFi settings screen now keeps the displayed MAC address consistent with the router-visible WiFi address.
- Reader UI issues with inverted menu button hints, Lyra Carousel popups, and Auto Page Turn interval persistence.
- Web uploads and KOReader Sync progress saves now preserve progress, stats, settings, and valid resume data for refreshed book files.
- OPDS low-memory handling now shows a specific parser-buffer memory message and releases SD-card fonts before catalog loading.
- EPUB cache, CSS, table, SD-card font, and allocation failure paths now recover, retry, or stop cleanly under low memory instead of opening unstyled pages, failing unnecessarily, or risking a reboot.
- EPUB text with invisible word-joiner characters no longer shows replacement diamonds for missing font glyphs.
- Clarified the low-memory EPUB image warning so it says some or all images may be missing.

## [v1.3.0] - 2026-05-21

### Added

- Back/Cancel support while downloading books from OPDS catalogs.
- Recent Books long-press menu in both List and Grid views with delete, cache delete, completion, and remove-from-recents actions.
- Minimal sleep screen option that shows the current book cover and reading progress on a dark background.
- More detailed WiFi connection debug logs for scans, selected networks, status changes, disconnect reasons, and timeouts.
- 9pt `Itty Bitty` reader font size, plus build flags for omitting Itty Bitty and Large reader font assets in size-constrained firmware variants.
- In-reader confirmation message when a shortcut turns tilt-to-turn on or off.

### Fixed

- WiFi and OPDS connection-flow edge cases: manual Settings connections now show the connected status before continuing, copied or corrupted saved-password files are rejected before use, OPDS retries show loading before requests, and large OPDS feeds fail safely under low memory instead of rebooting.
- Reader and Home UI polish issues, including landscape status-bar settings, missing Vietnamese labels, File Browser and Lyra Carousel icon alignment, cover thumbnail artifacts, and duplicate Home progress/stat loading.
- EPUB cache and low-memory handling now use stable cache folder keys, migrate older cache folders where possible, rebuild stale section caches, lay out very long text blocks earlier, stream table fallback content when heap is tight, and clarify the warning text.
- Sleep-entry, network, and SD-card font download reliability improvements: cached sleep-screen assets are reused, OPDS pages idle normally after load, the X3 tilt sensor sleeps outside the reader, WiFi power saving is disabled during transfers, WebDAV stack usage is lower, longer stalls are tolerated, interrupted font files are retried, and active reader fonts are freed when needed.
- Remaining reader service edge cases, including an XTC chapter selector crash on memory-constrained builds, SD-card font size selection, SD-card font-size shortcuts skipping manually installed sizes, and KOReader Sync login compatibility with self-hosted servers that return valid JSON on success.

### Changed

- Modified upstream "page-as-sleep" behavior into a new `Sleep Screen > Quick Resume` option, which also keeps `Quick Resume on Timeout` on, and renamed the timeout-only toggle.
- Improved reader and browser menu behavior by moving the Footnotes shortcut above Select Chapter, wrapping long book titles in action menus, and reducing progress-screen repaint work during OPDS and SD font downloads.

## [v1.2.11.1] - 2026-05-15

### Changed

- Removed Medium font size from `xlarge` build to get it below the size limit

### Fixed

- Lyra Carousel is now included by activating the build flag `DCROSSINK_ENABLE_LYRA_CAROUSEL=1`

---

## [v1.2.11] - 2026-05-14

### Added

- New personal theme: "Minimal"
- Custom sleep timer picker so `Time to Sleep` can be set from 1 to 30 minutes instead of cycling fixed presets.
- In-reader Controls shortcut for customizing buttons without leaving the book.
- Bookmark cleanup shortcuts: hold Select on a bookmark to delete it, or hold Open on a book in Bookmarks to clear that book's bookmark list.
- Confirmation message after deleting a book's cache from the reader or File Browser.
- File Browser long-press action for deleting an EPUB or XTC book's cache.
- Downloaded-font size range setting so SD-card fonts can use compact, default, or large point-size sets.
- File Browser long-press action for marking EPUB books as finished or unfinished.

### Changed

- Hardened deep sleep entry by shutting WiFi down before waiting for the power button to be released.
- Raised the web file-transfer filename limit from 100 to 150 bytes so longer uploaded filenames are preserved.
- Made the in-reader Reader Options menu include the same Reader settings and actions as Settings > Reader.
- Split SD-card font descriptions and supported languages into separate lines in the font download screen.

### Fixed

- Inline EPUB images no longer disappear in landscape when their bottom edge slightly overlaps the screen margin.
- Reduced unnecessary low-memory image suppression for JPEG-heavy EPUB chapters and added CSS heap diagnostics during chapter rebuilds.
- Allowed wider inline JPEG images in EPUBs to render when they still fit the total pixel and heap safety limits.
- SD-card font picker no longer reopens immediately after selecting a font from Settings > Reader > Font Family.
- In-reader font-size changes now work for SD-card fonts.
- In-reader SD-card font changes now rebuild the current EPUB page layout consistently.

## [v1.2.10] - 2026-05-11

### Added

- `Recent Books View` setting so the dedicated Recent Books screen can switch between the classic list and a 3x3 cover grid.
- More flexible reader controls, including orientation-aware front/side button settings, nav-only or all-button front inversion, tilt page turn shortcuts, and side-button long-press rotation actions.
- Per-session auto page turn interval picker with values from 5 to 120 seconds.
- File Browser Home/Back long-press action for toggling hidden files and folders.
- EPUB rendering and diagnostics improvements, including visible `<hr>` separators and heap logs around section rebuilds, image extraction, page serialization, and sleep-cache rebuilds.
- Reader font coverage for block redactions, black-square ornaments, Greek category letters, and turned-comma punctuation (PR #104).
- Simulator tools for testing sleep/wake behavior and smoke-testing common screens and EPUB reader menus.

### Changed

- Reduced Controls settings section spacing so the grouped controls fit better on X3 screens.
- Made front reader long-press actions trigger when the hold delay is reached while normal page turns still trigger on release.
- Used the fast EPUB spine/TOC indexing path for books with 300+ spine entries so heavily split books build `book.bin` faster on first open.
- Allowed the web file manager and WebDAV to browse dot-prefixed hidden files when hidden files are enabled, matching the device file browser.

### Fixed

- Reader button and shortcut behavior, including X3 power-button wake filtering, folder delete long-press timing, and WiFi scan/connect screens that could not be exited while work was in progress.
- RoundedRaff home-menu, keyboard, and button-hint rendering issues so Settings remains reachable and compact labels no longer overlap or disappear.
- Font and glyph handling now reduces persistent SD-card font advance-cache memory, releases optional font caches before image extraction only when heap is tight, and shows a visible replacement symbol when compact UI fonts lack `U+FFFD`.
- KOReader Sync authentication diagnostics and an in-reader sync crash, including clearer handling when a server or proxy returns non-JSON content.
- EPUB text rendering for redactions, whitespace-only XHTML text nodes, simple black CSS span backgrounds, list bullets in `<li><p>...</p></li>` items, and very long base64-like text runs.
- EPUB image, thumbnail, and section-rebuild stability so image-heavy chapters use less temporary memory, scale images more reliably, avoid stale dimensions, and suppress optional image work earlier under heap pressure.
- EPUB low-memory and cache safety now skips optional next-chapter indexing and sleep-page cache rebuilds when heap is tight, fails safely with a malformed-book warning and Home exit path, rebuilds incompatible fork-written caches, and handles low-memory CSS parsing, truncated SD writes, invalid serialized strings, and failed temp-cache promotion.
- Home no longer crashes after clearing reading cache when the source EPUB cache is missing.
- Reader prewarm behavior now skips image decoding, keeps mixed-style font glyphs cached together, and avoids section rebuilds for render-quality-only option changes.
- Concurrent render/storage crashes are avoided by serializing `GfxRenderer` scratch-buffer access, shared SPI bus access, and failed SPI lock cleanup.
- Recent Books, EPUB/XTC thumbnail caches, deleted-folder metadata, and XTC cover scaling now keep cached book data in sync and grid covers fill their slots correctly.
- Simulator build configuration now lets SDL2 and simulator-provided network/OTA shims compile cleanly.

---

## [v1.2.9.1] - 2026-05-03

### Changed

- Cleaned up EPUB table rendering by removing synthetic row/cell labels and defaulting table cells to readable left alignment
- Allow simple EPUB tables with full-width note rows so a single `colspan` cell spanning the whole table no longer forces the entire table back to paragraph fallback

### Fixed

- Power-button shortcut conflicts outside the reader so reader-only actions fall back to `Confirm` while Sleep, Refresh, Screenshot, Sync Progress, and File Transfer remain real power actions.
- Potential crash when using `Go to %` in EPUBs.
- Potential crash when entering sleep with Page Overlay enabled if the cached EPUB page data is invalid.
