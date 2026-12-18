# Tube360 art in Aurora

Aurora shows a cover, a background and an icon for every title. For homebrew those come from the XboxUnity site, which does not
accept homebrew art, so Aurora keeps a 2048-byte placeholder for each file in its own game folder. Tube360 puts its own art there.

## What the app does

A few seconds after it opens (`client/src/aurora_art.hpp`, one background thread, low priority, started after the first frame):

1. Finds Aurora. The `Default` of the `[Paths]` section of `launch.ini` on usb0, hdd, usb1 and usb2 (that is where DashLaunch says Aurora is),
   then `usb0:/Aurora`, `hdd:/Aurora`, `usb1:/Aurora` and `usb2:/Aurora`.
2. Lists `<Aurora>/Data/GameData` and enters only folders named `58545542_` plus eight hexadecimal digits (Tube360's title id and Aurora's
   content id). Nothing is created: no folder, no `Data`, no `GameData`.
3. In each folder, for `GC58545542.asset` (cover), `BK58545542.asset` (background) and `GL58545542.asset` (icon and banner), replaces
   **only** a missing file or Aurora's placeholder: exactly 2048 bytes, an `RXEA` header and no size in it (neither the texture total nor
   any of the 25 entries). All 27 placeholders measured on a console on 2026-12-06 are `RXEA`, version 1 and zeros. Any other file,
   2048 bytes with other content included, is real art or not ours and stays as it is.
4. Writes to `<file>.tmp` (created, never overwritten), flushes it to the disk (`fsync`; on the console `NtFlushBuffersFile` on the handle) and
   closes it, checks that the target is still replaceable, renames it over the target and reads the
   result back byte by byte. If the read-back differs the file is removed so Aurora recreates its placeholder.

A second run finds only real art and writes nothing, not even a modification time. The art never has 2048 bytes (the app refuses it), otherwise
every run would replace its own file again.

It never blocks the app: the thread sleeps five seconds first, checks a stop flag between 64 KiB writes, swallows exceptions, and on exit the
app waits at most one second for it before letting go (a write stuck on a slow USB stick cannot hold the console). Once the app is leaving,
the thread logs nothing.

To turn it off, create an empty `no-aurora-art.txt` beside `default.xex`. Everything is logged as `aurora-art: ...` (one line per folder and a
summary), e.g. `aurora-art: usb0:/Aurora/58545542_0000003F GC=gravou BK=gravou GL=manteve`.

On the PC there is no Aurora: the default roots (`usb0:/Aurora`, ...) are relative paths that do not exist, so the app finds nothing and creates nothing. Tests point it at a fake tree with `XT_AURORA_ROOT` and drop the delay with `XT_AURORA_DELAY_MS`; both variables are ignored in the console build.

## Why the art travels inside `tube360.xex`

The automatic update replaces only `tube360.xex` (its manifest has one url, size and sha256). Art next to the app would never update, so the three
`.asset` files (1.7 MB) are compressed with zlib into the XEX (about 120 KB, `tools/embed-aurora-art.py`, `client/aurora.cmake`), the same way the
fonts are embedded. The app inflates one only when a folder needs it and checks size, the `RXEA` header and an FNV-1a hash first. The release package
also carries `aurora-art/` (the three files and a README) for placing them by hand.

## The art

`art/aurora/` holds the PNGs (`gc.png` 900x600, `bk.png` 1280x720, `icone.png` 256x256, `icone64.png` 64x64, `banner.png` 420x95) and the `.asset`
files built from them. `source/` holds the HTML of each image and `render.cjs`. The cover says what the app is ("YouTube on Xbox 360") in text; there
is no YouTube logo and no Microsoft logo.

```
node art/aurora/source/render.cjs out        # PLAYWRIGHT_CORE=<playwright-core folder> CHROME=<chrome>; gc, bk, icone and banner PNG
python3 -c "from PIL import Image; Image.open('out/icone.png').convert('RGBA').resize((64, 64), Image.LANCZOS).convert('RGB').save('out/icone64.png')"
cp out/*.png art/aurora/
python3 tools/aurora-art.py build            # PNG -> .asset (needs ImageMagick; single thread, the DXT5 encoder is not deterministic otherwise)
python3 tools/aurora-art.py check            # header and pixels of every .asset against its PNG (Pillow only)
```

The `.asset` files in the repository are the ones copied by hand into Aurora's folder and accepted on a console, built from the same PNG (XboxUnity has no
Tube360 art, so Aurora never downloaded any; only the sizes match what it downloads for other titles). A rebuild can differ from them
by a byte in the DXT5 blocks, so `check` compares the header byte for byte and the pixels with a tolerance instead. Only these four sizes were seen on the
console; another size needs a real `.asset` from Aurora measured first (`tools/aurora-art.py` explains the header).

## What was not tested on a console

Everything above runs against a fake Aurora tree (`tests/aurora-art/`). Not seen on a console: that Aurora shows art written this way on its next
scan (the files are the ones the console already accepted, written by the app instead of by hand), the real `launch.ini` paths of other setups, and the real
time the write takes on a slow USB stick.
