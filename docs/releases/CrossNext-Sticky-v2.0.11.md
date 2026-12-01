# CrossNext for Seeed reTerminal Sticky v2.0.11 (Beta)

Bản thử nghiệm (**Beta Pre-release**) tích hợp thêm **22 ứng dụng và trò chơi mới trên App Store** được port từ toàn bộ các dự án mã nguồn mở **MIT License** thuộc **reTerminal Sticky Playground** và **PocketPlay**, kèm đầy đủ ghi nhận bản quyền tác giả gốc trong `THIRD-PARTY-NOTICES.md` và `README.md`.

## Trước khi cập nhật / Before you update

1. **Sao lưu thẻ nhớ**, đặc biệt là thư mục ẩn `/.crosspoint/` (tiến độ đọc, cài đặt, dữ liệu app).
   **Back up your microSD**, especially the hidden `/.crosspoint/` folder (progress, settings, app saves).
2. **Nếu nâng cấp từ bản cũ hơn v2.0.5** (hoặc muốn cài thêm ngôn ngữ chữ tượng hình/Ả Rập/Do Thái/Thái), tải `CrossNext-Sticky-Resources.zip` đính kèm, giải nén và chép `apps/`, `fonts/`, `languages/` vào gốc thẻ nhớ (giữ nguyên các file `*.cplang` đã tải từ App Store).
   **If upgrading from older than v2.0.5** (or if you need non-Latin UI fallback fonts/keyboards), extract `CrossNext-Sticky-Resources.zip` and copy `apps/`, `fonts/`, and `languages/` to the microSD root (keep existing `*.cplang` packs).
3. **Sau khi cập nhật**, vào Home và chọn **Cập nhật ngay** (cần Wi-Fi): thiết bị sẽ tự động tải các module ứng dụng/trò chơi native tương ứng cho firmware mới **và gói ngôn ngữ bạn đang dùng**, đồng thời mở App Store để tải 22 ứng dụng mới.
   **After updating**, accept the app update on Home (needs Wi-Fi): it fetches native modules and your active language pack, and visit the App Store to install any of the 22 newly added modules.

> **Lưu ý cập nhật OTA / OTA note:** sau khi bấm Cập nhật, màn hình có thể **đứng ở 0% khoảng 1 phút** (máy đang xoá vùng nhớ flash cũ) và nút bấm tạm không phản hồi. Đừng tắt hay reset máy — tiến trình sẽ chạy tiếp, toàn bộ mất khoảng 2–3 phút.
> After tapping Update, the screen may **sit at 0% for about a minute** while the old slot is erased, and buttons won't respond. Don't power off or reset — progress resumes on its own; the whole update takes about 2–3 minutes.

---

## Tiếng Việt

### Có gì mới ở v2.0.11 (Beta):
- **+7 Trò chơi mới trên App Store (MIT Native Modules)**:
  - **CASTLE DUEL** (Pháo Thành đối kháng 1–2 người), **STICKY LOTUS** (Đếm mạng Magic Commander 2–4 người), **BLACKJACK**, **TOWER OF HANOI** (Tháp Hà Nội), **MEMORY** (Lật hình trí nhớ), **CODEBREAKER** (Phá mật mã), **HIGHER OR LOWER** (Cao hay Thấp).
- **+15 Ứng dụng & Tiện ích mới trên App Store (MIT Native Modules)**:
  - **POCKET BGG** (duyệt bộ sưu tập BoardGameGeek), **TOYBOX TOOLS** (Tung xu, Vòng quay chọn ngẫu nhiên & Sổ công thức nấu ăn), **HANDWRITING PAD** (sổ vẽ tay 20 trang, 4 kiểu bút, Undo/Redo), **GEOMETRY TUTOR** (21 bài học & bài tập hình học), **PREGNANCY JOURNAL** (theo dõi thai kỳ & đếm thai máy), **INKSALAH PRAYER** (giờ cầu nguyện & Qibla), **BOOK OF ANSWERS** (Sách Giải Đáp), **RX NUDGE** (quản lý lịch uống thuốc), **SD DEBUGGER** (benchmark thẻ nhớ & pin), **EDC TOOLS** (thước thủy IMU, đổi đơn vị, thẻ ICE), **STICKY LAB** (kiểm tra dither/refresh/cảm ứng/cảm biến), **STICKY TIEMPO** (thời tiết Open-Meteo 5 ngày), **BUS ETA** (xe buýt Singapore & HK), **MICRONOTES** (soạn thảo .txt với bàn phím BLE HID) và **STREAM DECK** (bàn phím macro 15 nút qua USB Serial).
- **Ghi nhận đầy đủ bản quyền**: Credit toàn bộ các tác giả & kho mã nguồn MIT trong [`THIRD-PARTY-NOTICES.md`](https://github.com/loitq07/CrossNext-for-Sticky/blob/master/THIRD-PARTY-NOTICES.md) và [`README.md`](https://github.com/loitq07/CrossNext-for-Sticky/blob/master/README.md).
- **Kế thừa từ v2.0.10**: Nút Adjust ngay trong Quick Settings, bộ icon đồng bộ & hiển thị nhiệt độ/độ ẩm SHT40 trên Clock và màn hình chờ.

---

## English

### What's New in v2.0.11 (Beta):
- **7 New App Store Games (MIT Native Modules)**:
  - **CASTLE DUEL**, **STICKY LOTUS**, **BLACKJACK**, **TOWER OF HANOI**, **MEMORY**, **CODEBREAKER**, **HIGHER OR LOWER**.
- **15 New App Store Apps & Utilities (MIT Native Modules)**:
  - **POCKET BGG**, **TOYBOX TOOLS** (Coin Flip, Decision Picker & Recipes), **HANDWRITING PAD** (20-page 4-style sketchbook), **GEOMETRY TUTOR** (21 interactive geometry lessons & exercises), **PREGNANCY JOURNAL** (weekly growth & kick counter), **INKSALAH PRAYER**, **BOOK OF ANSWERS**, **RX NUDGE**, **SD DEBUGGER**, **EDC TOOLS** (IMU bubble level, converter & ICE card), **STICKY LAB** (display & sensor workbench), **STICKY TIEMPO** (Open-Meteo weather), **BUS ETA** (SG/HK transit), **MICRONOTES** (BLE HID writerdeck `.txt` editor), and **STREAM DECK** (15-key USB serial macro pad).
- **Full MIT Attribution**: Credited all upstream authors and repositories in [`THIRD-PARTY-NOTICES.md`](https://github.com/loitq07/CrossNext-for-Sticky/blob/master/THIRD-PARTY-NOTICES.md) and [`README.md`](https://github.com/loitq07/CrossNext-for-Sticky/blob/master/README.md).
- **Includes everything from v2.0.10**: Direct Quick Settings Adjust button, unified icons, and live SHT40 temperature/humidity on Clock & Sleep screens.
