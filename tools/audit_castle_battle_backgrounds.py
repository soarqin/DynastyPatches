"""只读检查 Castle 战场背景。参数为游戏的 multimedia 目录。"""

import argparse
from collections import Counter, defaultdict
from pathlib import Path
from statistics import median
from struct import iter_unpack, unpack_from


def records(path, fmt):
    data = path.read_bytes()
    # RPG.exe 0x4284D0，计数器在 255 前归零。
    return iter_unpack(fmt, bytes(value ^ (i % 255) for i, value in enumerate(data)))


def u32(data, offset):
    return unpack_from("<I", data, offset)[0]


def directory(stream):
    header = stream.read(90)
    if header[59:63] != b"FLR\0" or u32(header, 84) != 88:
        raise ValueError("非预期的 FlrDir.DAT 目录格式")
    entries = stream.read(39 * u32(header, 51))
    return {name.rstrip(b"\0").decode("ascii").lower(): (offset, length)
            for length, name, offset in iter_unpack("<I4x25sI2x", entries)}


def tile_rows(data, index):
    """按 0x44E0D0 的行程编码读取 64 × 48 图块，跳过的像素记为 -1。"""
    pos = u32(data, u32(data, 42) + index * 4)
    rows = []
    for _ in range(48):
        row = []
        while len(row) < 64:
            tag = data[pos]
            pos += 1
            n = (tag & 63) + 1
            if not tag & 64:
                row.extend(unpack_from(f"<{n}H", data, pos))
                pos += 2 * n
            elif tag & 128:
                row.extend([unpack_from("<H", data, pos)[0]] * n)
                pos += 2
            else:
                row.extend([-1] * n)
        if len(row) != 64:
            raise ValueError("图块行长度无效")
        rows.append(row)
    return rows


def margins(data):
    """检查常规镜头下两侧各 80 列。只计整列为 0x0001 的连续外缘。"""
    if data[:3] != b"SF2" or data[11] or unpack_from("<HH", data, 7) != (64, 48):
        raise ValueError("只支持未压缩的 64 × 48 分块背景")
    tiles = {}
    frames, table = unpack_from("<HI", data, 20)
    for i in range(frames):
        frame = u32(data, table + i * 4)
        parts, pic, x, y, mode = unpack_from("<H8xHhh4xB", data, frame + 84)
        layer = u32(data, u32(data, 32) + pic * 4)
        cols, rows, width, height, link = unpack_from("<HHIII", data, layer)
        if (parts, x, y, cols, rows, width, mode, link) != (1, -80, -60, 13, 13, 800, 0, 0) or height < 540:
            raise ValueError(f"非常规图层 {i=} {parts=} {x=} {y=} {cols=} {rows=} {width=} {height=}")
        grid = unpack_from("<169H", data, layer + 24)
        # 两侧在原图的 [0,80) 和 [720,800)，右端的分块填充不计入。
        edges = [[], []]
        for sy in range(60, 540):
            band, line = divmod(sy, 48)
            strips = []
            for col in (0, 1, 11, 12):
                key = grid[band * cols + col]
                if key not in tiles:
                    tiles[key] = tile_rows(data, key)
                strips.append(tiles[key][line])
            edges[0].append(strips[0] + strips[1][:16])
            edges[1].append((strips[2][16:] + strips[3][:32])[::-1])
        for side, edge in zip(("L", "R"), edges):
            solid = next((j for j, col in enumerate(zip(*edge)) if col.count(1) != 480), 80)
            skipped = sum(row.count(-1) for row in edge)
            holes = any(-1 in row[16:] for row in edge) if skipped else False
            yield i, side, height, solid, skipped, holes


def skill_layers(public, stream, archive, loose):
    # 0x41FE00 会按技能记录 +216 加载另一张背景，不能套用常驻层的原点。
    for i, (raw,) in enumerate(records(public / "Firttech.enc", "<216x10s334x")):
        if raw[:3].lower() != b"flr":
            continue
        name = raw.split(b"\0")[0].decode("ascii").lower() + ".sf2"
        data = read_layer(name, stream, archive, loose)
        count, table = unpack_from("<HI", data, 20)
        origins = {unpack_from("<hh", data, u32(data, table + j * 4) + 96) for j in range(count)}
        print(f"技能记录 {i} {name} 帧数={count} 首层偏移={sorted(origins)}")


def read_layer(name, stream, archive, loose):
    if name in loose:
        print(f"散装 {name}")
        return loose[name].read_bytes()
    offset, length = archive[name]
    stream.seek(offset)
    return stream.read(length)


def audit(root):
    public = root / "public"
    names = [raw.split(b"\0")[0].decode("ascii").lower()
             for raw, in records(public / "BattleGB.enc", "<4x90s")]
    groups = defaultdict(list)
    layout = list(records(public / "Layoutgr.enc", "<127i"))
    for i, row in enumerate(layout):
        if row[6] > 0:
            if not 1 <= row[27] <= 20:
                raise ValueError(f"敌群 {i} 的背景数量异常")
            for bg in row[28:28 + row[27]]:
                if not 0 <= bg < len(names):
                    raise ValueError(f"敌群 {i} 的背景索引 {bg} 越界")
                groups[bg].append(i)
    print(f"Layoutgr={len(layout)} 有队伍的记录={sum(r[6] > 0 for r in layout)} BattleGB={len(names)}")
    fight = root / "fight"
    loose = {path.name.lower(): path for path in (fight / "flr").glob("*") if path.is_file()}
    counts = Counter()
    samples = defaultdict(list)
    exceptions = set()
    with (fight / "FlrDir.DAT").open("rb") as stream:
        archive = directory(stream)
        for bg, name in enumerate(names):
            if not name:
                print(f"空路径 {bg=} 直接引用={groups.get(bg, [])}")
                continue
            pair = (name, name[:3] + "7" + name[4:])
            if bg not in groups:
                print(f"无直接引用 {bg=} 缺少={[n for n in pair if n not in archive and n not in loose]}")
                continue
            counts["pairs"] += 1
            for key in pair:
                data = read_layer(key, stream, archive, loose)
                try:
                    result = list(margins(data))
                except ValueError as exc:
                    raise ValueError(f"{key}: {exc}") from exc
                counts["files"] += 1
                counts["animated"] += len(result) > 2
                counts["frames"] += len(result) // 2
                for frame, side, height, solid, skipped, holes in result:
                    if height != 600 or skipped:
                        print(f"{key} {frame=} {height=} {side=} {skipped=}")
                    if solid > 16 or holes:
                        exceptions.add(bg)
                    counts["skipped"] += skipped
                    samples[side].append((solid, key, frame))
                left = max(row[3] for row in result if row[1] == "L")
                right = max(row[3] for row in result if row[1] == "R")
                print(f"{bg:02d} {key} 帧数={len(result)//2} 最大暗边={left}/{right} 敌群={groups[bg]}")
        skill_layers(public, stream, archive, loose)
    print(dict(counts))
    for side, values in samples.items():
        widths = [width for width, _, _ in values]
        print(f"{side} 连续 0x0001 列数 非零帧={sum(w > 0 for w in widths)} "
              f"最小={min(widths)} 中位={median(widths)} 最大及样本={max(values)}")
    print(f"外侧各去掉 16 列后仍需复查的组数={len(exceptions)} {sorted(exceptions)}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("multimedia", type=Path)
    audit(parser.parse_args().multimedia)
