[English](README.md) | **[Tiếng Việt](README_VI.md)**
<img width="1280" height="720" alt="2026122319190900" src="https://github.com/user-attachments/assets/45e97a1d-3992-4990-9b95-d507fd2141ea" />
# Dynomite-NX — Dynomite! Deluxe cho Nintendo Switch

Bản port engine gốc viết bằng **C++20 / OpenGL ES 2.0** cho tựa game kinh điển *Dynomite! Deluxe* (Bắn Trứng Khủng Long) của PopCap trên **Nintendo Switch** (Atmosphère homebrew), xây dựng trực tiếp trên `libnx`, `EGL/GLESv2`, `audout` và `hid`.

**Port bởi Bonano**

> **Lưu ý bản quyền:** Kho mã nguồn và các gói GitHub Releases này **không chứa bất kỳ tệp tài nguyên bản quyền nào của PopCap**. Bạn cần sở hữu bản *Dynomite! Deluxe* hợp pháp trên Steam/PC và tự đóng gói thư mục `data/` bằng script `tools/pack_assets.py` đi kèm.

---

## Tính năng nổi bật
<img width="1280" height="720" alt="2026122319193100" src="https://github.com/user-attachments/assets/f604b085-9398-4f98-9c64-a03f0f64c6fa" />
- **Đầy đủ 4 chế độ chơi gốc**:
  - **Endless Puzzle (Chơi Vô Tận)** — Sinh tồn trước tường trứng dâng liên tục và cẩn thận chim Whirley.
  - **Stomped Puzzle (Vượt 30 Màn)** — Toàn bộ 30 màn giải đố chính thức đọc trực tiếp từ `DEFAULT.EGG` + cơ chế Khủng Long Mẹ dậm chân.
  - **Fossil Challenge (Săn Hóa Thạch)** — Giải phóng 3 mảnh xương qua 15 bộ hóa thạch khủng long.
  - **Time Trial (Đua Thời Gian)** — Phá sạch toàn bộ hàng trứng nhanh nhất có thể để lập kỷ lục.
- **Đồ họa chuẩn bản PC**:
  - Giữ nguyên sprite, mặt nạ trong suốt, font bitmap PopCap, khung đá/nút đá, dây ná cao su và 20 cấp bậc khủng long (*Petrified* → *Lord of the Lizards*).
  - Mặc định **16:9 Toàn màn hình**, chuyển nhanh sang **4:3 Cổ điển** bất cứ lúc nào bằng nút **`-` (Minus)**.
- **Điều khiển tối ưu cho Nintendo Switch**:
  - **Màn hình cảm ứng (Handheld)**: Kéo ngón tay để ngắm, thả tay để bắn.
  - **Cả 2 cần Analog (Trái/Phải) & D-Pad**: Xoay ná ngắm bắn mượt mà.
  - **Cảm biến Gyro**: Hỗ trợ ngắm bằng con quay hồi chuyển đa tay cầm (bật/tắt trong Options).
  - **HD Rumble**: Rung phản hồi khi bắn, ăn combo và khi Khủng Long Mẹ dậm chân (bật/tắt trong Options).
- **Âm thanh & Lưu tiến độ**:
  - Hiệu ứng âm thanh 48 kHz stereo + nhạc nền IMA-ADPCM lặp mượt (`Amazonas.it` & `Omniphilia.it`).
  - Tự động lưu điểm cao (High Scores) và cài đặt ra thẻ nhớ SD (`sdmc:/switch/dynomite/save/`).
- **Sẵn sàng cho cộng đồng dịch thuật**:
  - Hỗ trợ nạp font UTF-8 tùy chọn (`data/vi_fonts.bin`) cho các bản dịch của cộng đồng.
<img width="1280" height="720" alt="2026122319194600" src="https://github.com/user-attachments/assets/2ad76459-5a9f-4ba0-89ee-ecfa48c427b1" />
---
<img width="1280" height="720" alt="2026122319055400" src="https://github.com/user-attachments/assets/f60dde36-93ae-466b-b420-f706af46f9db" />
## Bảng điều khiển

| Thao tác | Chức năng |
|---|---|
| **Cảm ứng (Touchscreen)** | Kéo để ngắm, thả tay để bắn |
| **Cần Trái / Cần Phải / D-Pad** | Xoay ná ngắm bắn / Di chuyển menu |
| **A / ZR / R** | Bắn trứng / Xác nhận |
| **B / X / ZL** | Đổi trứng hiện tại & trứng tiếp theo / Quay lại |
| **L d-pad / R d-pad** (tại Menu chính) | Đổi độ khó (`Easy` / `Normal` / `Hard`) |
| **Nút `+` (Plus)** | Mở Menu Tạm dừng (Pause) trong game |
| **Nút `-` (Minus)** | Chuyển nhanh tỷ lệ `16:9 Full` ↔ `4:3 Classic` |

---

## Hướng dẫn cài đặt chi tiết (dành cho người có game trên Steam / PC)

Bạn **không cần** cài `devkitPro` hay tự biên dịch mã nguồn. Chỉ cần tải gói phát hành sẵn và chạy script đóng gói tài nguyên từ bản *Dynomite! Deluxe* trên máy tính của bạn.

### Yêu cầu chuẩn bị
1. Máy Nintendo Switch đã hack chạy **Atmosphère** (hoặc giả lập Ryujinx / Sudachi / Eden / Citron).
2. Bản **Dynomite! Deluxe** hợp pháp cài sẵn trên Steam/PC.
3. **Python 3.9+** và **FFmpeg** cài trên máy tính (chỉ cần cài 1 lần để đóng gói `data/`).

---

### Bước 1: Tải bản phát hành mới nhất
1. Vào mục **[Releases](../../releases)** và tải:
   - `Dynomite-NX-v1.0-EN-GitHubRelease.zip` (chứa `Dynomite.nro` và `tools/pack_assets.py`).
   - *(Tùy chọn)* `Dynomite_Deluxe_EN_SDOnly_[010044594e4f4000][v0].nsp` nếu muốn cài icon game ra thẳng màn hình chính Switch (tự chạy Full RAM, không cần vào Homebrew Menu).
2. Giải nén file `.zip` ra một thư mục trên máy tính (ví dụ: `C:\Dynomite-NX\`).

---

### Bước 2: Cài thư viện Python & FFmpeg (chỉ làm 1 lần)

#### Trên Windows:
1. Tải và cài **Python 3** tại [python.org](https://www.python.org/downloads/) — **nhớ tích chọn ô "Add python.exe to PATH"** ở màn hình cài đặt đầu tiên!
2. Mở **Command Prompt (CMD)** hoặc **PowerShell** và cài 3 thư viện Python:
   ```cmd
   pip install pillow numpy scipy
   ```
3. Cài **FFmpeg** (để chuyển đổi âm thanh `.wav`/`.ogg`/`.it` sang định dạng Switch):
   ```cmd
   winget install Gyan.FFmpeg
   ```
   *(Đóng cửa sổ CMD rồi mở lại để Windows nhận lệnh `ffmpeg`.)*

#### Trên macOS / Linux:
```bash
# macOS (Homebrew)
brew install python ffmpeg
pip3 install pillow numpy scipy

# Ubuntu / Debian Linux
sudo apt update && sudo apt install -y python3 python3-pip ffmpeg
pip3 install pillow numpy scipy
```

---

### Bước 3: Tìm thư mục game Steam & Đóng gói `data/`
1. Mở Steam → chuột phải vào **Dynomite Deluxe** → **Manage (Quản lý)** → **Browse local files (Duyệt tệp cục bộ)**.
   - Đường dẫn Steam mặc định trên Windows thường là:
     `C:\Program Files (x86)\Steam\steamapps\common\Dynomite Deluxe`
   - Kiểm tra bên trong thư mục đó có đủ `Images/`, `sounds/`, `music/` và `DEFAULT.EGG`.
2. Mở CMD/Terminal ngay trong thư mục `Dynomite-NX` vừa giải nén và chạy lệnh sau (**giữ nguyên dấu ngoặc kép `"..."`** quanh đường dẫn):
   ```cmd
   python tools/pack_assets.py "C:\Program Files (x86)\Steam\steamapps\common\Dynomite Deluxe"
   ```
3. Chờ khoảng 10–20 giây. Sau khi chạy xong, thư mục `data/` sẽ được tạo tại `SwitchRelease/switch/dynomite/data/`.

---

### Bước 4: Chép vào thẻ nhớ Switch & Mở game
Chép `Dynomite.nro` và thư mục `data/` vừa tạo vào thẻ nhớ SD của Switch theo **đúng cấu trúc sau**:

```text
sdmc:/
└── switch/
    └── dynomite/
        ├── Dynomite.nro
        └── data/
            ├── sprites.pak
            ├── fonts.bin
            ├── levels.bin
            ├── strings.txt
            ├── sfx/
            │   └── (44 file .wav)
            └── music/
                ├── Amazonas.adp
                └── Omniphilia.adp
```

- **Cách A — Mở qua Homebrew Menu (`.nro`)**: Trên Home Menu Switch, **giữ nút `R`** khi bấm mở một game bất kỳ để vào Homebrew Menu ở chế độ **Title Takeover (Full RAM)** → chọn **Dynomite! Deluxe**. *(Không mở qua Album Applet Mode.)*
- **Cách B — Cài thẳng ra Home Menu (`.nsp`, khuyên dùng)**: Cài file `Dynomite_Deluxe_EN_SDOnly_[010044594e4f4000][v0].nsp` bằng **DBI / Tinfoil / Awoo Installer**, đảm bảo đã chép thư mục `data/` vào `sdmc:/switch/dynomite/data/`, rồi mở trực tiếp icon game từ Home Menu (tự chạy Full RAM).

---

## Lỗi thường gặp & Cách tự sửa (Troubleshooting)

### 1. `'python' is not recognized as an internal or external command` (Windows)
- **Nguyên nhân:** Chưa cài Python hoặc quên tích *Add Python to PATH*.
- **Cách sửa:** Thử đổi `python` thành `py` (`py tools/pack_assets.py "..."`). Nếu vẫn báo lỗi, cài lại Python từ [python.org](https://www.python.org/downloads/) và nhớ tích **"Add python.exe to PATH"**, sau đó mở lại CMD.

### 2. `ModuleNotFoundError: No module named 'PIL'` (hoặc `'numpy'` / `'scipy'`)
- **Nguyên nhân:** Chưa cài đủ thư viện Python.
- **Cách sửa:** Chạy `pip install pillow numpy scipy` (hoặc `python -m pip install pillow numpy scipy`).

### 3. `FileNotFoundError` / không tìm thấy `ffmpeg` khi đóng gói âm thanh
- **Nguyên nhân:** Chưa cài `ffmpeg` hoặc chưa mở lại CMD sau khi cài.
- **Cách sửa:** Chạy `winget install Gyan.FFmpeg`, **đóng rồi mở lại CMD**, gõ thử `ffmpeg -version`. Khi đã hiện phiên bản thì chạy lại `pack_assets.py`.

### 4. Báo thiếu `Images/` hoặc `DEFAULT.EGG`
- **Nguyên nhân:** Trỏ sai thư mục game hoặc quên bọc dấu ngoặc kép `"..."` quanh đường dẫn có dấu cách (`Dynomite Deluxe`).
- **Cách sửa:** Bọc đường dẫn trong `"..."` và trỏ đúng vào thư mục chứa `Dynomite.exe`, `DEFAULT.EGG`, `Images/`, `sounds/`, `music/`.

### 5. Màn hình đen, đứng máy hoặc văng ra Homebrew Menu trên Switch
- **Nguyên nhân 1 (hay gặp nhất):** Mở `.nro` qua **Album (Applet Mode)** thay vì Full RAM.
  - **Cách sửa:** Giữ nút **`R`** khi bấm vào một game bất kỳ trên Home Menu để vào Homebrew Menu chế độ Full RAM.
- **Nguyên nhân 2:** Đặt sai vị trí thư mục `data/`.
  - **Cách sửa:** Kiểm tra đúng đường dẫn `sdmc:/switch/dynomite/data/sprites.pak` (tránh bị lồng nhầm thành `data/data/sprites.pak`).
- **Nguyên nhân 3:** Lỗi thẻ nhớ exFAT — nên dùng thẻ SD định dạng **FAT32** cho homebrew Switch.

### 6. Cài file `.nsp` báo `"Unable to start software"`
- **Nguyên nhân:** Máy Switch chưa cài hoặc chưa cập nhật **sys-patch / sigpatches** tương thích với Firmware hiện tại (ví dụ FW 20–23.0.0) trên Atmosphère.
- **Cách sửa:** Cập nhật **sys-patch** (hoặc sigpatches) khớp với phiên bản Atmosphère/FW của máy, gỡ bản `.nsp` cũ rồi cài lại. Hoặc mở game bằng file `.nro` qua Homebrew Menu (Full RAM).

### 7. Vào game có hình nhưng mất tiếng / mất nhạc nền
- **Nguyên nhân:** `ffmpeg` bị thiếu khi chạy `pack_assets.py` khiến thư mục `sfx/` hoặc `music/` bị trống.
- **Cách sửa:** Kiểm tra `sdmc:/switch/dynomite/data/sfx/` (phải có 44 file `.wav`) và `data/music/` (phải có `Amazonas.adp` và `Omniphilia.adp`). Cài `ffmpeg`, chạy lại `pack_assets.py`, chép lại `data/` và kiểm tra âm lượng trong mục **Options** của game.

### 8. Gyro bị nhạy quá hoặc hơi trôi tâm
- **Cách sửa:** Giữ máy/tay cầm đứng yên 1 giây khi bật Gyro, hoặc tắt **Gyro Aim: OFF** trong **Options** để ngắm hoàn toàn bằng Cần Trái/Phải, D-Pad hoặc Cảm ứng.

### 9. Muốn đổi giữa màn hình rộng 16:9 và 4:3 cổ điển?
- **Cách sửa:** Nhấn nút **`-` (Minus)** bất kỳ lúc nào hoặc chỉnh **Screen: 16:9 Full / 4:3 Classic** trong **Options**.

### 10. Chạy trên giả lập (Ryujinx / Sudachi / Eden / Citron)
- **Cách sửa:** Chép nguyên thư mục `switch/dynomite/` (gồm cả `Dynomite.nro` và `data/`) vào thư mục thẻ SD ảo của giả lập (`sdcard/switch/dynomite/`), sau đó mở trực tiếp `Dynomite.nro` (hoặc cài file `.nsp` vào giả lập).

---

## Tự biên dịch từ mã nguồn (Dành cho lập trình viên)

### Yêu cầu
- [devkitPro](https://devkitpro.org/) đã cài đủ gói Switch:
  ```bash
  dkp-pacman -S switch-dev switch-mesa switch-glad switch-libdrm_nouveau switch-tools
  ```
- Python 3.9+

### Biên dịch
```bash
# Linux / macOS
export DEVKITPRO=/opt/devkitpro
python3 build_switch.py

# Windows (CMD)
set DEVKITPRO=C:/devkitPro
python build_switch.py
```
File `Dynomite.nro` xuất ra tại `SwitchRelease/switch/dynomite/Dynomite.nro`.

---

## Credit & Miễn trừ trách nhiệm

- **Nintendo Switch Port**: **Bonano**
- *Dynomite! Deluxe* thuộc bản quyền © PopCap Games / Electronic Arts. Đây là bản port phi thương mại do fan thực hiện cho mục đích học tập và lưu giữ game cổ điển, không phân phối bất kỳ tài nguyên bản quyền nào.
