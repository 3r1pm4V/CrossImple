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

- [x] (Codex) **Sửa lỗi review mở sách và màn hình ngủ Book Collage**
  - Đã sửa `ReaderActivity.{cpp,h}`, `SleepActivity.cpp`, `SleepCollage.{cpp,h}` và `CHANGELOG.md`. Build `x4-classic` và `default` đều thành công.

- [x] (Codex) **Sửa nút Back trong menu EPUB và tối ưu lấy mẫu bìa ảnh ghép**
  - Đã sửa `EpubReaderDrawerActivity.cpp`, `SleepCollage.cpp`, `SleepActivity.cpp` và `CHANGELOG.md`. Build `x4-classic` và `default` đều thành công.

- [ ] **TASK-01: Chạy static analysis (`pio check`) và kiểm tra build simulator**
  - **Gợi ý thực thi:** `[Codex]`
  - **Phạm vi file:** Chỉ đọc toàn repo; nếu có cảnh báo nhỏ liên quan đến scope hiện tại thì chỉ sửa sau khi báo cáo hoặc mở task riêng. Không sửa `src/audio/` hay `freeink-sdk/`.
  - **Mô tả chi tiết:** Chạy `pio check -e default --fail-on-defect low --fail-on-defect medium --fail-on-defect high` và `pio run -e simulator` (nếu môi trường có SDL2) để xác nhận không có regression hoặc cảnh báo tĩnh trên các target không phải Metalio-4.
  - **Tiêu chí hoàn thành (Acceptance Criteria):**
    - `pio check -e default ...` thoát mã `0` hoặc liệt kê rõ các defect (nếu có) kèm file/line.
    - Xác nhận `simulator` (hoặc ghi nhận rõ nếu thiếu thư viện host SDL2) không kéo `vtts`, `sonic`, `src/audio/`.

- [ ] **TASK-02: Bổ sung host unit test cho `EpubReaderMenuModel` (Metalio vs Non-Metalio)**
  - **Gợi ý thực thi:** `[Codex]`
  - **Phạm vi file:** `test/reader_drawer_menu/` (tạo mới test host độc lập), đọc `src/activities/reader/EpubReaderMenuModel.h`.
  - **Mô tả chi tiết:** Viết test nhỏ kiểm tra `makeReaderDrawerCatalog(...)` ở cả hai chế độ `FREEINK_DEVICE_METALIO_EINK4=0` và `FREEINK_DEVICE_METALIO_EINK4=1`, xác nhận số lượng item trong `ReaderDrawerTab::Location` không vượt quá dung lượng `ReaderDrawerTabCatalog::items` (13) và các target thường không có `Mp3Player` / `ReadAloud*`.
  - **Tiêu chí hoàn thành (Acceptance Criteria):**
    - Test biên dịch và pass trên host bằng `clang++`.
    - Không thay đổi logic runtime trong `src/`.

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
