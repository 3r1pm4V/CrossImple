# Changelog

## [2.1.0-metalio_eink4_plus] - 2026-12-09

### Added
- **Hiển thị Ngày ở góc trái Status Bar (`dpReader` themes) & tùy chọn `Định dạng ngày` (`Date Format`)**: Hiển thị ngày tháng ở góc trái Status Bar, giờ ra chính giữa và pin bên phải; cho phép chọn `DD/MM/YYYY`, `DD.MM.YYYY`, `DD-MM-YYYY`, `D/M`, `D.M`, `D-M` trong `Settings -> System -> Clock`.
- **Ảnh nền 4 mức xám (2bpp) cho `DpReaderDesktopTheme`**: Nâng cấp ảnh nền `DesktopWallpaperBmp.h` từ 1-bit lên 2-bit 4 mức xám thông qua `GfxRenderer::drawGray2bppImage()` (tự dùng 16-level gray UI trên màn hình hỗ trợ và dither 2x2 fallback).
- **Tùy chỉnh độ đậm nhạt chữ TTF (`Font Weight`, 11 mức `0` → `10`, mặc định `5`)**: Cho phép chỉnh `stemDarkening` và ngưỡng lượng tử hóa pixel theo từng bước nhỏ trong `TtfEpdFont` / `SdCardFontSystem`, có sẵn ở cả `Settings -> Reader` và `Reader Menu`.
- **Giao diện Giáng Sinh (`DpReaderNoelTheme`)**: Theme trang chủ chủ đề Giáng Sinh với banner đếm ngược đến Noel từ RTC, thẻ Đang đọc, thanh gợi ý, dải sách gần đây và 3 cột thống kê.
- **Tùy chọn Thụt đầu dòng (`paragraphIndentSpaces`, `0..5`) trong `Reader Menu`**: Bổ sung lựa chọn thụt đầu dòng trực tiếp trong `EpubReaderMenuActivity` (bên cạnh `Settings -> Reader -> Text Settings`).
- **Âm thanh, MP3 Player, Đọc to TTS (`vtts` + `sonic`) & Bluetooth Audio (`BH1098G`)**:
  - Bổ sung driver `MetalioAudio` cho ESP32-S31 (`UART1 RX=38/TX=39`, `I2S0 BCLK=42/WS=43/DOUT=44`, `PIN_AMP_ENABLE=P0.4`), thư viện `lib/vtts` & `lib/sonic`.
  - Hỗ trợ phát `.mp3`/`.wav` từ `FileBrowserActivity` qua `AudioPlayerActivity`, đọc to ngoại tuyến `MetalioTtsActivity` & tự động lật trang khi đọc xong trong `EpubReaderActivity`/`EpubReaderMenuActivity`, và chọn loa ngoài / tai nghe Bluetooth trong `MetalioBtAudioActivity` (`Settings` → `Bluetooth Audio`).
- **Giao diện dpReader (`DpReaderHome`, `DpReaderDesktop`, `DpReaderDashboard`)**: Bổ sung 3 theme lấy cảm hứng từ dpReader cho màn hình chính và màn hình ngủ/khóa máy tương ứng (`SleepActivity`).
- **Khung viền & nền trang đọc (`Page Borders / Background`)**: Thêm 8 chế độ (`Off` và 7 kiểu nét/ô lưới) cho EPUB/TXT/Markdown, tự động thích ứng theo kích thước màn hình `renderer`, có thể chọn trực tiếp trong `Reader Menu` (`EpubReaderMenuActivity`) và `Settings -> Reader`.
- **Sao lưu & khôi phục cài đặt (`Settings Backup / Restore`)**: Cho phép sao lưu và khôi phục `SETTINGS` cùng cấu hình Wi-Fi (`WIFI_STORE`) ra `/.crosspoint/backup/settings.json` trên thẻ SD (kiểm tra phiên bản, eFuse MAC, tự rollback Wi-Fi nếu lỗi).
- **Đo tốc độ đọc (`WPM`)**: Tính số từ/phút trung bình trong `ReaderSession` / `ReadingSessionLog` và hiển thị trên thẻ thống kê của `DpReaderDashboardTheme`.
- **Bàn phím tiếng Việt `Telex`**: Hỗ trợ gõ dấu tiếng Việt (`aa/aw/ee/oo/ow/uw/dd` + `s/f/r/x/j/z`) trong `KeyboardEntryActivity`, tự bật mặc định khi giao diện là tiếng Việt và tắt ở ô nhập mật khẩu/URL.

### Changed
- **Điều khiển cảm ứng khi đọc sách (`CrossPointSettings`, `ReaderUtils`, `FreeInkUICore`)**: Đổi mặc định `pageTurnGesture`/`previousPageGesture` sang `TAP_AND_SWIPE`, nới vùng vuốt cạnh trên/dưới (`0.22f`) và cho phép vuốt từ cạnh dưới lên mở Reader Menu mọi lúc khi `Show Reader Menu != Off`.
- **Ưu tiên cảm ứng trước lật trang BLE**: Truyền trạng thái chạm màn hình (`scene.touchActive`) vào `bleturner::tick()` để bỏ qua lệnh lật trang BLE khi người dùng đang chạm hoặc vuốt.

### Fixed
- **Tự động đồng bộ lại RTC khi kết nối Wi-Fi (`WifiSelectionActivity`)**: Khôi phục đồng hồ & đếm ngược Noel tự động khi nối Wi-Fi nếu RTC bị mất giờ (`!halClock.localTime()`), kể cả khi `clockHasBeenSynced == 1`.
- **Sửa banner & bìa sách `DpReaderNoelTheme` + lược bỏ pin thừa ở thân theme**: Mở rộng pill đếm ngược Noel và vẽ sau cây thông để không bị che chữ; sửa `drawCover` dải `Recent Books` dùng đúng `homeCoverHeight`; chỉ hiển thị pin trên Status Bar ở `Dashboard` và `Noel`.
- **Đọc EPUB và sleep trên Metalio E-Ink 4 Plus**: Vẽ trang đen trắng nếu thiếu RAM cho khử răng cưa. Gom ghi tiến độ khi lật trang liên tiếp và lưu trước khi rời sách, ngủ hoặc đồng bộ. Hiện thông báo khi dựng lại cache và khi mở sách thất bại. Bỏ I/O framebuffer Quick Resume không cần thiết và giảm phép chia khi vẽ wallpaper Desktop.
- **Chống nháy màn hình khi lật trang & di chuyển menu (`EpdiyDriver`)**: Chuyển `RefreshMode::Fast` sang dùng `MODE_DU` vi sai (`my_waveform_fast_du()` + `epd_hl_update_screen`) và `Gc16Reinforced` sang `epd_hl_update_screen(..., MODE_GC16)` thay vì `epd_hl_update_screen_full` toàn màn hình.
- **Bổ sung thông tin cho `DpReaderDashboardTheme`**: Mở rộng cột thống kê lên 5 dòng (Tiến độ, WPM, Giờ RTC, Pin, Sách gần đây) và thêm thanh tiến độ đọc dưới tên sách.
- **Bố cục `DpReaderDesktopTheme` & ảnh nền BMP**: Sửa 3 lỗi đè chữ trên thẻ Progress/Continue Reading và thay ảnh nền vector bằng ảnh `.bmp` dither 1-bit (`DesktopWallpaperBmp.h`).
- **Nút Back cảm ứng trên giao diện dpReader**: Cập nhật `DpReaderHomeTheme::drawHeader()`, `DpReaderDesktopTheme::drawHeader()` và `DpReaderDashboardTheme::drawHeader()` gọi `BaseTheme::drawHeader()` khi `backButton == true` để các màn hình con (như `Settings`, `FileBrowser`, menu) hiển thị đúng tiêu đề và nút `<` Back cảm ứng.
- **Deep Sleep & Cảm ứng `FT6336U` trên Metalio E-Ink 4 Plus**:
  - Giữ `PIN_RADIO_POWER` (`P1.4`) ở mức cao khi rơi vào nhánh fallback `sleepOnExpanderKey()` để tránh reset sụt áp, chỉ hạ rail màn hình, cảm ứng, motor và ampli.
  - Chuyển `FT6336U` sang chế độ ngắt (`0xA4 = 0x01`), đánh thức `bufferedTouchTask` tức thì qua `ulTaskNotifyTake` từ ISR, và đặt stack task cảm ứng (`4096 B`) vào PSRAM.
- **Tiết kiệm pin & quản lý nguồn trên Metalio E-Ink 4 Plus**:
  - Tắt hẳn Wi-Fi (`WIFI_OFF`) khi hủy hoặc hoàn tất đồng bộ giờ mượn sách trong `EpubReaderActivity::beginLoanTimeSync()` để không kẹt CPU ở 320 MHz.
  - Hạ các rail màn hình, cảm ứng, motor và ampli trong nhánh dự phòng. Thử lại khi chưa hạ được rail hoặc chưa thiết lập được đánh thức bằng nút nguồn.
  - Thử lại khi chưa tắt được nguồn panel. Hoãn ngủ nếu MP3 hoặc TTS chưa dừng an toàn, và tắt I²S khi tạm dừng phát.
  - Thay `yield()` bằng `delay(1)` khi `skipLoopDelay` bật và chỉ bật `skipLoopDelay()` ở chế độ AP trên `CrossPointWebServerActivity`.
  - Giảm tần suất lấy mẫu cảm ứng nhàn rỗi từ 100 Hz (10 ms) xuống ~33 Hz (30 ms) khi không chạm trong `InputManager::bufferedTouchTask()`, và nới tham số kết nối BLE Page Turner lên `30–60 ms` (`latency = 2`) trong `BleKeyboardHost`.
- **Tối ưu vòng lặp chính & trình đọc EPUB**: Dùng chung timestamp `millis()` mỗi vòng lặp, giới hạn tần suất cập nhật cảm biến nghiêng `halTiltSensor` ở 20 Hz, chỉ gọi `setFadingFix()` khi giá trị thay đổi, bỏ các lượt ghi `APP_STATE`/`SETTINGS` dư thừa và tái sử dụng popup indexing khi mở sách.
