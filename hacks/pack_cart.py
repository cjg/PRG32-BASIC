#!/usr/bin/env python3
import argparse
import binascii
import sys
from pathlib import Path


def main() -> None:
    ap = argparse.ArgumentParser(
        description="Pack raw binary into a .prg32 CART_HEADER_V2 cartridge"
    )
    ap.add_argument("--prg32-root", required=True, type=Path)
    ap.add_argument("--nm", required=True)
    ap.add_argument("--elf", required=True, type=Path)
    ap.add_argument("--bin", required=True, type=Path)
    ap.add_argument("--name", default="PRG32-BASIC")
    ap.add_argument("--cart-ram-kib", type=int, default=128)
    ap.add_argument("--out", required=True, type=Path)
    args = ap.parse_args()

    for candidate in (
        args.prg32_root,
        args.prg32_root / "tools",
        args.prg32_root / "scripts",
    ):
        if (candidate / "prg32").is_dir():
            sys.path.insert(0, str(candidate))
            break

    from prg32.abi.abi_generated import ABI_HASH
    from prg32.utilities.env_variables import (
        CART_ABI_MAJOR,
        CART_ABI_MINOR,
        CART_HEADER_V2,
        CART_MAGIC,
        FALLBACK_CART_LOAD_ADDR,
        PRG32_CART_FLAG_ABI_TABLE,
        PRG32_IMPORT_MODEL_ABI_TABLE,
    )
    from prg32.utilities.runtime_handler import parse_nm, run

    symbols = parse_nm(run([args.nm, "--defined-only", str(args.elf)]))
    code = args.bin.read_bytes()

    load_addr = FALLBACK_CART_LOAD_ADDR
    ram_size = args.cart_ram_kib * 1024
    start = symbols["__cart_start"]
    end = symbols["__cart_end"]
    mem_size = end - start

    if mem_size <= 0 or mem_size > ram_size:
        raise SystemExit(
            f"cartridge needs {mem_size} bytes, limit is {ram_size} ({args.cart_ram_kib} KiB)"
        )
    if len(code) > mem_size:
        raise SystemExit("binary is larger than cartridge memory footprint")

    init_off = symbols["prg32_entry_init"] - load_addr
    update_off = symbols["prg32_entry_update"] - load_addr
    draw_off = symbols["prg32_entry_draw"] - load_addr

    crc = binascii.crc32(code) & 0xFFFFFFFF
    name_bytes = args.name.encode("ascii", "replace")[:31]
    padded_name = name_bytes + b"\0" * (32 - len(name_bytes))

    header = CART_HEADER_V2.pack(
        CART_MAGIC,
        CART_ABI_MAJOR,
        CART_ABI_MINOR,
        CART_HEADER_V2.size,
        PRG32_CART_FLAG_ABI_TABLE,
        load_addr,
        len(code),
        mem_size,
        init_off,
        update_off,
        draw_off,
        crc,
        padded_name,
        ABI_HASH,
        0,  # req_features
        0,  # opt_features
        0,
        0,
        0,
        PRG32_IMPORT_MODEL_ABI_TABLE,
    )

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(header + code)
    print(
        f"[OK] Packed {args.out} (code={len(code)} B, mem={mem_size} B, load=0x{load_addr:08x})"
    )


if __name__ == "__main__":
    main()
