"""Audit Castle renderer references and map layers. Run with Python idapro 9.5.

Usage: python tools/ida_castle_draw_audit.py [RPG.exe]
"""

import hashlib
import os
from pathlib import Path
import shutil
import struct
import sys

from ida_castle_widescreen_backdrop import DEFAULT_EXE, ROOT, find_ida


def map_layers(directory):
    for archive in sorted(directory.glob("*.dat")):
        with archive.open("rb") as stream:
            header = stream.read(51)
            count = struct.unpack_from("<I", header, 12)[0]
            for length, name, offset in struct.iter_unpack("<I4x25sI2x", stream.read(39 * count)):
                name = name.split(b"\0")[0].lower()
                if not name.startswith(b"mp") or not name.endswith(b".sci"):
                    continue
                stream.seek(offset)
                for record in struct.iter_unpack("<1139s", stream.read(length)):
                    layer = record[0]
                    kind, x, y, w, h, key, move, dx, dy = struct.unpack_from("<BhhhhbBhh", layer, 101)
                    path = layer[116:216].split(b"\0")[0].decode("big5", "replace")
                    yield f"{archive.stem} {kind=} {x=} {y=} {w=} {h=} {key=} {move=} {dx=} {dy=} type={layer[216]} {path}"


def audit(source):
    import idapro
    import ida_auto
    import ida_bytes
    import ida_funcs
    import ida_lines
    import ida_nalt
    import ida_segment
    import ida_ua
    import idautils
    import idc

    ida_auto.auto_wait()
    digest = ida_nalt.retrieve_input_file_sha256().hex()
    if digest != hashlib.sha256(source.read_bytes()).hexdigest():
        raise RuntimeError("The database and the selected image differ")

    def describe(ea):
        owner = ida_funcs.get_func_start(ea)
        name = idc.get_name(owner) if owner != idc.BADADDR else "-"
        raw = ida_bytes.get_bytes(ea, ida_bytes.get_item_size(ea)).hex()
        line = ida_lines.tag_remove(idc.generate_disasm_line(ea, 0) or "")
        return f"{ea:08X} {name} {raw} {line}"

    out = ROOT / "analysis" / "castle_draw_audit_95.txt"
    with out.open("w", encoding="utf-8") as report:
        print(idapro.get_library_version(), digest, file=report)
        # Include data references to callbacks, and code outside named functions.
        for address in (0x89F6C0, 0x89F6E8, 0x978514, 0x97851C, 0x978505,
                        *idautils.Functions(0x44B76C, 0x44EAD0)):
            print(f"\nREFERENCES {address:08X}", file=report)
            for ref in idautils.XrefsTo(address):
                print(describe(ref.frm), file=report)

        dimensions = {479, 480, 528, 576, 639, 640, 703, 704, 767, 768, 1280, 1536,
                      640 * 480, 640 * 480 * 2, 768 * 576, 768 * 576 * 2}
        for start in idautils.Segments():
            segment = ida_segment.segment_info_t()
            if not ida_segment.get_segment_info(segment, start):
                raise RuntimeError(f"Missing segment at {start:#x}")
            if not segment.get_perm() & ida_segment.SEGPERM_EXEC:
                continue
            print(f"\nDIMENSIONS {start:08X}..{segment.end_ea:08X}", file=report)
            for ea in idautils.Heads(start, segment.end_ea):
                if not ida_bytes.is_code(ida_bytes.get_flags(ea)):
                    continue
                insn = ida_ua.insn_t()
                if not ida_ua.decode_insn(insn, ea):
                    continue
                for op in insn.ops:
                    if op.type == ida_ua.o_void:
                        break
                    if op.type not in (ida_ua.o_imm, ida_ua.o_displ):
                        continue
                    value = (op.value if op.type == ida_ua.o_imm else op.addr) & 0xFFFFFFFF
                    if value in dimensions or 2**32 - value in dimensions:
                        print(describe(ea), file=report)
                        break
        print("\nMAPS", file=report)
        for layer in map_layers(source.parent.parent / "multimedia" / "Map"):
            print(layer, file=report)
    print(out)


def main(source):
    os.environ["IDADIR"] = find_ida("9.5")
    import idapro

    digest = hashlib.sha256(source.read_bytes()).hexdigest()
    scratch = ROOT / "build" / "ida-castle-draw-95" / digest[:16]
    scratch.mkdir(parents=True, exist_ok=True)
    image = scratch / source.name
    if not image.exists():
        shutil.copy2(source, image)
    if hashlib.sha256(image.read_bytes()).hexdigest() != digest:
        raise RuntimeError("Analysis copy differs from original")
    if idapro.open_database(str(image), True):
        raise RuntimeError(f"Cannot open {image}")
    try:
        audit(source)
    finally:
        idapro.close_database(True)


if __name__ == "__main__":
    main(Path(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_EXE)
