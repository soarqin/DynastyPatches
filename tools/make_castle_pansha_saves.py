"""从兰州城四号档生成磐沙堡复现存档。仅用于测试，不覆盖已有存档。"""

import argparse
import hashlib
from pathlib import Path
import struct


BASE_SHA256 = "8cf21f333058842112eed310a882c9282597f7467fe234abecd05637664cca0c"
MAP = 57521
PARTY = (1, 2, 4, 5)


def fixture(source, slot, area, title, x, y, event):
    buf = bytearray(source)

    def put(offset, *values):
        struct.pack_into(f"<{len(values)}i", buf, offset, *values)

    buf[:20] = title.encode("big5").ljust(20, b"\0")
    put(20, 40, 21, 12, 26, 15, slot)
    put(56608, *PARTY, *([0] * 6))
    put(56648, 2, 0, 5, 1, *([0] * 6))
    put(56688, len(PARTY))
    # 提高攻防以缩短连战，保留人物原有装备和技能表。
    for role, learned in zip(PARTY, (3, 2, 3, 2)):
        base = 48128 + 848 * role
        put(base + 32, 40, 260000, 278800, 6000, 6000, 1200, 1200, 3500, 800, 1000, 450, 800)
        put(base + 168, learned)

    def inventory(block, items):
        # 数量表和编号表各占 500 个整数。
        start = 44 + 4004 * block
        buf[start:start + 4004] = bytes(4004)
        put(start, *(count for _, count in items))
        put(start + 2000, *(item for item, _ in items))
        put(start + 4000, len(items))

    if slot in (9, 10):
        # 璇玑阵亡，便于测试还神散。保留原版战前剧情和敌人。
        for role in PARTY:
            base = 48128 + 848 * role
            put(base + 44, 9000, 0 if role == 4 else 9000)
            put(base + 64, 1800)
        if slot == 9:
            inventory(0, [(369, 5), (367, 4), (363, 4), (271, 4)])
            inventory(4, [(369, 6), (367, 6), (271, 6), (363, 6)])
        else:
            inventory(0, [(251, 1), (252, 2), (253, 3), (254, 4), (255, 1), (256, 2),
                          (271, 1), (370, 5), (367, 1), (369, 1), (363, 3)])
            inventory(4, [])
    else:
        # 原档未分类背包有四项。
        bag = 44 + 4004 * 4
        put(bag + 4 * 4, 5)
        put(bag + 2000 + 4 * 4, 369)
        put(bag + 4000, 5)
    put(44 + 24024, 20000)

    buf[MAP:MAP + 50] = f"{area}\\MP{area}.SCI".encode("ascii").ljust(50, b"\0")
    put(MAP + 50, x, y, 3, 3)
    # 1 为主线进度，998 为读档后执行的事件。关闭两张地图的随机遇敌。
    flags = {1: 28, 998: event, 999: 1, 1157: 0, 648: 0, 1181: 0, 1182: 0,
             1084: 1, 1170: 1, 4052: 0, 4055: 0}
    for index, value in flags.items():
        struct.pack_into("<h", buf, MAP + 200 + index * 2, value)
    return buf


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="分析记录中指定的 Save004.TSF")
    parser.add_argument("output", type=Path, help="新建的测试目录")
    args = parser.parse_args()
    source = args.source.read_bytes()
    if hashlib.sha256(source).hexdigest() != BASE_SHA256:
        parser.error("基础存档不匹配，未生成测试档")
    args.output.mkdir(parents=True, exist_ok=False)
    for slot, *params in [
        (5, "MP0608", "磐沙堡登頂密道", 343, 1316, 0),
        (6, "MP0608", "磐沙堡登頂密道", 867, 373, 0),
        (7, "MP0610a", "磐沙堡 頂樓", 600, 771, 11),
        (8, "MP0608", "磐沙堡登頂密道", 867, 373, 15),
        (9, "MP0610a", "磐沙堡 頂樓", 600, 771, 11),
        (10, "MP0610a", "磐沙堡 頂樓", 600, 771, 11),
    ]:
        with (args.output / f"Save{slot:03}.TSF").open("xb") as output:
            output.write(fixture(source, slot, *params))


if __name__ == "__main__":
    main()
