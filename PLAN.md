# CrossImple — Architecture & Coordination Plan (`PLAN.md`)

Tài liệu điều phối công việc cho các CLI Agent (**OpenCode**, **Codex**, **Antigravity**) trên firmware **CrossImple** (ESP32-C3 / ESP32-S3).
Quy tắc phối hợp và ràng buộc phần cứng/firmware tuân thủ [AGENTS.md](./AGENTS.md) và [SCOPE.md](./SCOPE.md).

---

## 1. Tổng quan kiến trúc

### Luồng dữ liệu & ranh giới runtime

```mermaid
flowchart LR
  Boot["src/main.cpp<br/>SETTINGS / APP_STATE"] --> AM["ActivityManager<br/>(Main Loop + Render Task)"]
  AM --> Home["Home / FileBrowser<br/>(src/activities/home/)"]
  AM --> Reader["Epub / Txt / Xtc Readers<br/>(src/activities/reader/)"]
  AM --> Net["Wi-Fi / Web / USB Drive<br/>(src/activities/network/)"]
  Reader --> Drawer["EpubReaderDrawerActivity<br/>& EpubReaderMenuModel.h"]
  Reader --> EpubLib["lib/Epub, lib/Txt, lib/Xtc<br/>(Parsing & Cache)"]
  Home -->|"#if FREEINK_DEVICE_METALIO_EINK4"| AudioUI["src/audio/AudioPlayerActivity<br/>& MetalioTtsActivity"]
  Drawer -->|"#if FREEINK_DEVICE_METALIO_EINK4"| AudioSvc["MetalioAudioPlayer<br/>& MetalioTtsService"]
  AudioUI --> AudioSvc
  AudioSvc -->|"Sonic + VTTS"| MetalioHal["freeink-sdk MetalioAudio<br/>(1-slot I2S + Amp + UART BT)"]
  AM --> HAL["lib/hal/ & FreeInkUI<br/>(freeink-sdk/)"]
```

### Cấu trúc thư mục & module chính

| Khu vực | Đường dẫn chính | Vai trò |
| --- | --- | --- |
| **App Entry & State** | `src/main.cpp`, `src/CrossPointSettings.{h,cpp}`, `src/CrossPointState.{h,cpp}` | Khởi tạo phần cứng, vòng lặp chính, deep sleep, cấu hình `SETTINGS` (`textAntiAliasing=0`, `fastPageTurn=1`). |
| **Activities & UI** | `src/activities/{boot_sleep,home,reader,settings,network,util}/`, `src/components/` | Các màn hình theo stack `ActivityManager`; UI dùng `UITheme` và chuỗi dịch `tr(STR_*)`. |
| **Content Engines** | `lib/Epub/`, `lib/Txt/`, `lib/Xtc/`, `lib/I18n/`, `lib/hal/` | Đọc/dàn trang sách, i18n (`scripts/gen_i18n.py`), lớp HAL cô lập phần cứng. |
| **Metalio-4 Audio (Isolated)** | `src/audio/`, `src/activities/settings/MetalioBtAudioActivity.{h,cpp}`, `lib/vtts/`, `lib/sonic/` | Chỉ biên dịch trên `metalio-eink4*` (`#if FREEINK_DEVICE_METALIO_EINK4`). Chia sẻ 1 slot `MetalioAudio` (I2S + Amp + UART BT Mode 1/2), local-file-only. |
| **Hardware SDK** | `freeink-sdk/` (submodule) | Driver hiển thị (`FreeInkDisplay`), `BoardConfig`, `MetalioAudio`, `AudioManager`, `Microphone`, `BatteryMonitor`. |
| **Build & Tests** | `platformio.ini`, `test/`, `scripts/` | Ma trận build (`default`, `sticky`, `x4-pro`, `metalio-eink4`, `simulator`), host tests và sinh asset/i18n. |

---

## 2. Danh sách Task theo giai đoạn

> **Lưu ý:** Chỉ nhận task ở trạng thái `[ ]`. Khi bắt đầu, đổi sang `[/] (<Tên CLI>)` và không sửa file thuộc phạm vi task đang được CLI khác giữ.

### Phase 1: Kiểm tra chéo & Static Analysis (Non-Metalio + Simulator)

- [ ] **X4 Classic — Kiểm tra wake từ ảnh ngủ grayscale**
  - Giữ ảnh ngủ trên màn cho tới khi trang đọc hoặc Home sẵn sàng. Tiêu chí trên máy thật là không có lần nháy đen riêng trước màn đích.
  - So sánh Quick Resume, ảnh ngủ đen trắng, ảnh ngủ grayscale và Book Collage. Kiểm tra bóng ảnh ở lần vẽ đầu và thời gian từ lúc nhấn nguồn tới khi thấy màn đích.

- [x] (Codex) **Sửa lỗi review mở sách và màn hình ngủ Book Collage**
  - Đã sửa `ReaderActivity.{cpp,h}`, `SleepActivity.cpp`, `SleepCollage.{cpp,h}` và `CHANGELOG.md`. Build `x4-classic` và `default` đều thành công.

- [x] (Codex) **Sửa nút Back trong menu EPUB và tối ưu lấy mẫu bìa ảnh ghép**
  - Đã sửa `EpubReaderDrawerActivity.cpp`, `SleepCollage.cpp`, `SleepActivity.cpp` và `CHANGELOG.md`. Build `x4-classic` và `default` đều thành công.

- [x] (Antigravity) **TASK-01: Chạy static analysis (`pio check`) và kiểm tra build simulator**
  - **Gợi ý thực thi:** `[Codex]`
  - **Phạm vi file:** Chỉ đọc toàn repo; nếu có cảnh báo nhỏ liên quan đến scope hiện tại thì chỉ sửa sau khi báo cáo hoặc mở task riêng. Không sửa `src/audio/` hay `freeink-sdk/`.
  - **Mô tả chi tiết:** Chạy `pio check -e default --fail-on-defect low --fail-on-defect medium --fail-on-defect high` và `pio run -e simulator` (nếu môi trường có SDL2) để xác nhận không có regression hoặc cảnh báo tĩnh trên các target không phải Metalio-4.
  - **Tiêu chí hoàn thành (Acceptance Criteria):**
    - `pio check -e default ...` thoát mã `0` hoặc liệt kê rõ các defect (nếu có) kèm file/line.
    - Xác nhận `simulator` (hoặc ghi nhận rõ nếu thiếu thư viện host SDL2) không kéo `vtts`, `sonic`, `src/audio/`.
  - **Hoàn thành:**
    - `pio check -e default --fail-on-defect low --fail-on-defect medium --fail-on-defect high`: **0 HIGH, 0 MEDIUM, 25 LOW** (`low:style`): `src/BookmarkStore.cpp:663,673,684,697`, `src/activities/reader/EpubGrayscale.cpp:82`, `lib/MemoryBudget/MemoryBudget.h:76,77`, `src/components/CustomCoverResolver.cpp:57`, `src/util/ReaderStatusBarConfig.h:270,277,283,287` (12 hits), `src/network/AssetDownloadService.cpp:490`, `src/network/HttpDownloader.cpp:225`, `src/platform/ImuQmi8658.cpp:64,74,121`.
    - `pio run -e simulator`: fail do host Windows thiếu `sdl2-config`; đã xác nhận `platformio.ini` (`[simulator-base]`) loại trừ `-<audio/>`, `-<activities/settings/MetalioBtAudioActivity.cpp>` và `lib_ignore` có `vtts, sonic`.
    - Build kiểm chứng thêm: `x4-classic` PASS (RAM 35.9%, Flash 83.8%), `default` PASS (RAM 20.9%, Flash 89.6%), `metalio-eink4` PASS (RAM 37.3%, Flash 88.2%).

- [x] (Antigravity) **TASK-02: Bổ sung host unit test cho `EpubReaderMenuModel` (Metalio vs Non-Metalio)**
  - **Gợi ý thực thi:** `[Codex]`
  - **Phạm vi file:** `test/reader_drawer_menu/` (tạo mới test host độc lập), đọc `src/activities/reader/EpubReaderMenuModel.h`.
  - **Mô tả chi tiết:** Viết test nhỏ kiểm tra `makeReaderDrawerCatalog(...)` ở cả hai chế độ `FREEINK_DEVICE_METALIO_EINK4=0` và `FREEINK_DEVICE_METALIO_EINK4=1`, xác nhận số lượng item trong `ReaderDrawerTab::Location` không vượt quá dung lượng `ReaderDrawerTabCatalog::items` (13) và các target thường không có `Mp3Player` / `ReadAloud*`.
  - **Tiêu chí hoàn thành (Acceptance Criteria):**
    - Test biên dịch và pass trên host bằng `clang++`.
    - Không thay đổi logic runtime trong `src/`.
  - **Hoàn thành:** Tạo `test/reader_drawer_menu/EpubReaderMenuModelTest.cpp`, biên dịch bằng `clang++ -std=c++17 -Wall -Wextra` và PASS cả hai cấu hình `FREEINK_DEVICE_METALIO_EINK4=0` và `FREEINK_DEVICE_METALIO_EINK4=1`.

### Phase 2: Chuẩn hóa Submodule & Git Hygiene (Chỉ thực hiện khi có lệnh commit từ người dùng)

- [ ] **TASK-03: Rà soát và commit sạch thay đổi trong `freeink-sdk` (CHỜ LỆNH USER)**
  - **Gợi ý thực thi:** `[OpenCode]`
  - **Phạm vi file:** `freeink-sdk/` (các file đang modified trong submodule: `Uc8279X4Driver.cpp`, `Ssd1677Luts.h`, `Uc8279X4VendorLuts.h`, `MetalioAudio.h`, `AudioManager.cpp`, `Microphone.cpp`, `BatteryMonitor.cpp`, `BoardConfig.h`, `MetalioEInk4Board.h`, host tests).
  - **Mô tả chi tiết:** Chỉ thực hiện khi người dùng cho phép git mutation. Phân nhóm/commit sạch các thay đổi trong `freeink-sdk` trên nhánh phù hợp, chạy host test `test_metalio_audio.cpp` và `FreeInkDisplay/test/host/run_pro.py`.
  - **Tiêu chí hoàn thành (Acceptance Criteria):**
    - `git -C freeink-sdk status --short` sạch.
    - Host tests trong `freeink-sdk` pass 100%.

- [ ] **TASK-04: Cập nhật submodule gitlink `freeink-sdk` và commit nhánh chính (CHỜ LỆNH USER)**
  - **Gợi ý thực thi:** `[OpenCode]`
  - **Phạm vi file:** Repo gốc (`freeink-sdk` gitlink và các file đã staged theo chỉ định của user, không commit `.pio/`, `*.generated.h`, `compile_commands.json`, `platformio.local.ini`).
  - **Mô tả chi tiết:** Phụ thuộc hoàn thành `TASK-03` và được user cho phép commit. Cập nhật gitlink `freeink-sdk`, chạy lại `pio run -e default` và `pio run -e metalio-eink4`.
  - **Tiêu chí hoàn thành (Acceptance Criteria):**
    - `git submodule status` không còn dấu `+` / dirty.
    - Cả `default` và `metalio-eink4` build ra `.bin` thành công.

### Phase 3: Kiểm thử phần cứng trên thiết bị Metalio E-Ink 4

- [x] (Codex) **TASK-08: Tối ưu an toàn hot path trong `src/main.cpp`**
  - **Phạm vi file:** `src/main.cpp`, xác minh read-only `RenderLock`/`GfxRenderer`/tilt/Metalio BT APIs, `CHANGELOG.md`.
  - **Mô tả:** Loại dead code/no-op, dùng một timestamp mỗi loop, tránh setter dư thừa, rate-limit tilt polling và chỉ poll BT UART ở Headset TX.
  - **Verify:** `pio run -e metalio-eink4`, `pio run -e default`.
  - **Hoàn thành:** Cập nhật `src/main.cpp`, `CHANGELOG.md`; xác minh `RenderLock` scope rỗng là no-op và `GfxRenderer::setFadingFix` chỉ gán cờ. Cả hai build đều PASS.

- [x] (Codex) **TASK-06: Thêm điều khiển audio/TTS vào reader status bar trên Metalio E-Ink 4**
  - **Phạm vi file:** Reader status-bar config/JSON/settings/render/touch integration, Metalio audio/TTS service adapters, tests, `CHANGELOG.md`.
  - **Mô tả:** Hiển thị trạng thái và điều khiển MP3/TTS trên status bar, chỉ dưới `FREEINK_DEVICE_METALIO_EINK4`, không ảnh hưởng target khác hay tap-to-hide.
  - **Verify:** `pio run -e metalio-eink4`, `pio run -e default`, cùng host tests liên quan nếu có.
  - **Hoàn thành:** Cập nhật `src/activities/reader/EpubReaderActivity.{h,cpp}`, `CHANGELOG.md`; dùng strip động riêng nên không thay đổi schema status-bar/JSON của target khác. Cả hai build yêu cầu đều PASS.

- [x] (Antigravity) **TASK-07: Tối ưu PSRAM task stack audio/TTS, global BT UART poll & AudioPlayerActivity UX cho Metalio E-Ink 4**
  - **Phạm vi file:** `src/audio/MetalioTtsService.cpp`, `src/audio/MetalioAudioPlayer.cpp`, `src/audio/AudioPlayerActivity.{h,cpp}`, `src/main.cpp` (chỉ trong `#if FREEINK_DEVICE_METALIO_EINK4`), `CHANGELOG.md`.
  - **Verify:** `pio run -e metalio-eink4` PASS (RAM 37.2%, Flash 89.8%); `pio run -e default` PASS (RAM 20.9%, Flash 88.9%).

- [x] (Antigravity) **TASK-09: Cherry-pick các tối ưu upstream CrossInk (nhóm 1, nhóm 2, và SdCardFont.cpp từ 2320fa354)**
  - **Phạm vi file:** `lib/Epub/`, `lib/ZipFile/`, `lib/LibraryIndex/`, `lib/EpdFont/`, `lib/hal/`, `include/CrossInkHalFrontlight.h`, `src/main.cpp`, `CHANGELOG.md`.
  - **Verify:** `pio run -e metalio-eink4` PASS (RAM 37.2%, Flash 89.8%); `pio run -e default` PASS (RAM 20.9%, Flash 88.9%, touch audit passed). Bỏ qua `bd8197e57` do phụ thuộc `freeink-sdk --shared` & `share_builtin_tables.py`.

- [x] (Antigravity) **TASK-10: Port các tối ưu Flash và fix phần cứng/BLE từ Free-Ink/freeink-sdk (`57cd928`, `de19f15`, `89cbd43`, `39ddb4d`, `378630f`)**
  - **Phạm vi file:** `freeink-sdk/` (giữ nguyên 4 commit custom Metalio/PaperPaw/Display), `CHANGELOG.md`.
  - **Verify:** `pio run -e metalio-eink4` PASS (RAM 37.2%, Flash 89.8%), `pio run -e default` PASS (RAM 20.9%, Flash 88.9%, touch audit passed), `pio run -e x4-pro` PASS (RAM 36.9%, Flash 86.1%). (Bỏ qua `f5bb988` vì `OpdsParser` của Crossimple nằm ở `lib/OpdsParser/`).

- [x] (Codex) **TASK-11: Tối ưu vào/thoát EPUB và lập chỉ mục chương kế tiếp trên X3 cùng các target Crossimple**
  - **Phạm vi file:** `src/activities/reader/EpubReaderActivity.{cpp,h}`, `src/activities/home/HomeActivity.cpp`, `lib/Epub/` và các store/progress helpers liên quan, `PLAN.md`, `CHANGELOG.md`.
  - **Mô tả:** Gộp feedback lúc mở EPUB và trì hoãn công việc chưa cần; bỏ ghi SD khi dữ liệu tiến độ/trạng thái không đổi và tái sử dụng dữ liệu Home còn hợp lệ; trên target không PSRAM, không safe-mode retry/giải phóng cache font khi prefetch chương kế tiếp thất bại vì thiếu RAM.
  - **Hoàn tất:** Coalesce feedback mở sách; bỏ optimizer-index lặp lại và nạp hyphenation sớm; bỏ các lượt ghi state/stats/link stack khi không đổi; tái dùng danh sách Home khớp recent-store cache; prefetch X3 không PSRAM không giải phóng cache font/retry fallback, khôi phục framebuffer và chặn retry mỗi frame khi build ban đầu thất bại. Giữ nguyên `textAntiAliasing=0`, `fastPageTurn=1`.
  - **Files changed:** `src/activities/reader/EpubReaderActivity.cpp`, `src/activities/reader/EpubReaderActivity.h`, `src/activities/home/HomeActivity.cpp`, `src/activities/home/HomeActivity.h`, `CHANGELOG.md`, `PLAN.md`.
  - **Verify:** `pio run -e default` PASS (RAM 20.9%, Flash 88.9%, touch gate audit passed); `pio run -e metalio-eink4` PASS (RAM 37.2%, Flash 88.6%).

- [ ] **TASK-05: QA thực tế MP3 Player, Read-Aloud TTS, BT Audio & Deep Sleep trên Metalio E-Ink 4**
  - **Hoãn đến khi có thiết bị.** Đo dòng pin trong 5 phút light sleep đầu và sau khi tắt nguồn. Kiểm tra nhánh GPIO wake khi cắm USB, rồi đo thời gian mở lại EPUB từ light sleep.
  - **Gợi ý thực thi:** `[OpenCode]` (hướng dẫn/đọc serial log khi user test trên máy thật)
  - **Phạm vi file:** Không sửa code trừ khi phát hiện bug; log kết quả vào phần ghi chú task trong `PLAN.md`.
  - **Mô tả chi tiết:** Flash `.pio/build/metalio-eink4/firmware-metalio-eink4.bin` lên thiết bị thật và kiểm tra tuần tự:
    1. Phát `.mp3`/`.wav` từ `FileBrowserActivity` -> vào sách EPUB -> vuốt xuống mở Reader Drawer (`Location` -> `MP3 Player`) thử Play/Pause, Stop, Prev/Next, `-15s`/`+15s`, `Seek Position`, `Vol+/-`, `Audio Output` (`Speaker` <-> `BT Headset`).
    2. Bật `Read Aloud` khi MP3 đang phát -> xác nhận MP3 tự dừng sạch; bật lại MP3 -> xác nhận TTS tự dừng sạch.
    3. Thử `USB Drive` và `Deep Sleep` khi đang phát nhạc/TTS -> xác nhận không treo, không giữ file SD, không pop loa.
  - **Tiêu chí hoàn thành (Acceptance Criteria):**
    - Không crash/watchdog reset trên serial log, `ESP.getFreeHeap()` và PSRAM ổn định.
    - Đủ các kịch bản audio-sharing, USB MSC và deep sleep đều đạt.

### Metalio 4 Plus / ESP32-S31

- [x] **TASK-S31-01: Sửa findings review metalio4plus (Codex)**
  - **Worktree:** `metalio4plus/` @ `cb8b199a`.
  - **Phạm vi:** settings AA, EPUB/TOC, search/cache, metadata OTA/changelog, build source view, host tests touch/frontlight/reader và notice font trong worktree này.
  - **Baseline:** build ESP-IDF Full/Love Book pass trong lượt review; tái hiện mất anchor dual-TOC, search history/NFC-NFD; host test chapter jump/touch/frontlight lỗi compile.
  - **Verify:** ESP-IDF v6.1 / ESP32-S31, Full 0.30.0-vn và Love Book 0.30.0-love-vn PASS, đúng chip, layout và SHA-256. Manifest Full khớp ảnh build local.
  - **Host tests:** EPUB dual-TOC và EPUB lớn, AA/NVS, history/NFC-NFD, cache fallback, chapter jump, touch, frontlight/light schedule và OTA parser/edition PASS (Windows shims khi cần).
  - **Còn lại:** QA thiết bị, OTA qua mạng và patch SDMMC ngoài scope build. Không stage, commit, push, flash hay xuất bản.

---

### Phase 4: Metalio E-Ink 4 Plus (`metalio4plus-cp/`, nhánh `metalio4plus-crosspoint`)

> **Ngữ cảnh:**
> - Worktree `metalio4plus/` (nhánh `metalio4plus`, dpReader31 / ESP-IDF v6.1) đang **TẠM NGƯNG** — giữ nguyên read-only làm nguồn tham chiếu giao diện dpReader.
> - Worktree mới `metalio4plus-cp/` (nhánh `metalio4plus-crosspoint`, tách từ `crosspoint/feat-metalio-eink4plus` @ `82b59e257`) là nhánh làm việc chính.
> - **Baseline build:** `pio run -d metalio4plus-cp -e metalio_eink4_plus` **PASS** (RAM `37.4%` / 122,624 B, Flash `96.7%` / 6,334,798 B — dư ~218 KB Flash, cần kiểm soát dung lượng Flash khi port UI/tính năng).
> - **Lưu ý Windows:** `metalio4plus-cp/scripts/sdfat_patches/*.patch` cần giữ line ending `LF` (nếu Git checkout ra `CRLF`, `patch_sdfat.py` sẽ báo không khớp `FsCache.cpp`).

- [x] (Antigravity) **M4P-01: Đối chiếu tối ưu CrossImple (`main`) & lập bản đồ giao diện dpReader (`metalio4plus/`)**
  - **Gợi ý thực thi:** `[Antigravity]`
  - **Phạm vi file:** Chỉ đọc `metalio4plus/` (tham chiếu), `main` (`PLAN.md` TASK-08..11, `src/main.cpp`, `src/activities/reader/`, `lib/Epub/`), và `metalio4plus-cp/src/`. Không sửa code runtime.
  - **Kết quả đối chiếu:**
    - *Đã có sẵn trong `metalio4plus-cp` (`82b59e257`):* `#4619` reuse EPUB archive, `#4603` reuse dir handles, `#4609` shrink built-in font tables, `#4584` avoid double reader overlay, `#4600` skip missing cover retries, `#4661` TTF prewarm, `#4620` fast sleep blank, `82b59e257` Home cover reload/redraw, `899f10e7a` grayscale re-render, `9f366cb21` fast gray copy.
    - *Cần port từ `main` (`M4P-02` -> `[Codex]`):* (1) `src/main.cpp` hot-path `loop()` (single `millis()` timestamp, change-guard `setFadingFix`, rate-limit `halTiltSensor.update`); (2) `EpubReaderActivity.cpp` & `HomeActivity.cpp` (skip unchanged `APP_STATE`/`SETTINGS`/stats SD writes, coalesce open feedback, reuse `HomeActivity` recent-store cache).
    - *Bản đồ UI dpReader (`M4P-03` -> `[OpenCode]`):* `metalio4plus-cp` hiện chỉ có `BaseTheme`, `LyraTheme`, `Lyra3CoversTheme`, `RoundedRaffTheme`. `home_desktop.inc` & `home_dashboard.inc` trong `metalio4plus/` thực chất tương ứng `DesktopTheme` & `DashboardTheme` của CrossImple `main`; `home.inc` là layout dpReader gốc (header goal ring + avatar, Continue card, 4-button Utility card). Port sang `BaseTheme` + `HomeActivity` (`684×1216` portrait / `renderer` dimensions), dùng `tr(STR_*)`, chú ý giới hạn Flash (`96.7%`, còn ~`218 KB`).
    - *UI extras (`M4P-04`):* `lock_screen.c`, `ui_quick_menu*`, `ui_reader_background*` -> `boot_sleep/`, reader overlay & page background.

- [x] (Codex) **M4P-02: Port các tối ưu lõi & Reader từ CrossImple (`main`) vào `metalio4plus-cp/`**
  - **Gợi ý thực thi:** `[Codex]`
  - **Phạm vi file:** `metalio4plus-cp/src/main.cpp`, `metalio4plus-cp/src/activities/reader/EpubReaderActivity.{h,cpp}`.
  - **Hoàn thành:** `main.cpp` dùng một `millis()` mỗi vòng lặp, giới hạn `halTiltSensor.update()` ở 20 Hz, chỉ gọi `setFadingFix()` khi giá trị thay đổi; `EpubReaderActivity` bỏ ghi `APP_STATE`/`SETTINGS` dư thừa và tái sử dụng popup indexing khi dựng trang đầu. Build `metalio_eink4_plus` PASS (RAM `37.4%`, Flash `96.7%`).

- [x] (OpenCode) **M4P-03: Port giao diện Home / Dashboard / Desktop từ dpReader (`metalio4plus/`)**
  - **Gợi ý thực thi:** `[OpenCode]`
  - **Phạm vi file:** `metalio4plus-cp/src/components/themes/dpreader/`, `metalio4plus-cp/src/components/UITheme.cpp`, `metalio4plus-cp/src/components/themes/BaseTheme.h`, `metalio4plus-cp/src/activities/home/HomeActivity.cpp`, `metalio4plus-cp/src/CrossPointSettings.h`, `metalio4plus-cp/src/SettingsList.h`, `metalio4plus-cp/lib/I18n/translations/english.yaml`.
  - **Hoàn thành:** Thêm `DpReaderTheme`, `DpReaderHomeTheme`, `DpReaderDesktopTheme`, `DpReaderDashboardTheme` (theme ID 5–7), i18n keys và wiring `HomeActivity`. Antigravity sửa thêm `DpReaderTheme::drawRing` trong `DpReaderDesktopTheme.cpp:31`. Build tổng hợp `metalio_eink4_plus` với `M4P-02 + M4P-03` **PASS** (RAM `37.4%` / 122,648 B, Flash `97.0%` / 6,354,926 B, còn `198,674 B`).

- [x] (Antigravity) **M4P-04: Port Quick Menu, Lock Screen & Reader UI extras từ dpReader**
  - **Gợi ý thực thi:** `[Antigravity]`
  - **Phạm vi file:** `metalio4plus-cp/src/activities/boot_sleep/SleepActivity.cpp`, `metalio4plus-cp/src/components/themes/dpreader/DpReaderTheme.h`.
  - **Hoàn thành:** `metalio4plus-cp` đã có sẵn `ReaderToolbarUi` và Frontlight panel của FreeInkUI; đã bổ sung màn hình sleep/lock card phong cách dpReader vào `SleepActivity::renderDefaultSleepScreen()` khi dùng theme `DPREADER_HOME`/`DESKTOP`/`DASHBOARD` (tái sử dụng `DpReaderTheme::canvasFor`/`drawCard`/`drawRing` + `MoonIcon` + tên sách đang đọc). Build `metalio_eink4_plus` **PASS** (RAM `37.4%` / 122,648 B, Flash `97.0%` / 6,355,668 B, chỉ +742 B).

- [x] (Antigravity) **M4P-05: Integration Build & Smoke Check cho Metalio E-Ink 4 Plus**
  - **Gợi ý thực thi:** `[Codex]` / `[Antigravity]`
  - **Phạm vi file:** `metalio4plus-cp/CHANGELOG.md`, kiểm tra tổng thể `metalio4plus-cp/`.
  - **Hoàn thành:** Đã cập nhật `metalio4plus-cp/CHANGELOG.md` tổng hợp các tính năng `M4P-02`..`M4P-10`. Chạy `pio run -d metalio4plus-cp -e metalio_eink4_plus` **PASS** (RAM `40.4%` / 132,444 B từ 327,680 B, Flash `83.2%` / 5,452,140 B từ 6,553,600 B, `firmware.bin` 5,470,800 B). Còn lại: QA trực tiếp trên máy Metalio E-Ink 4 Plus thật.

- [x] (Codex) **M4P-06: Thêm 8 mẫu khung viền & nền trang đọc (`Page Borders / Background`) vào `metalio4plus-cp/`**
  - **Gợi ý thực thi:** `[Codex]` code -> `[OpenCode]` review & verify build.
  - **Phạm vi file:** `metalio4plus-cp/src/CrossPointSettings.h`, `metalio4plus-cp/src/SettingsList.{h,cpp}`, `metalio4plus-cp/src/activities/reader/EpubReaderActivity.{h,cpp}`, `metalio4plus-cp/lib/I18n/translations/{english,vietnamese}.yaml`.
  - **Hoàn thành:** Thêm 8 chế độ (`Off` + 7 kiểu nét/ô lưới) cho EPUB/TXT/Markdown theo kích thước `renderer` động; OpenCode review PASS.

- [x] (Codex) **M4P-07: Ưu tiên cử chỉ cảm ứng trước lệnh lật trang BLE**
  - **Gợi ý thực thi:** `[Codex]` code -> `[OpenCode]` review & verify build.
  - **Phạm vi file:** `metalio4plus-cp/src/main.cpp`, `metalio4plus-cp/lib/hal/HalGPIO.{h,cpp}`.
  - **Hoàn thành:** Truyền `scene.touchActive` (`isTouchPressed() || wasTouchActivity()`) vào `bleturner::tick(scene)` để `serveReader()` bỏ qua/xả lệnh BLE khi đang chạm/vuốt; OpenCode review PASS.

- [x] (Codex) **M4P-08: Sao lưu & khôi phục cài đặt ra thẻ SD (`Settings Backup / Restore`)**
  - **Gợi ý thực thi:** `[Codex]` code -> `[OpenCode]` review & verify build.
  - **Phạm vi file:** `metalio4plus-cp/src/activities/settings/SettingsActivity.{h,cpp}`, `metalio4plus-cp/src/SettingsList.{h,cpp}`, `metalio4plus-cp/lib/I18n/translations/{english,vietnamese}.yaml`.
  - **Hoàn thành:** Sao lưu/khôi phục `SETTINGS` + `WIFI_STORE` tại `/.crosspoint/backup/settings.json` (kiểm tra version, eFuse MAC, rollback Wi-Fi nếu lỗi, `ESP.restart()` sau khi khôi phục). Build `metalio_eink4_plus` PASS (RAM `40.0%` / 131,192 B, Flash `81.1%` / 5,316,196 B); OpenCode review PASS.

- [x] (Codex) **M4P-09: Đo tốc độ đọc `WPM` (`Words/Min`) trên `metalio4plus-cp/`**
  - **Gợi ý thực thi:** `[Codex]`
  - **Phạm vi file:** `metalio4plus-cp/src/sync/ReadingSessionLog.{h,cpp}`, `metalio4plus-cp/src/activities/reader/{ReaderSession.{h,cpp},EpubReaderActivity.cpp}`, `metalio4plus-cp/src/components/themes/dpreader/DpReaderDashboardTheme.cpp`.
  - **Hoàn thành:** Tính `WPM` trung bình từ số từ trên các trang đã đọc & thời gian đọc trong `ReaderSession`/`ReadingSessionLog`, hiển thị lên `DpReaderDashboardTheme` (`--` khi chưa có mẫu). Host checks WPM/sync PASS.

- [x] (OpenCode) **M4P-10: Bàn phím tiếng Việt `Telex` cho `KeyboardEntryActivity`**
  - **Gợi ý thực thi:** `[OpenCode]`
  - **Phạm vi file:** `metalio4plus-cp/src/activities/util/{KeyboardEntryActivity.{h,cpp},KeyboardLayoutSet.{h,cpp}}`, `metalio4plus-cp/test/telex_keyboard/`.
  - **Hoàn thành:** Port bảng ghép vần/dấu Telex (`aa/aw/ee/oo/ow/uw/dd` + `s/f/r/x/j/z`, quy tắc đặt dấu tiếng Việt, nút bật/tắt `TELEX`, mặc định bật khi giao diện tiếng Việt, tắt ở ô mật khẩu/URL). Host test `TelexKeyboardTest.cpp` bằng `clang++` PASS `33/33`. Build tổng hợp `metalio_eink4_plus` (`M4P-09 + M4P-10` trên `pioarduino 61.04.00`) **PASS** (RAM `40.4%` / 132,444 B, Flash `83.2%` / 5,452,140 B).
