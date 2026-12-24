**[English](README.md)** | [Tiếng Việt](README_VI.md)
<img width="1280" height="720" alt="dino" src="https://github.com/user-attachments/assets/3656c6e1-ba42-424d-9199-e713c55393b3" />

# Dynomite-NX — Dynomite! Deluxe for Nintendo Switch

A native **C++20 / OpenGL ES 2.0** engine port of PopCap's classic *Dynomite! Deluxe* for **Nintendo Switch** (Atmosphère homebrew), built directly on `libnx`, `EGL/GLESv2`, `audout`, and `hid`.

**Port by Bonano**

> **Legal Notice:** This repository and its GitHub Releases contain **no copyrighted game assets**. You must own a legal PC/Steam copy of *Dynomite! Deluxe* and generate your own `data/` folder using the included `tools/pack_assets.py` script.

---

## Features
<img width="1280" height="720" alt="2026122319122500" src="https://github.com/user-attachments/assets/4a576954-9d1b-4d71-903e-abb4a58511b4" />
- **All 4 Official Game Modes**:
  - **Endless Puzzle** — Survive rising walls of eggs and watch out for Whirley!
  - **Stomped Puzzle** — All 30 official puzzles parsed directly from `DEFAULT.EGG` + Mama Dino stomp mechanic.
  - **Fossil Challenge** — Free 3 bone fragments across 15 dinosaur fossils.
  - **Time Trial** — Clear all rows as fast as possible to beat your best time.
- **Authentic PC Presentation**:
  - Original sprites, alpha masks, PopCap bitmap fonts, stone dialogs/buttons, slingshot rubber bands, and 20 dinosaur ranks (*Petrified* → *Lord of the Lizards*).
  - **16:9 Fullscreen** default with instant **4:3 Classic** toggle (`-` Minus button).
- **Native Nintendo Switch Controls**:
  - **Touchscreen (Handheld)**: Drag to aim, release to shoot.
  - **Dual Analog Sticks & D-Pad**: Smooth slingshot aiming with either Left or Right Stick.
  - **Gyro Aiming**: Responsive multi-controller six-axis gyro aiming (toggleable in Options).
  - **HD Rumble**: Tactile feedback on shots, combos, and stomps (toggleable in Options).
- **Audio & Persistent Saves**:
  - 48 kHz stereo SFX + IMA-ADPCM looping background music (`Amazonas.it` & `Omniphilia.it`).
  - High scores & settings saved automatically to your SD card.
- **Community Localization Ready**:
  - Supports optional UTF-8 bitmap font overrides (`data/vi_fonts.bin`) for fan translations.

---
<img width="1280" height="720" alt="2026122319055400" src="https://github.com/user-attachments/assets/a8aa19f0-15c1-49c0-8055-af1dca2f7c95" />
## Controls

| Input | Action |
|---|---|
| **Touchscreen** | Drag to aim, release to shoot |
| **Left Stick / Right Stick / D-Pad** | Aim slingshot / Navigate menus |
| **A / ZR / R** | Fire egg / Confirm |
| **B / X / ZL** | Swap current & next egg / Back |
| **L D-pad / R D-pad** (Main Menu) | Change difficulty (`Easy` / `Normal` / `Hard`) |
| **Plus (`+`)** | Open Pause Menu (in-game) |
| **Minus (`-`)** | Toggle `16:9 Full` ↔ `4:3 Classic` |

---

## Complete Installation Guide (For Steam / PC Owners)

You do **not** need `devkitPro` or any compiler to play. Just download the pre-built release and pack assets from your own Steam/PC copy of *Dynomite! Deluxe*.

### Requirements
1. A hacked Nintendo Switch running **Atmosphère** (or a Switch emulator such as Ryujinx / Sudachi / Eden / Citron).
2. A legal PC/Steam copy of **Dynomite! Deluxe** installed on your computer.
3. **Python 3.9+** and **FFmpeg** installed on your PC (one-time setup to pack game assets).

---

### Step 1: Download the Latest Release
1. Go to the **[Releases](https://www.google.com/search?q=..%2F..%2Freleases)** page and download `Dynomite-NX-v1.0-EN-GitHubRelease.zip`.
2. Extract the ZIP to a folder on your PC (e.g., `C:\Dynomite-NX\`). Inside you will see:
   - `switch/dynomite/Dynomite.nro`
   - `tools/pack_assets.py`

---

### Step 2: Install Python Dependencies & FFmpeg (One-Time Setup)

#### On Windows:
1. Install **Python 3** from [python.org](https://www.google.com/search?q=https%3A%2F%2Fwww.python.org%2Fdownloads%2F) — **make sure to check "Add python.exe to PATH"** during installation!
2. Open **Command Prompt (CMD)** or **PowerShell** and install the required Python packages:
   ```cmd
   pip install pillow numpy scipy
   ```
3. Install **FFmpeg** (used to convert the game's `.wav`/`.ogg`/`.it` audio for Switch):
   ```cmd
   winget install Gyan.FFmpeg
   ```
   *(Close and reopen CMD after installing FFmpeg so `ffmpeg` is recognized in PATH.)*

#### On macOS / Linux:
```bash
# macOS (Homebrew)
brew install python ffmpeg
pip3 install pillow numpy scipy

# Ubuntu / Debian Linux
sudo apt update && sudo apt install -y python3 python3-pip ffmpeg
pip3 install pillow numpy scipy
```

---

### Step 3: Locate Your Steam Game Folder & Pack Assets
1. In Steam, right-click **Dynomite Deluxe** → **Manage** → **Browse local files**.
   - Default Windows Steam path is usually:
     `C:\Program Files (x86)\Steam\steamapps\common\Dynomite Deluxe`
   - Verify this folder contains `Images/`, `sounds/`, `music/`, and `DEFAULT.EGG`.
2. Open CMD/Terminal inside your extracted `Dynomite-NX` folder and run (keep the quotes `"..."` around the path!):
   ```cmd
   python tools/pack_assets.py "C:\Program Files (x86)\Steam\steamapps\common\Dynomite Deluxe"
   ```
3. Wait ~10–20 seconds. When finished, a `data/` folder will be created at:
   `SwitchRelease/switch/dynomite/data/` (or specify a custom output folder as a 2nd argument: `python tools/pack_assets.py "<steam_path>" "<output_data_dir>"`).

---

### Step 4: Copy Files to Your Nintendo Switch SD Card
Copy `Dynomite.nro` and the generated `data/` folder to your Switch SD card so the structure looks **exactly** like this:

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
            │   └── (44 .wav files)
            └── music/
                ├── Amazonas.adp
                └── Omniphilia.adp
```

---

### Step 5: Launch on Nintendo Switch (Important: Full RAM Mode!)
1. On your Switch Home Menu, **hold the `R` button** while launching any installed game/title to open the **Homebrew Menu in Title Takeover (Full RAM) mode**.
   - **Do NOT launch via Album (Applet Mode)** — Applet Mode has limited memory and may cause crashes or black screens.
2. Select **Dynomite! Deluxe** and enjoy!

---

## Troubleshooting & Common Errors

### 1. `'python' is not recognized as an internal or external command` (Windows)
- **Cause:** Python is not installed, or "Add Python to PATH" was unchecked during setup.
- **Fix:** Try running `py tools/pack_assets.py "..."` instead of `python`. If that also fails, reinstall Python from [python.org](https://www.google.com/search?q=https%3A%2F%2Fwww.python.org%2Fdownloads%2F) and check **"Add python.exe to PATH"**, then reopen CMD.

### 2. `ModuleNotFoundError: No module named 'PIL'` (or `'numpy'` / `'scipy'`)
- **Cause:** Required Python libraries are not installed.
- **Fix:** Run:
  ```cmd
  pip install pillow numpy scipy
  ```
  If you have multiple Python versions, run `python -m pip install pillow numpy scipy`.

### 3. `FileNotFoundError` / `ffmpeg not found` while packing audio
- **Cause:** `ffmpeg` is not installed or not in your system `PATH`.
- **Fix:**
  1. Run `winget install Gyan.FFmpeg` (Windows), `brew install ffmpeg` (macOS), or `sudo apt install ffmpeg` (Linux).
  2. **Close and reopen** your terminal window.
  3. Test by typing `ffmpeg -version`. Once it prints version info, re-run `pack_assets.py`.

### 4. `FileNotFoundError` / Missing `Images/` or `DEFAULT.EGG`
- **Cause:** The game folder path is wrong, or spaces in `Dynomite Deluxe` broke the command because quotes were omitted.
- **Fix:**
  - Always wrap the path in double quotes `"..."`:
    `python tools/pack_assets.py "C:\Program Files (x86)\Steam\steamapps\common\Dynomite Deluxe"`
  - Make sure you point directly to the `Dynomite Deluxe` folder (the one containing `Dynomite.exe`, `DEFAULT.EGG`, `Images/`, `sounds/`, `music/`).

### 5. Black Screen, Freeze, or Instant Crash Back to Homebrew Menu on Switch
- **Cause A (Most Common):** Launched from **Album (Applet Mode)** instead of Full RAM mode.
  - **Fix:** Hold **`R`** while opening any installed game on the Home Menu to enter Homebrew Menu with Full RAM.
- **Cause B:** Missing or misplaced `data/` folder.
  - **Fix:** Double-check that `sprites.pak` is at `sdmc:/switch/dynomite/data/sprites.pak` — **not** `data/data/sprites.pak` and **not** directly in `sdmc:/switch/data/`.
- **Cause C:** SD card corruption or exFAT file errors.
  - **Fix:** Re-copy the `switch/dynomite/` folder (FAT32-formatted SD cards are strongly recommended for Switch homebrew).

### 6. Game Launches, Graphics Work, But No Sound or No Music
- **Cause:** `ffmpeg` failed or was skipped during asset packing, leaving `data/sfx/` or `data/music/` empty.
- **Fix:** Check `sdmc:/switch/dynomite/data/sfx/` (should have 44 `.wav` files) and `data/music/` (should have `Amazonas.adp` and `Omniphilia.adp`). Verify `ffmpeg -version` works on PC, re-run `pack_assets.py`, and re-copy `data/`. Also check **Music Vol** and **SFX Vol** inside the in-game **Options** menu.

### 7. Gyro Aiming Feels Too Sensitive or Drifts
- **Fix:** Keep your Switch/controller steady for 1 second when toggling Gyro Aim on, or turn **Gyro Aim: OFF** in **Options** to aim purely with Left/Right Analog Sticks, D-Pad, or Touchscreen.

### 8. How to Switch Between 16:9 Widescreen and 4:3 Classic?
- **Fix:** Press the **`-` (Minus)** button at any time, or change **Screen: 16:9 Full / 4:3 Classic** in **Options**.

### 9. How to Open the Pause Menu During Gameplay?
- **Fix:** Press **`+` (Plus)** while playing to open the Pause Menu (Resume, Restart, Options, Main Menu).

### 10. Emulator Issues (Ryujinx / Sudachi / Eden / Citron)
- **Fix:** Place `switch/dynomite/` (containing both `Dynomite.nro` and `data/`) inside your emulator's virtual SD card folder (e.g., `sdcard/switch/dynomite/`), then open `Dynomite.nro` directly from that path so the game can find `./data/`.

---

## Building from Source (Developers)

### Prerequisites
- [devkitPro](https://www.google.com/search?q=https%3A%2F%2Fdevkitpro.org%2F) with Nintendo Switch packages installed:
  ```bash
  dkp-pacman -S switch-dev switch-mesa switch-glad switch-libdrm_nouveau switch-tools
  ```
- Python 3.9+

### Compile
```bash
# Linux / macOS
export DEVKITPRO=/opt/devkitpro
python3 build_switch.py

# Windows (CMD)
set DEVKITPRO=C:/devkitPro
python build_switch.py
```
The compiled binary is written to `SwitchRelease/switch/dynomite/Dynomite.nro`.

### Common Build Errors
- **`aarch64-none-elf-g++ not found`:** Ensure `DEVKITPRO` is set correctly (e.g., `C:/devkitPro` on Windows or `/opt/devkitpro` on Linux/macOS) and `devkitA64` is installed.
- **`fatal error: GLES2/gl2.h: No such file or directory`:** Install `switch-mesa` and `switch-glad` via `dkp-pacman`.

---

## Credits & Disclaimer

- **Nintendo Switch Port**: **Bonano**
- *Dynomite! Deluxe* is © PopCap Games / Electronic Arts. This is an unofficial, non-commercial fan port created for educational and preservation purposes. No copyrighted assets are distributed in this repository.
