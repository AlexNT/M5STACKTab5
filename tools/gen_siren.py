#!/usr/bin/env python3
"""Генерує include/siren_pcm.h: звук сирени для динаміка Tab5 з mp3 користувача.

Вхід: tools/air_raid_siren_03_001.mp3 (74 с, 48 кГц стерео, поклав користувач 03.12.2026).
Беруться перші SECONDS секунд (там сирена наростає і звучить найгучніше, RMS 3-4,4 тис. з 32767),
моно 16 кГц, 16 біт, підсилення до піку PEAK, плавний вхід 0,2 с і затухання 1 с.
16 кГц достатньо для сирени (основний тон 300-1000 Гц) і вдвічі менше flash, ніж 32 кГц:
15 с = 480 000 байт.

Декодування mp3 через ffmpeg (на цьому ПК ffmpeg лише в складі SOLIDWORKS, шлях нижче;
інший можна задати змінною оточення FFMPEG).

Запуск з кореня проєкту:  python tools/gen_siren.py
"""
import array
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "tools", "air_raid_siren_03_001.mp3")
OUT = os.path.join(ROOT, "include", "siren_pcm.h")
FFMPEG = os.environ.get("FFMPEG", r"C:\Program Files\SOLIDWORKS Corp\SOLIDWORKS\FloXpress\bin\ffmpeg.exe")

RATE = 16000
SECONDS = 15
PEAK = 30000        # пік після нормалізації, з запасом від 32767 проти кліпу
FADE_IN = 0.2       # с
FADE_OUT = 1.0      # с


def main():
    raw = subprocess.run([FFMPEG, "-hide_banner", "-loglevel", "error", "-i", SRC, "-t", str(SECONDS),
                          "-ac", "1", "-ar", str(RATE), "-f", "s16le", "-"],
                         check=True, stdout=subprocess.PIPE).stdout
    a = array.array("h", raw)
    peak = max(abs(x) for x in a) or 1
    gain = PEAK / peak
    n = len(a)
    fi, fo = int(FADE_IN * RATE), int(FADE_OUT * RATE)
    out = array.array("h")
    for i, x in enumerate(a):
        k = gain
        if i < fi:
            k *= i / fi
        if i > n - fo:
            k *= (n - i) / fo
        out.append(max(-32767, min(32767, int(x * k))))

    lines = [
        "// Згенеровано tools/gen_siren.py з tools/air_raid_siren_03_001.mp3, вручну не редагувати.",
        f"// Сирена: {n / RATE:.1f} с, моно, {RATE} Гц, 16 біт, підсилення x{gain:.2f}. Грає alarm_sound.cpp через M5.Speaker.playRaw.",
        "#pragma once",
        "#include <stdint.h>",
        "",
        f"constexpr uint32_t SIREN_RATE = {RATE};",
        f"constexpr uint32_t SIREN_SAMPLES = {n};",
        "inline const int16_t SIREN_PCM[SIREN_SAMPLES] = {",
    ]
    for i in range(0, n, 20):
        lines.append("  " + ",".join(str(v) for v in out[i:i + 20]) + ",")
    lines.append("};")
    open(OUT, "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
    print(f"{OUT}: {n} відліків, {n * 2} байт, підсилення {gain:.2f}")


if __name__ == "__main__":
    sys.exit(main())
