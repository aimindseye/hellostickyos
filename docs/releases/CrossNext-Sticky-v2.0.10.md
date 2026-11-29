# CrossNext for Seeed reTerminal Sticky v2.0.10 (Beta)

Bản thử nghiệm (**Beta Pre-release**) bổ sung nút **Tùy biến nhanh (Adjust)** ngay dưới góc phải panel Quick Settings, đồng bộ bộ icon cho các mục Home/Launcher trên Quick Settings, và hiển thị **Nhiệt độ & Độ ẩm (SHT40)** trên Đồng hồ cùng toàn bộ màn hình chờ (Sleep screens).

## Trước khi cập nhật / Before you update

1. **Sao lưu thẻ nhớ**, đặc biệt là thư mục ẩn `/.crosspoint/` (tiến độ đọc, cài đặt, dữ liệu app).
   **Back up your microSD**, especially the hidden `/.crosspoint/` folder (progress, settings, app saves).
2. **Nếu nâng cấp từ bản cũ hơn v2.0.5** (hoặc muốn cài thêm ngôn ngữ chữ tượng hình/Ả Rập/Do Thái/Thái), tải `CrossNext-Sticky-Resources.zip` đính kèm, giải nén và chép `apps/`, `fonts/`, `languages/` vào gốc thẻ nhớ (giữ nguyên các file `*.cplang` đã tải từ App Store).
   **If upgrading from older than v2.0.5** (or if you need non-Latin UI fallback fonts/keyboards), extract `CrossNext-Sticky-Resources.zip` and copy `apps/`, `fonts/`, and `languages/` to the microSD root (keep existing `*.cplang` packs).
3. **Sau khi cập nhật**, vào Home và chọn **Cập nhật ngay** (cần Wi-Fi): thiết bị sẽ tự động tải các module ứng dụng/trò chơi native tương ứng cho firmware mới **và gói ngôn ngữ bạn đang dùng**.
   **After updating**, accept the app update on Home (needs Wi-Fi): it fetches native apps/games for the new firmware **and your active language pack**.

> **Lưu ý cập nhật OTA / OTA note:** sau khi bấm Cập nhật, màn hình có thể **đứng ở 0% khoảng 1 phút** (máy đang xoá vùng nhớ flash cũ) và nút bấm tạm không phản hồi. Đừng tắt hay reset máy — tiến trình sẽ chạy tiếp, toàn bộ mất khoảng 2–3 phút.
> After tapping Update, the screen may **sit at 0% for about a minute** while the old slot is erased, and buttons won't respond. Don't power off or reset — progress resumes on its own; the whole update takes about 2–3 minutes.

---

## Tiếng Việt

### Có gì mới ở v2.0.10 (Beta):
- **Nút Adjust ngay trong panel Quick Settings**:
  - Thêm icon thanh trượt (**Adjust**) ở góc dưới bên phải panel Quick Settings (cùng hàng với nút đóng panel), chạm để nhảy thẳng vào trang tùy biến Quick Settings và tự cập nhật lại panel ngay khi quay ra.
- **Đồng bộ icon Quick Settings với các màn hình khác**:
  - Cập nhật icon của **Plugins** (`blocks`), **App Store** (`download`), **Send file / File Transfer** (máy bay giấy), cùng **Browse Files**, **Library**, **Read Later**, **Reading Stats**, **Games**, **Apps**, **Settings** và **USB Drive** đồng nhất với Home Menu, Shelf và Transfer.
- **Hiển thị Nhiệt độ & Độ ẩm (SHT40)**:
  - Đọc cảm biến SHT40 tích hợp trên Sticky để hiển thị nhiệt độ (`°C`) và độ ẩm (`%`) trong ứng dụng **Clock** (cả đồng hồ số và đồng hồ kim, dọc/ngang) và trên tất cả **màn hình chờ (Sleep screens)** (bật/tắt tại **Cài đặt → Hiển thị**).
- **Kế thừa đầy đủ từ v2.0.9**:
  - Tùy biến Quick Settings tối đa 3 hàng (12 mục), thêm mục Home Menu & tối đa 4 lối tắt Game/App, sửa nhãn **BLUETOOTH** và **Screenshot**.

---

## English

### What's New in v2.0.10 (Beta):
- **Direct Adjust Button in Quick Settings**:
  - Added a sliders (**Adjust**) icon at the bottom-right of the Quick Settings panel (inline with the close grabber) to jump straight into Quick Settings customization and refresh the panel immediately on return.
- **Unified Quick Settings Icons**:
  - Synchronized icons for **Plugins**, **App Store**, **File Transfer** (paper-plane send icon), **Browse Files**, **Library**, **Read Later**, **Reading Stats**, **Games**, **Apps**, **Settings**, and **USB Drive** with the Home Menu, Shelf, and Transfer screens.
- **SHT40 Temperature & Humidity Display**:
  - Shows live ambient temperature (`°C`) and humidity (`%`) from Sticky's SHT40 sensor in the **Clock** app (digital and analog, portrait and landscape) and across all **Sleep screens** (configurable under **Settings → Display**).
- **Includes everything from v2.0.9**:
  - Up to 3-row / 12-tile Quick Settings customization with Home items and up to 4 pinned Game/App shortcuts, plus cleaned-up **BLUETOOTH** and **Screenshot** labels.
