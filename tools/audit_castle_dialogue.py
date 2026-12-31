"""只读核对《幽城幻剑录》原版地图对话。编号和判定依据见 analysis/castle_dialogue.md。"""

import argparse
from collections import Counter, defaultdict
from pathlib import Path
from struct import iter_unpack, unpack_from


def u32(data, offset):
    return unpack_from("<I", data, offset)[0]


def resources(directory, archive, wanted):
    """按 sub_4025B0 的顺序找文件。DAT 中可能还带有其他地图的旧副本。"""
    loose = {p.name.lower(): p for p in directory.glob("*") if p.is_file()}
    result = {key: loose[key].read_bytes() for key in wanted if key in loose}
    if archive.is_file() and len(result) < len(wanted):
        with archive.open("rb") as stream:
            length = archive.stat().st_size
            header = stream.read(51)
            if len(header) < 51 or u32(header, 12) > (length - 51) // 39:
                raise ValueError(f"{archive} 目录越界")
            table = stream.read(39 * u32(header, 12))
            for size, name, pos in iter_unpack("<I4x25sI2x", table):
                key = name.partition(b"\0")[0].decode("cp950").lower()
                if key in wanted and key not in result:
                    if pos + size > length:
                        raise ValueError(f"{archive} 中的 {key} 越界")
                    stream.seek(pos)
                    result[key] = stream.read(size)
    return result


def groups(data):
    if data:
        if len(data) < 8 or u32(data, 0) > (len(data) - 8) // 16:
            raise ValueError("事件目录越界")
        for index in range(u32(data, 0)):
            start, count, _, size = unpack_from("<4I", data, 8 + 16 * index)
            if count:
                if start + size > len(data) or count * 4 > size:
                    raise ValueError(f"事件 {index + 1} 的索引表越界")
                yield index + 1, start, count, start + size


def messages(data):
    for event, start, count, end in groups(data):
        # MSG 的首个指针为零，EVE 的消息号 0 对应第二个指针。
        if start + (count + 1) * 4 > end:
            raise ValueError(f"MSG 事件 {event} 的索引表越界")
        offsets = (*unpack_from(f"<{count}I", data, start + 4), end)
        for number, (pos, stop) in enumerate(zip(offsets, offsets[1:])):
            if pos == stop:
                continue
            if not start < pos < stop <= len(data) or data[stop - 2:stop] != b"\0\2":
                raise ValueError(f"MSG {event}/{number} 边界异常 {pos:#x}..{stop:#x}")
            yield (event, number), (pos, data[pos:stop - 2])


def dialogue(data):
    for event, start, count, end in groups(data):
        offsets = (*unpack_from(f"<{count}I", data, start), end)
        for index, (pos, stop) in enumerate(zip(offsets, offsets[1:])):
            if not start + 4 * count <= pos <= stop - 4 or stop > end:
                raise ValueError(f"EVE {event}/{index} 指令越界")
            if u32(data, pos) in (5, 51):
                if stop - pos != 12:
                    raise ValueError(f"EVE {event}/{index} 指令长度异常")
                yield event, index, pos, *unpack_from("<3BI", data, pos + 4)


def portraits(directory):
    archive = directory / "sys.dat"
    table = resources(directory, archive, {"namelist.lis"})["namelist.lis"]
    names = {}
    for (event, number), (_, raw) in messages(table):
        if event == 1 and number:
            names[number] = raw.decode("cp950").strip()
    files = resources(directory, archive, {f"{i}-2.sf2" for i in names})
    parts = {}
    for i in names:
        data = files[f"{i}-2.sf2"]
        count, offset = unpack_from("<HI", data, 20)
        frames = unpack_from(f"<{count}I", data, offset)
        parts[i] = [unpack_from("<H", data, frame + 84)[0] for frame in frames]
    return names, parts


def controls(raw):
    """按原版的双字节步长检查。页长包括第四个换行，不包括结束符。"""
    lines = 0
    for pos in range(0, len(raw) - 1, 2):
        pair = raw[pos:pos + 2]
        if pair[1] == 1:
            lines += 1
        elif pair[1] == 2:
            break
        elif pair[0] in b"/=":
            boundary = lines > 0 and lines % 4 == 0 and raw[pos - 2:pos] == b"\0\1"
            yield pos, pair, boundary


def audit(root, details, terms):
    names, parts = portraits(root / "sys")
    illustrated = {names[i] for i in names if any(parts[i])}
    counts, actors, hits = Counter(), Counter(), Counter()
    targets = {term: term.encode("cp950") for term in terms}
    maps = root / "map"
    stems = {p.stem.lower() for p in maps.glob("mp*.dat")}
    stems.update(p.name.lower() for p in maps.glob("mp*") if p.is_dir())
    if not stems:
        raise ValueError(f"找不到地图文件 {maps}")

    for stem in sorted(stems):
        eve, msg = stem + ".eve", stem + ".msg"
        files = resources(maps / stem, maps / (stem + ".dat"), {eve, msg})
        counts["EVE"] += eve in files
        counts["MSG"] += msg in files
        texts = dict(messages(files.get(msg)))
        refs = defaultdict(list)
        for event, index, pos, actor, face, side, number in dialogue(files.get(eve)):
            counts["对话指令"] += 1
            key = event, number
            refs[key].append(index)
            actors[actor] += 1
            addr, raw = texts.get(key, (None, b""))
            tag = f"{stem} E{event} I{index} @{pos:#x} M{number} {names.get(actor, '无名')}"
            if addr is None or not raw:
                counts["无文本区间" if addr is None else "空串"] += 1
                if details:
                    print("无正文", tag)
            if not actor:
                continue
            base = 16 if side else 0
            frame = base + face
            if any(parts[actor]):
                if not parts[actor][frame]:
                    counts["空帧"] += 1
                    print("空帧", tag, f"角色 {actor} 帧 {frame}", raw.decode("cp950")[:14].split("\0")[0])
                for offset, pair, _ in controls(raw):
                    if pair[0] == 47 and 65 <= pair[1] <= 80 and not parts[actor][base + pair[1] - 65]:
                        counts["中途空帧"] += 1
                        print("中途空帧", tag, f"MSG @{addr + offset:#x}")
            elif names[actor] in illustrated:
                counts["同名无图"] += 1
                if details:
                    print("同名无图", tag, f"角色 {actor}")

        for (event, number), (pos, raw) in texts.items():
            indices = refs.get((event, number), [])
            tag = f"{stem} E{event} M{number} @{pos:#x} I{indices}"
            for term, target in targets.items():
                if target in raw:
                    hits[term] += raw.count(target)
                    print(term, tag, f"首处 @{pos + raw.index(target):#x}")
            if event < 3 or not raw:
                continue
            counts["非空剧情文本"] += 1
            counts["有引用的非空剧情文本"] += bool(indices)
            for offset, pair, boundary in controls(raw):
                if pair[0] == 47 and 65 <= pair[1] <= 80:
                    counts["表情符"] += 1
                if boundary:
                    counts["页首控制符"] += 1
                    counts["涉及指令"] += len(indices)
                    print("页首", tag, f"@{pos + offset:#x}", pair.decode("ascii"), f"页长 {offset} 字节")

    print(dict(counts))
    if details:
        for i in sorted(actors):
            if i:
                frames = [j for j, count in enumerate(parts[i]) if count]
                print(i, names[i], actors[i], "非空帧", frames)
    if terms:
        print({term: hits[term] for term in terms})


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("multimedia", type=Path)
    parser.add_argument("--details", action="store_true", help="列出同名无图、无正文指令和角色帧表")
    parser.add_argument("--terms", nargs="+", default=[], help="按 CP950 原文查找 MSG 中的专名")
    args = parser.parse_args()
    audit(args.multimedia, args.details, args.terms)
