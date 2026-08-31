#!/usr/bin/env python3
import os
import sys

def bmp_to_header(bmp_path="loading.bmp", header_path="loading_asset.h", var_name="g_loading_bmp"):
    if not os.path.exists(bmp_path):
        print(f"Error: File not found {bmp_path}")
        sys.exit(1)

    with open(bmp_path, "rb") as f:
        data = f.read()

    size = len(data)
    lines = [
        "#pragma once\n\n",
        f"const unsigned int {var_name}_size = {size};\n",
        f"const unsigned char {var_name}_data[] = {{\n"
    ]

    chunk_size = 16
    for i in range(0, size, chunk_size):
        chunk = data[i:i + chunk_size]
        hex_vals = [f"0x{b:02X}" for b in chunk]
        is_last = (i + chunk_size >= size)
        lines.append("    " + ", ".join(hex_vals) + ("" if is_last else ",") + "\n")

    lines.append("};\n")

    with open(header_path, "w", newline="\n") as f:
        f.writelines(lines)

    print(f"[OK] Đã convert {bmp_path} ({size} bytes) -> {header_path}")

if __name__ == "__main__":
    dir_path = os.path.dirname(os.path.abspath(__file__))
    bmp_file = sys.argv[1] if len(sys.argv) > 1 else os.path.join(dir_path, "loading.bmp")
    header_file = sys.argv[2] if len(sys.argv) > 2 else os.path.join(dir_path, "loading_asset.h")
    bmp_to_header(bmp_file, header_file)
