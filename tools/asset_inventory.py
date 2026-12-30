"""Resolve measured conversion events to disc assets and linked assembly images."""
import argparse
import ast
import json
import re
from pathlib import Path

OPERATIONS = {
    1: "Sprite decompression",
    2: "Coded CEL conversion",
    3: "16-bit CEL conversion",
    4: "Runtime packed CEL",
    5: "Compressed image registration",
    6: "Native CEL legacy allocation",
}


def assembly_layout(path):
    labels, exports, images = {}, [], {}
    offset = 0
    current = ""
    for original in path.read_text().splitlines():
        line = original.split(";", 1)[0].rstrip()
        if not line.strip() or re.search(r"\bEQU\b", line):
            continue
        if not line[0].isspace():
            current = line.strip()
            labels[current] = offset
            continue
        fields = line.split(None, 1)
        operation = fields[0]
        args = fields[1] if len(fields) > 1 else ""
        if operation == "EXPORT":
            exports.extend(a.strip() for a in args.split(","))
        elif operation == "ALIGN":
            alignment = int(args or "4", 0)
            offset = (offset + alignment - 1) // alignment * alignment
        elif operation in ("DCD", "DCDU", "DCW", "DCWU", "DCB"):
            values = [v.strip() for v in args.split(",")]
            if operation in ("DCD", "DCW"):
                alignment = 4 if operation == "DCD" else 2
                offset = (offset + alignment - 1) // alignment * alignment
            unit = {"DCD": 4, "DCDU": 4, "DCW": 2, "DCWU": 2, "DCB": 1}[operation]
            count = 0
            for value in values:
                if operation == "DCB" and value.startswith(('"', "'")):
                    decoded = ast.literal_eval(value)
                    count += len(decoded)
                else:
                    count += 1
            if current.endswith("_IMG") and operation == "DCB":
                images.setdefault(current, bytearray()).extend(int(v, 0) & 255 for v in values)
            offset += count * unit
        elif operation not in ("AREA", "IMPORT", "END", "ENTRY"):
            raise ValueError(f"{path.name}: unsupported directive {operation}")
    return labels, exports, images


def image_index(source, objects, symbols, executable):
    result, warnings = {}, []
    for path in sorted((source / "data").glob("*.s")):
        effective = objects / "mksoul.s" if path.name == "mksoul.s" else path
        if "_IMG" not in effective.read_text():
            continue
        try:
            labels, exports, images = assembly_layout(effective)
        except (ValueError, SyntaxError) as error:
            warnings.append(str(error))
            continue
        anchors = [name for name in exports if name in labels and name in symbols]
        for name, pixels in images.items():
            for anchor in sorted(anchors, key=lambda a: abs(labels[a] - labels[name])):
                address = symbols[anchor] + labels[name] - labels[anchor]
                if executable[address:address + len(pixels)] == pixels:
                    result.setdefault(address, []).append(path.name + "/" + name)
                    break
    return result, warnings


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    parser.add_argument("--objects", type=Path, required=True)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    data = json.loads(args.trace.read_text())
    audit = data["asset_audit"]
    header = audit["header"]
    if header[3] or header[15]:
        raise SystemExit("The bounded audit overflowed. Increase its capacity before reporting a complete inventory.")
    symbol_text = (args.objects / "symbols.txt").read_text()
    symbols = {name: int(address, 16) for name, address in
               re.findall(r"^(\S+)\s+([0-9a-fA-F]{6,8})\s*$", symbol_text, re.M)}
    executable = (args.objects / "LaunchMe").read_bytes()
    base = header[5] - symbols["rt_platform_init"]
    labels, warnings = image_index(args.source, args.objects, symbols, executable)
    files = {file["id"]: file for file in audit["files"]}
    records = []
    for number, raw in enumerate(audit["records"], 1):
        op, src, file_id, file_offset, stride, u, v, w, h, kind, palette, calls, elapsed, worst, first, last, amount, prefix0, prefix1, _ = raw
        image_offset = src - base
        if file_id:
            asset = files[file_id]["name"] + f"+0x{file_offset:x}"
        elif image_offset in labels:
            asset = " | ".join(labels[image_offset])
        else:
            asset = f"Unresolved memory 0x{src:x}"
        if op == 1:
            prefix = prefix0.to_bytes(4, "big") + prefix1.to_bytes(4, "big")
            if file_id:
                original = (args.source / "build_assets" / files[file_id]["name"].replace("\\", "/")).read_bytes()
                matched = original[file_offset:file_offset + 8] == prefix
            else:
                matched = executable[image_offset:image_offset + 8] == prefix
            if not matched:
                raise ValueError(f"Record {number}: executable image prefix mismatch")
        status = "failed" if kind & 0x400 else "over 31 colors" if kind & 0x200 else "reused pixels" if kind & 0x800 else "completed"
        records.append({"id": number, "operation": OPERATIONS[op], "op": op, "asset": asset,
                        "source": src, "image_offset": image_offset, "file_id": file_id,
                        "file_offset": file_offset, "stride": stride, "u": u, "v": v,
                        "width": w, "height": h, "kind": kind, "palette": palette,
                        "calls": calls, "scanline_units": elapsed, "worst_units": worst,
                        "first_draw": first, "last_draw": last, "bytes": amount, "status": status})
        if op==6:
            records[-1]["native_cel_id"]=prefix1
            records[-1]["asset"]+=f" (native CEL {prefix1>>16}:{prefix1&65535})"
    args.out.mkdir(parents=True, exist_ok=True)
    totals={OPERATIONS[op]:sum(r["calls"] for r in records if r["op"]==op) for op in OPERATIONS}
    report = {"frames": data["frames"], "program_base": base, "totals": totals,
              "records": records, "source_index_warnings": warnings}
    (args.out / "inventory.json").write_text(json.dumps(report, indent=2))
    lines = ["Measured runtime asset conversions from the scripted Kano versus Noob match.", "",
             "Timings are inclusive scanline-clock units. Nested decompression and conversion measurements overlap.", "",
             "| ID | Operation | Asset | Region | Calls | Time | Status |",
             "|---:|---|---|---|---:|---:|---|"]
    for entry in sorted(records, key=lambda r: (-r["scanline_units"], r["id"])):
        region = f'{entry["u"]},{entry["v"]} {entry["width"]}×{entry["height"]}'
        lines.append(f'| {entry["id"]} | {entry["operation"]} | {entry["asset"].replace("|", "/")} | {region} | {entry["calls"]} | {entry["scanline_units"]} | {entry["status"]} |')
    (args.out / "inventory.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("Operation totals:", totals)
    for entry in sorted(records, key=lambda r: -r["scanline_units"])[:12]:
        print(entry["id"], entry["operation"], entry["asset"],
              entry["width"], entry["height"], entry["calls"], entry["scanline_units"])
    if warnings:
        print("Source-index warnings:", warnings)


if __name__ == "__main__":
    main()
