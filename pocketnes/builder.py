import sys, struct, os, zlib

# Known dumps whose iNES header has the wrong mapper number, by CRC32 of the
# data after the 16-byte header.  The packed copy gets the right mapper; the
# .nes file itself isn't changed.
HEADER_FIXES = {
    0xF46EF39A: 37,  # Super Mario Bros. + Tetris + Nintendo World Cup (Europe) (Rev A): header says 4
}

# The appended payload is walked by the menu within a 32MB cartridge image,
# mirrored above that size.
MAX_CART_SIZE = 32 * 1024 * 1024

def fix_header(nes_data):
    mapper = HEADER_FIXES.get(zlib.crc32(nes_data[16:]))
    if mapper is None or nes_data[:4] != b"NES\x1a":
        return nes_data, None
    fixed = bytearray(nes_data)
    fixed[6] = (fixed[6] & 0x0F) | ((mapper & 0x0F) << 4)
    fixed[7] = (fixed[7] & 0x0F) | (mapper & 0xF0)
    return bytes(fixed), mapper

def main(argv):
    if len(argv) < 1:
        print("Usage: python3 builder.py game1.nes [game2.nes ...]")
        return 1

    emu_file = "pocketnes.gba"
    out_file = "play_me.gba"

    # Read and validate every input first, so a bad argument can't leave a
    # truncated multicart behind.
    try:
        with open(emu_file, "rb") as f_emu:
            emu_data = f_emu.read()
    except OSError:
        print(f"CRITICAL ERROR: {emu_file} not found. Run 'make' first.")
        return 1

    games = []
    total_size = len(emu_data)
    for nes_file in argv:
        try:
            with open(nes_file, "rb") as f:
                nes_data = f.read()
        except OSError as e:
            print(f"[-] ERROR: {nes_file}: {e.strerror or e}. Skipping.")
            continue

        if len(nes_data) < 16 or nes_data[:4] != b"NES\x1a":
            print(f"[-] ERROR: {nes_file} is not an iNES file (bad magic). Skipping.")
            continue

        # Header-declared PRG/CHR sizes must fit in the file.  NES 2.0
        # headers carry the size MSBs in byte 9 (nibble $F = exponent form).
        def field_bytes(lsb, nibble, unit):
            if nibble == 0xF:
                return (2 * (lsb & 3) + 1) << ((lsb >> 2) & 0x3F)
            return ((nibble << 8) | lsb) * unit

        if len(nes_data) >= 16 and (nes_data[7] & 0x0C) == 0x08:
            prg_size = field_bytes(nes_data[4], nes_data[9] & 0x0F, 16384)
            chr_size = field_bytes(nes_data[5], nes_data[9] >> 4, 8192)
        else:
            prg_size = nes_data[4] * 16384
            chr_size = nes_data[5] * 8192
        if len(nes_data) < 16 + prg_size + chr_size:
            print(f"[-] ERROR: {nes_file} is truncated "
                  f"(header declares {prg_size + chr_size} bytes of ROM data, "
                  f"file has {len(nes_data) - 16}). Skipping.")
            continue

        nes_data, fixed_mapper = fix_header(nes_data)

        # Extract filename without extension for the ROM menu title
        game_name = os.path.basename(nes_file).replace(".nes", "")

        # Truncate to 31 chars and pad with null bytes for the 32-byte array
        game_name_bytes = game_name[:31].encode('ascii', 'ignore').ljust(32, b'\0')

        # Pack the 48-byte header:
        # 32s (name), I (filesize), I (flags), I (spritefollow), I (reserved)
        header = struct.pack('<32sIIII', game_name_bytes, len(nes_data), 0, 0, 0)

        games.append((game_name, header, nes_data, fixed_mapper))
        total_size += len(header) + len(nes_data)

    if not games:
        print("\nNo usable games found; not writing a multicart.")
        return 1

    if total_size > MAX_CART_SIZE:
        print(f"[-] ERROR: multicart would be {total_size} bytes, over the "
              f"{MAX_CART_SIZE}-byte (32MB) cartridge limit. Not writing.")
        return 1

    print(f"Building multicart payload into {out_file}...\n")

    with open(out_file, "wb") as f_out:
        f_out.write(emu_data)
        for game_name, header, nes_data, fixed_mapper in games:
            # Inject this game's header and ROM data into the compilation
            f_out.write(header)
            f_out.write(nes_data)
            print(f"[+] Injected: {game_name}" + (f" (header fixed: mapper {fixed_mapper})" if fixed_mapper is not None else ""))

    print(f"\nSuccessfully compiled {len(games)} game(s) into {out_file}!")
    return 0

if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
