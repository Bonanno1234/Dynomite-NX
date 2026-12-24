#!/usr/bin/env python3
"""
Direct Windows -> Nintendo Switch NRO Builder for Dynomite-NX
Invokes devkitA64 (aarch64-none-elf-g++), nacptool, and elf2nro directly without MSYS2.
"""
import os
import subprocess
import sys
from pathlib import Path

DEVKITPRO = Path(r"C:\devkitPro")
CXX = DEVKITPRO / "devkitA64" / "bin" / "aarch64-none-elf-g++.exe"
NACPTOOL = DEVKITPRO / "tools" / "bin" / "nacptool.exe"
ELF2NRO = DEVKITPRO / "tools" / "bin" / "elf2nro.exe"

PROJ_DIR = Path(__file__).resolve().parent
SRC_DIR = PROJ_DIR / "src"
BUILD_DIR = PROJ_DIR / "build"
OUT_NRO = PROJ_DIR / "SwitchRelease" / "switch" / "dynomite" / "Dynomite.nro"
ICON_JPG = PROJ_DIR / "switch_assets" / "icon.jpg"

SOURCES = [
    "gfx.cpp",
    "assets.cpp",
    "audio.cpp",
    "input.cpp",
    "game.cpp",
    "main.cpp",
]

CFLAGS = [
    "-O2",
    "-std=gnu++20",
    "-Wall",
    "-Wextra",
    "-Wno-unused-parameter",
    "-march=armv8-a+crc+crypto",
    "-mtune=cortex-a57",
    "-mtp=soft",
    "-fPIE",
    "-ffunction-sections",
    "-fdata-sections",
    "-D__SWITCH__",
    f"-I{DEVKITPRO / 'libnx' / 'include'}",
    f"-I{DEVKITPRO / 'portlibs' / 'switch' / 'include'}",
]

LDFLAGS = [
    f"-specs={DEVKITPRO / 'libnx' / 'switch.specs'}",
    "-march=armv8-a+crc+crypto",
    "-mtune=cortex-a57",
    "-mtp=soft",
    "-fPIE",
    "-Wl,--gc-sections",
    f"-L{DEVKITPRO / 'portlibs' / 'switch' / 'lib'}",
    f"-L{DEVKITPRO / 'libnx' / 'lib'}",
]

LIBS = [
    "-lEGL",
    "-lGLESv2",
    "-lglapi",
    "-ldrm_nouveau",
    "-lnx",
    "-lm",
]


def run(cmd):
    env = os.environ.copy()
    env["DEVKITPRO"] = "C:/devkitPro"
    print(">>", " ".join(str(x) for x in cmd))
    res = subprocess.run([str(x) for x in cmd], env=env)
    if res.returncode != 0:
        sys.exit(res.returncode)


def main():
    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    OUT_NRO.parent.mkdir(parents=True, exist_ok=True)

    objs = []
    for s in SOURCES:
        src_p = SRC_DIR / s
        obj_p = BUILD_DIR / (Path(s).stem + ".o")
        run([CXX, *CFLAGS, "-c", src_p, "-o", obj_p])
        objs.append(obj_p)

    elf_p = BUILD_DIR / "Dynomite.elf"
    run([CXX, *LDFLAGS, *objs, *LIBS, "-o", elf_p])

    nacp_p = BUILD_DIR / "Dynomite.nacp"
    run([NACPTOOL, "--create", "Dynomite! Deluxe", "PopCap / Bonano (Switch Port)", "1.0.0", nacp_p])

    nro_cmd = [ELF2NRO, elf_p, OUT_NRO, f"--nacp={nacp_p}"]
    if ICON_JPG.exists():
        nro_cmd.append(f"--icon={ICON_JPG}")
    run(nro_cmd)

    print(f"\n=== BUILD SUCCESS: {OUT_NRO} ({OUT_NRO.stat().st_size / 1024:.1f} KB) ===")


if __name__ == "__main__":
    main()
