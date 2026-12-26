"""Read this small, single-part SVOD profile independently of its Rust writer.

SVOD/XDVDFS layout references:
https://github.com/xenia-project/xenia/tree/master/src/xenia/vfs/devices
The original archive extractor in the parent workspace uses the same public
sector layout. This reader validates hashes before interpreting directory data.
"""
import hashlib
from pathlib import Path, PurePosixPath
import struct


def require(condition, message):
    if not condition:
        raise ValueError(message)


def read_god(header_path):
    header_path = Path(header_path)
    header = header_path.read_bytes()
    require(len(header) == 0xB000 and header[:4] == b"LIVE", "Expected LIVE GOD header")
    require(header[0x32C:0x340] == hashlib.sha1(header[0x344:]).digest(),
            "GOD metadata hash mismatch")
    require(int.from_bytes(header[0x344:0x348], "big") == 0x7000, "Expected GOD content type")
    require(header[0x360:0x364] == bytes.fromhex("58545542"), "Unexpected title ID")
    require(int.from_bytes(header[0x3A0:0x3A4], "little") == 1, "Only one data part is supported")
    require(header[0x391] == 0 and header[0x395:0x398] == b"\0\0\0",
            "Only the generated non-enhanced, zero-offset profile is supported")
    data_dir = Path(str(header_path) + ".data")
    require(sorted(p.name for p in data_dir.iterdir()) == ["Data0000"], "Unexpected data parts")
    part = (data_dir / "Data0000").read_bytes()
    require(8192 <= len(part) <= 160 * 1024 * 1024 and len(part) % 4096 == 0,
            "Invalid data-part size")
    master = part[:4096]
    require(hashlib.sha1(master).digest() == header[0x37D:0x391], "Master hash mismatch")
    volume = bytearray()
    at, slot = 4096, 0
    while at < len(part):
        require(slot < 203 and at + 4096 < len(part), "Invalid SVOD subpart")
        table = part[at:at + 4096]
        require(hashlib.sha1(table).digest() == master[slot * 20:(slot + 1) * 20],
                f"Subpart {slot} hash mismatch")
        at += 4096
        blocks = min(204, (len(part) - at) // 4096)
        for block in range(blocks):
            payload = part[at:at + 4096]
            require(hashlib.sha1(payload).digest() == table[block * 20:(block + 1) * 20],
                    f"Data hash mismatch at subpart {slot}, block {block}")
            volume.extend(payload)
            at += 4096
        require(not any(table[blocks * 20:]), "Unexpected hashes after subpart data")
        slot += 1
    require(not any(master[slot * 20:]), "Unexpected trailing master hashes")
    require(len(volume) // 4096 == int.from_bytes(header[0x392:0x395], "big"),
            "Allocated block count mismatch")
    require(len(volume) < 128 * 1024 * 1024, "Unexpected Tube360 volume size")

    def region(offset, size):
        require(0 <= offset <= len(volume) and 0 <= size <= len(volume) - offset,
                "XDVDFS read exceeds volume")
        return bytes(volume[offset:offset + size])

    descriptor = region(0x20 * 2048, 2048)
    magic = b"MICROSOFT*XBOX*MEDIA"
    require(descriptor[:20] == descriptor[0x7EC:] == magic, "Invalid XDVDFS descriptor")
    root_sector, root_size = struct.unpack_from("<II", descriptor, 20)
    files, names, directories = {}, set(), set()

    def directory(sector, size, parent, depth=0):
        require(depth <= 32 and 0 < size <= 262144, "Invalid directory extent")
        require((sector, size) not in directories, "Directory cycle or alias")
        directories.add((sector, size))
        table = region(sector * 2048, size)
        visited = set()

        def entry(offset):
            require(offset not in visited and 0 <= offset <= len(table) - 14,
                    "Invalid or cyclic directory link")
            visited.add(offset)
            left, right, first, length, attributes, name_length = struct.unpack_from("<HHIIBB", table, offset)
            require(name_length and offset + 14 + name_length <= len(table), "Invalid entry name")
            raw = table[offset + 14:offset + 14 + name_length]
            require(all(32 <= c < 127 for c in raw), "Non-ASCII entry name")
            name = raw.decode("ascii")
            require(name not in (".", "..") and "/" not in name and "\\" not in name,
                    "Unsafe entry name")
            path = str(PurePosixPath(parent) / name)
            require(path.casefold() not in names, "Duplicate case-insensitive entry")
            names.add(path.casefold())
            if left:
                entry(left * 4)
            if attributes & 0x10:
                if length:
                    directory(first, length, path, depth + 1)
            else:
                require(length <= 64 * 1024 * 1024, "Payload file is too large")
                files[path] = region(first * 2048, length)
            if right:
                entry(right * 4)

        entry(0)

    directory(root_sector, root_size, "")
    return files, {
        "title_id": header[0x360:0x364].hex(),
        "media_id": header[0x354:0x358].hex(),
        "data_parts": 1,
        "files": {name: hashlib.sha256(data).hexdigest() for name, data in sorted(files.items())},
        "header_sha256": hashlib.sha256(header).hexdigest(),
        "data_sha256": hashlib.sha256(part).hexdigest(),
    }
