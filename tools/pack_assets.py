import sys
#!/usr/bin/env python3
"""
Dynomite! Deluxe -> Nintendo Switch Asset Packer
Reads original Steam assets from E:\SteamLibrary\steamapps\common\Dynomite Deluxe
and produces fast, hardware-ready Switch assets in SwitchRelease/switch/dynomite/data/
"""
import os
import re
import struct
import subprocess
import wave
import xml.etree.ElementTree as ET
from pathlib import Path
import numpy as np
from PIL import Image

STEAM_DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(os.environ.get("DYNOMITE_DIR", "."))
PROJ_DIR = STEAM_DIR / "Dynomite-NX"
OUT_DATA = PROJ_DIR / "SwitchRelease" / "switch" / "dynomite" / "data"
FFMPEG = r"C:\Program Files\ImageMagick-7.1.1-Q16-HDRI\ffmpeg.exe"


def rle4_encode(rgba_bytes: bytes) -> bytes:
    """Fast 4-byte pixel PackBits RLE for RGBA32 textures."""
    pixels = np.frombuffer(rgba_bytes, dtype=np.uint32)
    n = len(pixels)
    out = bytearray()
    i = 0
    while i < n:
        # Check for run of identical pixels (min 3)
        run = 1
        p0 = pixels[i]
        while i + run < n and run < 128 and pixels[i + run] == p0:
            run += 1
        if run >= 3:
            out.append(0x80 | (run - 1))
            out.extend(struct.pack("<I", int(p0)))
            i += run
        else:
            start = i
            lit = 0
            while i < n and lit < 128:
                # Stop literal run if next 3 pixels match
                if i + 2 < n and pixels[i] == pixels[i + 1] == pixels[i + 2]:
                    break
                i += 1
                lit += 1
            out.append(lit - 1)
            out.extend(pixels[start:start + lit].tobytes())
    return bytes(out)


def load_popcap_image(img_path: Path, mask_path: Path | None) -> tuple[int, int, bytes]:
    im = Image.open(img_path).convert("RGBA")
    arr = np.array(im, dtype=np.uint8)
    if mask_path is not None and mask_path.exists():
        m = Image.open(mask_path).convert("L")
        if m.size != im.size:
            m = m.resize(im.size, Image.Resampling.BILINEAR)
        m_arr = np.array(m, dtype=np.uint8)
        # Clean JPEG compression noise on alpha masks
        if mask_path.suffix.lower() in (".jpg", ".jpeg"):
            m_arr = np.where(m_arr < 12, 0, m_arr).astype(np.uint8)
            m_arr = np.where(m_arr > 245, 255, m_arr).astype(np.uint8)
        arr[:, :, 3] = m_arr
    return im.size[0], im.size[1], arr.tobytes()


def pack_sprites():
    print("[1/5] Packing sprites + alpha masks into sprites.pak ...")
    img_dir = STEAM_DIR / "Images"
    fossils_dir = img_dir / "Fossils"

    # Gather all primary images (skip _prefix and _suffix masks)
    entries = []  # (key_name, img_path, mask_path)

    all_main = {f.name.lower(): f for f in img_dir.iterdir() if f.is_file()}
    for fname_l, fpath in sorted(all_main.items()):
        if fname_l.startswith("_"):
            continue
        stem = fpath.stem
        # Find matching _mask file
        mask_path = None
        for ext in (".gif", ".jpg", ".png"):
            cand = f"_{stem.lower()}{ext}"
            if cand in all_main:
                mask_path = all_main[cand]
                break
        key = stem.lower()
        entries.append((key, fpath, mask_path))

    all_fos = {f.name.lower(): f for f in fossils_dir.iterdir() if f.is_file()}
    for fname_l, fpath in sorted(all_fos.items()):
        if fname_l.startswith("_") or fpath.stem.endswith("_"):
            continue
        stem = fpath.stem
        mask_path = None
        for cand_name in (f"{stem.lower()}_.gif", f"_{stem.lower()}.gif", f"{stem.lower()}_.jpg"):
            if cand_name in all_fos:
                mask_path = all_fos[cand_name]
                break
        key = f"fossils/{stem.lower()}"
        entries.append((key, fpath, mask_path))

    # Deduplicate by key (prefer .png > .gif > .jpg)
    dedup = {}
    prio = {".png": 3, ".gif": 2, ".jpg": 1, ".jpeg": 1}
    for key, fpath, mask_path in entries:
        p = prio.get(fpath.suffix.lower(), 0)
        if key not in dedup or p > dedup[key][3]:
            dedup[key] = (key, fpath, mask_path, p)

    records = []
    blob = bytearray()
    total_raw = 0
    for key in sorted(dedup.keys()):
        _, fpath, mask_path, _ = dedup[key]
        w, h, rgba = load_popcap_image(fpath, mask_path)
        comp = rle4_encode(rgba)
        off = len(blob)
        blob.extend(comp)
        total_raw += len(rgba)
        records.append((key, w, h, off, len(comp), len(rgba)))

    pak_path = OUT_DATA / "sprites.pak"
    # Header: magic(4) + count(u32) + count * (name[48] + w(u16) + h(u16) + off(u32) + comp(u32) + raw(u32))
    header_size = 8 + len(records) * 64
    with open(pak_path, "wb") as f:
        f.write(b"DPK1")
        f.write(struct.pack("<I", len(records)))
        for key, w, h, off, csz, rsz in records:
            nb = key.encode("ascii")[:47].ljust(48, b"\x00")
            f.write(nb)
            f.write(struct.pack("<HHIII", w, h, header_size + off, csz, rsz))
        f.write(blob)

    print(f"    Packed {len(records)} sprites: raw={total_raw/1048576:.2f} MB -> pak={pak_path.stat().st_size/1048576:.2f} MB")

    # Also build 256x256 Switch NRO icon from title.jpg
    icon_out = PROJ_DIR / "switch_assets" / "icon.jpg"
    icon_out.parent.mkdir(parents=True, exist_ok=True)
    tit = Image.open(img_dir / "title.jpg").convert("RGB")
    # Center-crop square 480x480 then resize to 256x256
    w, h = tit.size
    left = (w - h) // 2
    sq = tit.crop((left, 0, left + h, h)).resize((256, 256), Image.Resampling.LANCZOS)
    if not icon_out.exists():
        sq.save(icon_out, "JPEG", quality=92)
    print(f"    Created Switch icon: {icon_out}")


def parse_popcap_font(txt_path: Path) -> dict:
    text = txt_path.read_text(encoding="latin1")
    lines = [ln for ln in text.splitlines() if not ln.lstrip().startswith("#")]
    clean = "\n".join(lines)

    # Exact PopCap SexyAppFramework CharList tokenizer: handles both 'X', '\'', and "'"
    chars = []
    m_ch = re.search(r"Define\s+CharList\s*\((.*?)\)\s*;", clean, re.S | re.I)
    if m_ch:
        s = m_ch.group(1)
        i = 0
        n_s = len(s)
        while i < n_s:
            if s[i] in ("'", '"'):
                quote = s[i]
                i += 1
                if i < n_s and s[i] == "\\" and i + 1 < n_s:
                    ch_val = ord(s[i + 1])
                    i += 2
                elif i < n_s:
                    ch_val = ord(s[i])
                    i += 1
                else:
                    break
                while i < n_s and s[i] != quote:
                    i += 1
                if i < n_s and s[i] == quote:
                    i += 1
                chars.append(ch_val)
            else:
                i += 1

    widths = []
    m_w = re.search(r"Define\s+WidthList\s*\((.*?)\)\s*;", clean, re.S | re.I)
    if m_w:
        widths = [int(x) for x in re.findall(r"-?\d+", m_w.group(1))]

    rects = []
    m_r = re.search(r"Define\s+RectList\s*\((.*?)\)\s*;", clean, re.S | re.I)
    if m_r:
        for rx, ry, rw, rh in re.findall(r"\(\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*\)", m_r.group(1)):
            rects.append((int(rx), int(ry), int(rw), int(rh)))

    print(f"    [FONT] {txt_path.name:20s} chars={len(chars):2d} widths={len(widths):2d} rects={len(rects):2d}")

    m_img = re.search(r"LayerSetImage\s+\w+\s+['\"]([^'\"]+)['\"]", clean, re.I)
    img_key = Path(m_img.group(1)).stem.lower() if m_img else txt_path.stem.lower()

    m_asc = re.search(r"LayerSetAscent\s+\w+\s+(\d+)", clean, re.I)
    ascent = int(m_asc.group(1)) if m_asc else 16

    m_sp = re.search(r"LayerSetCharWidths\s+\w+\s+\(\s*' '\s*\)\s*\(\s*(\d+)\s*\)", clean, re.I)
    space_w = int(m_sp.group(1)) if m_sp else 8

    uppercase_only = bool(re.search(r"SetCharMap\s+Lowercase\s+Uppercase", clean, re.I))

    glyphs = {}
    n = min(len(chars), len(widths), len(rects))
    for i in range(n):
        c = chars[i]
        if 0 <= c < 128:
            rx, ry, rw, rh = rects[i]
            glyphs[c] = (rx, ry, rw, rh, widths[i])

    return {
        "name": txt_path.stem.lower(),
        "image": img_key,
        "ascent": ascent,
        "space_w": space_w,
        "uppercase_only": 1 if uppercase_only else 0,
        "glyphs": glyphs,
    }


def pack_fonts():
    print("[2/5] Packing PopCap ImageFonts into fonts.bin ...")
    data_dir = STEAM_DIR / "data"
    fonts = []
    for p in sorted(data_dir.glob("*.txt")):
        finfo = parse_popcap_font(p)
        if finfo["glyphs"]:
            fonts.append(finfo)
            print(f"    Font {finfo['name']:18s} -> img={finfo['image']:16s} glyphs={len(finfo['glyphs']):2d} asc={finfo['ascent']}")

    out_path = OUT_DATA / "fonts.bin"
    with open(out_path, "wb") as f:
        f.write(b"DFN1")
        f.write(struct.pack("<I", len(fonts)))
        for fn in fonts:
            f.write(fn["name"].encode("ascii")[:31].ljust(32, b"\x00"))
            f.write(fn["image"].encode("ascii")[:31].ljust(32, b"\x00"))
            f.write(struct.pack("<HHHH", fn["ascent"], fn["space_w"], fn["uppercase_only"], len(fn["glyphs"])))
            for ch, (rx, ry, rw, rh, adv) in sorted(fn["glyphs"].items()):
                f.write(struct.pack("<Bhhhhh", ch, rx, ry, rw, rh, adv))


def pack_levels():
    print("[3/5] Packing 30 official Stomped levels from DEFAULT.EGG into levels.bin ...")
    egg = (STEAM_DIR / "DEFAULT.EGG").read_bytes()
    matches = list(re.finditer(rb"([A-Za-z][A-Za-z0-9 '\!\?\-\.\,\(\)]{2,40})\x00", egg[45816:]))
    levels = []
    for m in matches:
        off = 45816 + m.start()
        slen = struct.unpack("<I", egg[off - 4 : off])[0]
        if slen == len(m.group(1)) + 1:
            name = m.group(1).decode("ascii")
            # Mama anger limit / rows info in pre-header
            shots_per_stomp = struct.unpack("<I", egg[off - 12 : off - 8])[0]
            if shots_per_stomp < 3 or shots_per_stomp > 30:
                shots_per_stomp = 10
            p = off + slen
            # Shot queue (256 bytes, 0x14 = end)
            queue = [b for b in egg[p : p + 256] if b != 0x14 and b < 20]
            # Grid 15x10 (400 bytes stride per row, int32 per col)
            grid = bytearray(15 * 10)
            for r in range(15):
                for c in range(10):
                    v = struct.unpack("<I", egg[p + 516 + r * 400 + c * 4 : p + 516 + r * 400 + c * 4 + 4])[0]
                    egg_id = v & 0xFF
                    if egg_id > 20:
                        egg_id = 0
                    grid[r * 10 + c] = egg_id
            levels.append((name, shots_per_stomp, queue, bytes(grid)))

    out_path = OUT_DATA / "levels.bin"
    with open(out_path, "wb") as f:
        f.write(b"DLV1")
        f.write(struct.pack("<I", len(levels)))
        for name, shots, queue, grid in levels:
            f.write(name.encode("ascii")[:47].ljust(48, b"\x00"))
            f.write(struct.pack("<HH", shots, len(queue)))
            q_pad = bytes(queue[:64]).ljust(64, b"\x14")
            f.write(q_pad)
            f.write(grid)  # 150 bytes (15x10)
    print(f"    Packed {len(levels)} official Stomped levels -> {out_path.stat().st_size} bytes")


def pack_strings():
    print("[4/5] Extracting strings from properties/default.xml ...")
    xml_text = (STEAM_DIR / "properties" / "default.xml").read_text(encoding="latin1")
    xml_text = xml_text.replace("&cr;", "\\n")
    root = ET.fromstring(xml_text)
    lines = []
    for elem in root:
        if elem.tag == "String" and "id" in elem.attrib:
            val = (elem.text or "").replace("\r", "").replace("\n", "\\n")
            lines.append(f"{elem.attrib['id']}={val}")
        elif elem.tag == "StringArray" and "id" in elem.attrib:
            arr_id = elem.attrib["id"]
            for idx, child in enumerate(elem):
                val = (child.text or "").replace("\r", "").replace("\n", "\\n")
                lines.append(f"{arr_id}[{idx}]={val}")
    out_path = OUT_DATA / "strings.txt"
    out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"    Extracted {len(lines)} strings -> strings.txt")


# IMA-ADPCM encoder (stereo, 4-bit nibbles, standard IMA step table)
IMA_STEP_TABLE = [
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31,
    34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
    157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024,
    3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
]
IMA_INDEX_TABLE = [-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8]


def encode_ima_adpcm_stereo(pcm_s16le: bytes, out_path: Path):
    """Encode 48kHz stereo S16LE PCM into simple custom DADP (4-bit IMA-ADPCM) stream."""
    samples = np.frombuffer(pcm_s16le, dtype=np.int16).reshape(-1, 2)
    n_frames = len(samples)
    out = bytearray()
    out.extend(b"DADP")
    out.extend(struct.pack("<III", 48000, 2, n_frames))

    pred = [0, 0]
    idx = [0, 0]
    # Pack 1 byte per stereo frame: low nibble = L, high nibble = R
    nibbles = bytearray(n_frames)
    step_tbl = IMA_STEP_TABLE
    idx_tbl = IMA_INDEX_TABLE
    sL = samples[:, 0].tolist()
    sR = samples[:, 1].tolist()

    pL, pR = 0, 0
    iL, iR = 0, 0
    for k in range(n_frames):
        # Left
        step = step_tbl[iL]
        diff = sL[k] - pL
        codeL = 0
        if diff < 0:
            codeL = 8
            diff = -diff
        delta = step >> 3
        if diff >= step:
            codeL |= 4
            diff -= step
            delta += step
        if diff >= (step >> 1):
            codeL |= 2
            diff -= (step >> 1)
            delta += (step >> 1)
        if diff >= (step >> 2):
            codeL |= 1
            delta += (step >> 2)
        pL = pL - delta if (codeL & 8) else pL + delta
        if pL > 32767: pL = 32767
        elif pL < -32768: pL = -32768
        iL += idx_tbl[codeL]
        if iL < 0: iL = 0
        elif iL > 88: iL = 88

        # Right
        step = step_tbl[iR]
        diff = sR[k] - pR
        codeR = 0
        if diff < 0:
            codeR = 8
            diff = -diff
        delta = step >> 3
        if diff >= step:
            codeR |= 4
            diff -= step
            delta += step
        if diff >= (step >> 1):
            codeR |= 2
            diff -= (step >> 1)
            delta += (step >> 1)
        if diff >= (step >> 2):
            codeR |= 1
            delta += (step >> 2)
        pR = pR - delta if (codeR & 8) else pR + delta
        if pR > 32767: pR = 32767
        elif pR < -32768: pR = -32768
        iR += idx_tbl[codeR]
        if iR < 0: iR = 0
        elif iR > 88: iR = 88

        nibbles[k] = (codeL & 0x0F) | ((codeR & 0x0F) << 4)

    out.extend(nibbles)
    out_path.write_bytes(out)


def pack_audio():
    print("[5/5] Converting SFX (48kHz stereo WAV) and Music (.it -> 48kHz stereo IMA-ADPCM) ...")
    sfx_out = OUT_DATA / "sfx"
    mus_out = OUT_DATA / "music"
    sfx_out.mkdir(parents=True, exist_ok=True)
    mus_out.mkdir(parents=True, exist_ok=True)

    # Convert all .ogg + non-cached .wav in sounds/
    snd_dir = STEAM_DIR / "sounds"
    src_files = []
    for p in sorted(snd_dir.iterdir()):
        if not p.is_file():
            continue
        nl = p.name.lower()
        if nl.startswith("cached_"):
            continue
        if p.suffix.lower() in (".ogg", ".wav"):
            src_files.append(p)

    for p in src_files:
        dst = sfx_out / f"{p.stem.lower()}.wav"
        subprocess.run(
            [FFMPEG, "-y", "-hide_banner", "-loglevel", "error",
             "-i", str(p), "-ar", "48000", "-ac", "2", "-c:a", "pcm_s16le", str(dst)],
            check=True,
        )
    print(f"    Converted {len(src_files)} SFX to 48kHz stereo WAV")

    # Convert Amazonas.it & Omniphilia.it -> 48kHz stereo IMA-ADPCM (.adp)
    for it_name in ("Amazonas.it", "Omniphilia.it"):
        src = STEAM_DIR / "music" / it_name
        # Decode to raw S16LE 48kHz stereo via ffmpeg stdout
        proc = subprocess.run(
            [FFMPEG, "-hide_banner", "-loglevel", "error",
             "-i", str(src), "-ar", "48000", "-ac", "2", "-f", "s16le", "-"],
            capture_output=True,
            check=True,
        )
        dst = mus_out / f"{src.stem.lower()}.adp"
        encode_ima_adpcm_stereo(proc.stdout, dst)
        print(f"    Encoded {it_name} -> {dst.name} ({dst.stat().st_size/1048576:.2f} MB)")


def main():
    OUT_DATA.mkdir(parents=True, exist_ok=True)
    pack_sprites()
    pack_fonts()
    pack_levels()
    pack_strings()
    pack_audio()
    total = sum(p.stat().st_size for p in OUT_DATA.rglob("*") if p.is_file())
    print(f"=== ALL ASSETS PACKED: {total/1048576:.2f} MB in {OUT_DATA} ===")


if __name__ == "__main__":
    main()
