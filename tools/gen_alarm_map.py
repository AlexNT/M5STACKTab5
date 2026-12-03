#!/usr/bin/env python3
"""Генерує include/alarm_map.h: регіони API ukrainealarm.com (області, райони, громади)
з їхніми контурами в пікселях карти тривог на екрані Tab5.

Звідки дані:
  * ієрархія регіонів і їхні id: відповідь GET https://api.ukrainealarm.com/api/v3/regions,
    кеш tools/_cache/ualarm_regions.json. Якщо кешу немає, скрипт сам робить запит з ключем
    з змінної оточення UALARM_KEY або з UAlarmApiKey в include/owm_credentials.h.
    Cloudflare перед API відхиляє стандартний User-Agent Python (помилка 1010), тому
    запит іде з User-Agent "curl/8.0".
  * контури: OCHA COD-AB Ukraine (https://data.humdata.org/dataset/cod-ab-ukr),
    файли tools/_cache/ocha/ukr_admin{1,2,3}.geojson, назви українською в adm*_name1.

Зіставлення за назвою в межах батька: з назви API знімаються «область», «район»,
«територіальна громада», префікс «м. X та »; апострофи зводяться до одного символу.
Незіставлені регіони виводяться в консоль і на карті не малюються (у списках вибору
лишаються).

Проєкція рівнокутна по осях з поправкою cos(широти): 1° довготи = cos(48.4°) від 1° широти,
тобто пропорції України зберігаються (на відміну від старої карти, розтягнутої на весь екран).

Запуск з кореня проєкту:  python tools/gen_alarm_map.py
"""
import difflib
import json
import math
import os
import re
import sys
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CACHE = os.path.join(ROOT, "tools", "_cache")
OCHA = os.path.join(CACHE, "ocha")
REGIONS_JSON = os.path.join(CACHE, "ualarm_regions.json")
OUT = os.path.join(ROOT, "include", "alarm_map.h")

# Розмір карти в пікселях (з відступом PAD), місце під картою на екрані тривог
MAP_W, MAP_H, PAD = 980, 640, 4
LAT0 = 48.4  # широта, на якій береться масштаб по довготі

# Допуск спрощення Дугласа-Пекера, пікселі. Дрібніші рівні спрощуються сильніше:
# громада займає 10-20 px, і точність контуру тут не видно.
TOL = {0: 0.5, 1: 0.7, 2: 0.9}

TYPE_CODE = {"State": 0, "District": 1, "Community": 2}

# Регіони API типу State, які насправді є містом-громадою (контур береться з ADM3)
CITY_STATES = {"564": ("UA23", "Запорізька"), "1293": ("UA63", "Харківська")}
# Підписи областей на карті: зсув відносно центроїда, пікселі (Київська оточує Київ)
LABEL_SHIFT = {"14": (0, 30)}


def norm(s):
    s = (s or "").lower().replace("’", "'").replace("ʼ", "'").replace("`", "'")
    s = re.sub(r"^м\.\s*[^ ]+(\s+[^ ]+)?\s+та\s+", "", s)  # «м. Миргород та Миргородська ...»
    for w in ("територіальна громада", "міська громада", "селищна громада", "сільська громада",
              "громада", "область", "район", "автономна республіка", "м."):
        s = s.replace(w, "")
    s = re.sub(r"\s+", " ", s).strip()
    return RENAMED.get(s, s)


# Райони, перейменовані після 2020 року: в API стара назва, в OCHA (2025) нова
RENAMED = {
    "володимир-волинський": "володимирський",
    "сєвєродонецький": "сіверськодонецький",
    "красноградський": "берестинський",
    "новоград-волинська": "звягельська",  # громада, перейменована разом з містом (Звягель)
}


def find(table, name):
    """Точний збіг нормалізованої назви, інакше найближча за difflib (від 0.82), інакше None.
    Нечіткий пошук ловить описки в API («Монастрищенська», «Харцизьк», «Гостомелська»)."""
    n = norm(name)
    if n in table:
        return table[n]
    best = difflib.get_close_matches(n, list(table.keys()), n=1, cutoff=0.82)
    return table[best[0]] if best else None


def load_regions():
    if not os.path.exists(REGIONS_JSON):
        key = os.environ.get("UALARM_KEY")
        if not key:
            src = open(os.path.join(ROOT, "include", "owm_credentials.h"), encoding="utf-8").read()
            m = re.search(r'UAlarmApiKey\s*=\s*"([^"]+)"', src)
            key = m.group(1) if m else None
        if not key:
            sys.exit("Немає кешу регіонів і ключа API (UALARM_KEY або UAlarmApiKey)")
        req = urllib.request.Request("https://api.ukrainealarm.com/api/v3/regions",
                                     headers={"Authorization": key, "User-Agent": "curl/8.0"})
        with urllib.request.urlopen(req, timeout=30) as r:
            open(REGIONS_JSON, "wb").write(r.read())
    return json.load(open(REGIONS_JSON, encoding="utf-8"))["states"]


def load_adm(level):
    d = json.load(open(os.path.join(OCHA, f"ukr_admin{level}.geojson"), encoding="utf-8"))
    return d["features"]


def rings_of(geom):
    if geom["type"] == "Polygon":
        return list(geom["coordinates"])
    if geom["type"] == "MultiPolygon":
        return [r for poly in geom["coordinates"] for r in poly]
    return []


def make_projection(features):
    lons, lats = [], []
    for f in features:
        for ring in rings_of(f["geometry"]):
            for lon, lat in ring:
                lons.append(lon)
                lats.append(lat)
    k = math.cos(math.radians(LAT0))
    x0, x1 = min(lons) * k, max(lons) * k
    y0, y1 = min(lats), max(lats)
    scale = min((MAP_W - 2 * PAD) / (x1 - x0), (MAP_H - 2 * PAD) / (y1 - y0))
    offx = (MAP_W - (x1 - x0) * scale) / 2
    offy = (MAP_H - (y1 - y0) * scale) / 2

    def proj(lon, lat):
        return (offx + (lon * k - x0) * scale, offy + (y1 - lat) * scale)
    return proj


def perp(p, a, b):
    (x, y), (x1, y1), (x2, y2) = p, a, b
    dx, dy = x2 - x1, y2 - y1
    if dx == 0 and dy == 0:
        return math.hypot(x - x1, y - y1)
    return abs(dy * x - dx * y + x2 * y1 - y2 * x1) / math.hypot(dx, dy)


def dp(pts, tol):
    # Ітеративний Дуглас-Пекер (рекурсія падає на кільцях з десятками тисяч точок)
    keep = [False] * len(pts)
    keep[0] = keep[-1] = True
    stack = [(0, len(pts) - 1)]
    while stack:
        i, j = stack.pop()
        best, idx = 0, -1
        for m in range(i + 1, j):
            d = perp(pts[m], pts[i], pts[j])
            if d > best:
                best, idx = d, m
        if best > tol and idx > 0:
            keep[idx] = True
            stack.append((i, idx))
            stack.append((idx, j))
    return [p for p, k in zip(pts, keep) if k]


def area(pts):
    return abs(sum(pts[i][0] * pts[i - 1][1] - pts[i - 1][0] * pts[i][1] for i in range(len(pts)))) / 2


def simplify_geom(geom, proj, tol):
    out = []
    raw = [[proj(lon, lat) for lon, lat in ring] for ring in rings_of(geom)]
    for ring in raw:
        s = dp(ring, tol) if len(ring) > 3 else ring
        pts = []
        for x, y in s:
            p = (int(round(x)), int(round(y)))
            if not pts or pts[-1] != p:
                pts.append(p)
        if len(pts) > 1 and pts[0] == pts[-1]:
            pts.pop()
        if len(pts) >= 3 and area(pts) >= 1.0:
            out.append(pts)
    if not out and raw:  # крихітна громада: лишити хоч найбільше кільце
        big = max(raw, key=lambda r: area(r))
        pts = []
        for x, y in big:
            p = (int(round(x)), int(round(y)))
            if not pts or pts[-1] != p:
                pts.append(p)
        if len(pts) >= 3:
            out.append(pts)
    return out


def label_point(rings):
    # Центроїд найбільшого кільця (за площею); для опуклих областей лежить усередині
    big = max(rings, key=area)
    a = cx = cy = 0.0
    for i in range(len(big)):
        x0, y0 = big[i - 1]
        x1, y1 = big[i]
        c = x0 * y1 - x1 * y0
        a += c
        cx += (x0 + x1) * c
        cy += (y0 + y1) * c
    if abs(a) < 1e-6:
        return big[0]
    return int(cx / (3 * a)), int(cy / (3 * a))


def c_str(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def main():
    states = load_regions()
    adm1, adm2, adm3 = load_adm(1), load_adm(2), load_adm(3)
    proj = make_projection(adm1)

    a1 = {norm(f["properties"]["adm1_name1"]): f for f in adm1}
    a1_by_code = {f["properties"]["adm1_pcode"]: f for f in adm1}
    a2 = {}
    for f in adm2:
        a2.setdefault(f["properties"]["adm1_pcode"], {})[norm(f["properties"]["adm2_name1"])] = f
    a3, a3_by_adm1 = {}, {}
    for f in adm3:
        p = f["properties"]
        # Стара назва громади (до перейменування) теж ключ: API часто ще зі старою
        for nm in (p["adm3_name1"], p.get("adm3_name1_old")):
            if nm:
                a3.setdefault(p["adm2_pcode"], {}).setdefault(norm(nm), f)
                a3_by_adm1.setdefault(p["adm1_pcode"], {}).setdefault(norm(nm), f)

    regions = []   # (id, parent_index, type, name, rings, label)
    seen = set()
    unmatched = []

    def add(rid, parent, rtype, name, geoms, label=None):
        rings = []
        for g in geoms:
            rings += simplify_geom(g, proj, TOL[rtype])
        lab = label if label is not None else ((label_point(rings) if rings else (-1, -1)) if rtype == 0 else (-1, -1))
        regions.append((rid, parent, rtype, name, rings, lab))
        seen.add(rid)
        return len(regions) - 1

    district_jobs = []
    for st in states:
        sid, sname = st["regionId"], st["regionName"]
        if sid == "0":
            continue  # тестовий регіон
        if sid in CITY_STATES:
            code, n = CITY_STATES[sid]
            f = find(a3_by_adm1.get(code, {}), n)
            if not f:
                unmatched.append(sname)
            add(sid, -1, 0, sname, [f["geometry"]] if f else [], label=(-1, -1))
            continue
        f = a1.get(norm(sname))
        geoms = [f["geometry"]] if f else []
        if sid == "9999" and "UA85" in a1_by_code:  # Севастополя в API немає: фарбується разом з Кримом
            geoms.append(a1_by_code["UA85"]["geometry"])
        if not f:
            unmatched.append(sname)
        idx = add(sid, -1, 0, sname, geoms)
        if sid in LABEL_SHIFT:
            r = regions[idx]
            regions[idx] = r[:5] + ((r[5][0] + LABEL_SHIFT[sid][0], r[5][1] + LABEL_SHIFT[sid][1]),)
        district_jobs.append((idx, f["properties"]["adm1_pcode"] if f else None, st.get("regionChildIds") or []))

    community_jobs = []
    for sidx, code, districts in district_jobs:
        for d in districts:
            f = find(a2.get(code, {}), d["regionName"]) if code else None
            if not f:
                unmatched.append(d["regionName"])
            didx = add(d["regionId"], sidx, 1, d["regionName"], [f["geometry"]] if f else [])
            community_jobs.append((didx, f["properties"]["adm2_pcode"] if f else None, code, d.get("regionChildIds") or []))

    for didx, dcode, scode, comms in community_jobs:
        for c in comms:
            if c["regionId"] in seen:
                continue
            n = c["regionName"]
            f = find(a3.get(dcode, {}), n) if dcode else None
            if not f and scode:  # громада могла потрапити в сусідній район
                f = find(a3_by_adm1.get(scode, {}), n)
            if not f:
                unmatched.append(c["regionName"])
            add(c["regionId"], didx, 2, c["regionName"], [f["geometry"]] if f else [])

    # Запис
    points, rings_out = [], []
    lines = [
        "// Згенеровано tools/gen_alarm_map.py, вручну не редагувати.",
        "// Регіони API ukrainealarm.com (області, райони, громади) з контурами для карти тривог.",
        "// Контури: OCHA COD-AB Ukraine (https://data.humdata.org/dataset/cod-ab-ukr), ліцензія CC BY-IGO.",
        "// Масиви inline (C++17): заголовок підключається в кількох .cpp, а дані у flash одна копія.",
        "#pragma once",
        "#include <stdint.h>",
        "",
        f"constexpr int16_t ALARM_MAP_W = {MAP_W};",
        f"constexpr int16_t ALARM_MAP_H = {MAP_H};",
        "",
        "struct AlarmPoint { int16_t x, y; };",
        "struct AlarmRing { uint32_t start; uint16_t count; };",
        "// type: 0 область (State), 1 район (District), 2 громада (Community)",
        "// parent: індекс у ALARM_REGIONS, -1 для областей; ring*: діапазон у ALARM_RINGS (0 кілець = контуру немає)",
        "struct AlarmRegion { uint16_t id; int16_t parent; uint8_t type; uint16_t ringStart, ringCount; int16_t labelX, labelY; const char *name; };",
        "",
    ]
    reg_lines = []
    for rid, parent, rtype, name, rings, lab in regions:
        rs = len(rings_out)
        for r in rings:
            rings_out.append((len(points), len(r)))
            points.extend(r)
        reg_lines.append(f"  {{{rid}, {parent}, {rtype}, {rs}, {len(rings)}, {lab[0]}, {lab[1]}, {c_str(name)}}},")
    lines.append(f"inline const AlarmPoint ALARM_POINTS[{len(points)}] = {{")
    for i in range(0, len(points), 12):
        lines.append("  " + " ".join(f"{{{x},{y}}}," for x, y in points[i:i + 12]))
    lines.append("};")
    lines.append(f"inline const AlarmRing ALARM_RINGS[{len(rings_out)}] = {{")
    for i in range(0, len(rings_out), 10):
        lines.append("  " + " ".join(f"{{{s},{n}}}," for s, n in rings_out[i:i + 10]))
    lines.append("};")
    lines.append(f"constexpr uint16_t ALARM_REGION_COUNT = {len(regions)};")
    lines.append("inline const AlarmRegion ALARM_REGIONS[ALARM_REGION_COUNT] = {")
    lines += reg_lines
    lines.append("};")
    lines.append("")
    open(OUT, "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")

    print(f"Регіонів {len(regions)}, кілець {len(rings_out)}, точок {len(points)} "
          f"(~{len(points) * 4 // 1024} КБ точок)")
    if unmatched:
        print(f"Не знайдено контурів: {len(unmatched)}")
        for n in unmatched:
            print("  ", n)


if __name__ == "__main__":
    main()
