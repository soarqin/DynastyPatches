"""用 IDA Pro 9.5 对照 300 块 MOD。用法：python tools/ida_castle_mod300.py [游戏目录]"""

from collections import Counter
from hashlib import sha256
import os
from pathlib import Path
import struct
import sys
from tempfile import TemporaryDirectory

from audit_castle_battle_backgrounds import records
from ida_castle_widescreen_backdrop import find_ida


def compare(before, after):
    """只对齐两个文件共有的区间。新增的节单独计数。"""
    import ida_loader
    import idc

    differences = [i for i, (a, b) in enumerate(zip(before, after)) if a != b]
    counts = Counter()
    for offset in differences:
        ea = ida_loader.get_fileregion_ea(offset)
        counts[idc.get_segm_name(ea) or "PE"] += 1
    print(f"共有区间差异 {len(differences)} 字节，文件长度变化 {len(after) - len(before):+} 字节", dict(counts))
    if len(differences) <= 32:
        for i in differences:
            print(f"  {ida_loader.get_fileregion_ea(i):08X}  {before[i]:02X} -> {after[i]:02X}")


def compare_battle_controls(old, regular, hard):
    """对比按键、动画、切换指令和队列。区间右端不含在内。"""
    import ida_bytes
    import ida_loader

    print("战斗操作：原版与普通版、普通版与高难度版的差异字节数")
    for label, start, end in (
        ("计时器", 0x404A60, 0x404DD0),
        ("取鼠标位置和按键", 0x430D90, 0x430E13),
        ("按钮命中和松键", 0x431310, 0x4313DF),
        ("绝学菜单输入", 0x419B30, 0x419DA8),
        ("绝学确认和选人", 0x419DB0, 0x419F9F),
        ("绝学按标签筛选", 0x41A122, 0x41A1B0),
        ("绝学分页", 0x41A1B0, 0x41A1FE),
        ("绝学空标签回退", 0x41A788, 0x41A7CD),
        ("切换指令生成", 0x41BDCC, 0x41BE20),
        ("角色设置和读指令", 0x41BF30, 0x41C073),
        ("指令栏动画", 0x41C380, 0x41C51C),
        ("滑动位置", 0x436D80, 0x436DF5),
        ("就绪队列入队和出队", 0x424170, 0x4241DD),
        ("玩家角色轮换", 0x442FE8, 0x443225),
    ):
        offset = ida_loader.get_fileregion_offset(start)
        size = end - start
        part = slice(offset, offset + size)
        if offset < 0 or ida_loader.get_fileregion_offset(end - 1) != offset + size - 1:
            raise ValueError(f"非连续的代码区间 {start:08X}")
        if regular[part] != ida_bytes.get_bytes(start, size):
            raise ValueError(f"IDA 数据库与 RPG.exe 不符 {start:08X}")
        counts = [sum(a != b for a, b in zip(x[part], y[part], strict=True))
                  for x, y in ((old, regular), (regular, hard))]
        print(f"  [{start:08X}, {end:08X}) {label} {counts[0]} / {counts[1]}")


def inspect(directory):
    import ida_auto
    import ida_bytes
    import ida_kernwin
    import ida_loader
    import idautils
    import idc

    ida_auto.auto_wait()
    if not ida_kernwin.get_kernel_version().startswith("9.5"):
        raise RuntimeError("需要 IDA Pro 9.5")
    names = ("RPG_old.exe", "RPG.exe", "RPG2.exe")
    images = [(directory / "exe" / name).read_bytes() for name in names]
    for name, image in zip(names, images):
        print(name, len(image), sha256(image).hexdigest())
    old, regular, hard = images
    compare(old, regular)
    compare(regular, hard)
    compare_battle_controls(old, regular, hard)

    # 原版和 MOD 共有的文件区间不包括 $300。始终用 IDA 的节映射读取。
    for start, end in (
        (0x44802D, 0x44804D), (0x40EE95, 0x40EEAF), (0x43BBA6, 0x43BBB5), (0x987D5A, 0x987DD5),
        (0x443753, 0x443771), (0x987DDA, 0x987DE3),
        (0x40A0C0, 0x40A0D3), (0x4408BA, 0x4409F0),
        (0x423590, 0x42359F), (0x440E90, 0x440F5B),
        (0x413A56, 0x413AA3), (0x43AB5D, 0x43AB62), (0x986CF0, 0x986D06),
        (0x439428, 0x439430), (0x42010C, 0x420113),
        (0x42C48F, 0x42C4BF), (0x41F3E2, 0x41F404),
        (0x443853, 0x44385B), (0x986E02, 0x986E76),
        (0x42450C, 0x424520), (0x4439EB, 0x443A2F), (0x443A90, 0x443AB2),
        (0x443BB4, 0x443BC6), (0x443BED, 0x443C04),
        (0x41BD2E, 0x41BD53), (0x41BDCC, 0x41BE20), (0x98770F, 0x98771D),
        (0x41C450, 0x41C46E), (0x41C4DC, 0x41C51C), (0x44315D, 0x44317B),
        (0x41CC08, 0x41CC44), (0x423A74, 0x423A86), (0x42BAF2, 0x42BB2B),
        (0x419C9D, 0x419CF9), (0x419EFE, 0x419F1A), (0x419F87, 0x419F9F),
        (0x41A122, 0x41A1FE), (0x41A685, 0x41A6D4), (0x41A788, 0x41A7CD),
        (0x41BCE9, 0x41BCFA), (0x987A43, 0x987A7C),
    ):
        for ea in idautils.Heads(start, end):
            if idc.print_insn_mnem(ea) == "nop":
                continue
            offset = ida_loader.get_fileregion_offset(ea)
            size = ida_bytes.get_item_size(ea)
            if regular[offset:offset + size] != ida_bytes.get_bytes(ea, size):
                raise ValueError(f"IDA 数据库与 RPG.exe 不符 {ea:08X}")
            original = old[offset:offset + size]
            note = f"  原版同位置 {original.hex(' ')}" if original and original != regular[offset:offset + size] else ""
            print(f"{ea:08X} {idc.generate_disasm_line(ea, 0)}{note}")

    teams = list(records(directory / "multimedia/public/LayoutTeam.ENC", "<127i"))
    thresholds = Counter()
    mixed = None
    for i, row in enumerate(teams):
        count = min(4, max(0, row[31]))
        rolls = row[36:36 + count]
        thresholds.update(rolls)
        if mixed is None and any(0 < x < 99 for x in rolls) and any(x >= 99 for x in rolls):
            mixed = (i, row[32:32 + count], rolls)
    print("队伍记录数", len(teams), "掉落槽数", sum(thresholds.values()), "阈值", thresholds)
    if mixed:
        print("混合掉落队伍", mixed[0], "物品", mixed[1], "阈值", mixed[2])

    roles = list(records(directory / "multimedia/public/Api.enc", "<848s"))
    print("角色记录数", len(roles), "类型", Counter(struct.unpack_from("<i", r, 4)[0] for r, in roles))
    affected = 0
    for r, in roles:
        fields = struct.unpack_from("<i36xii8x5i", r, 4)
        if fields[0] <= 0 and any(v != v >> 1 for v in fields[1:]):
            affected += 1
    print("新开局减半后数值发生变化的记录数", affected)
    for index in (1, 200):
        r, = roles[index]
        print(index, r[12:32].split(b"\0")[0].decode("big5", "replace"),
              "类型、气血上限、当前气血、五项属性", struct.unpack_from("<i36xii8x5i", r, 4))


def main():
    directory = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(r"E:\Games\Dynasty\300")
    os.environ["IDADIR"] = find_ida("9.5")
    import idapro

    with TemporaryDirectory(prefix="castle300-") as scratch:
        image = Path(scratch) / "RPG.exe"
        image.write_bytes((directory / "exe" / image.name).read_bytes())
        if idapro.open_database(str(image), True) != 0:
            raise RuntimeError(f"无法分析 {image}")
        try:
            inspect(directory)
        finally:
            idapro.close_database(False)


if __name__ == "__main__":
    main()
