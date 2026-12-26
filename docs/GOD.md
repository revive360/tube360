## Self-installing GOD package

GOD volumes are read-only. The optional GOD entry point carries a verified normal
release under `payload/`, installs it to writable storage, then launches that
release's normal `default.xex`. Settings, account data, history, logs and the
existing in-app updater remain beside the installed XEXs in `Apps/Tube360GOD`.
The ordinary extracted `Apps/Tube360` installation is separate.

Existing installations are preferred over a fresh drive, so adding an HDD later
does not move a USB user's profile. New installations prefer the internal HDD,
then USB Mass0 through Mass3. The installer stages and hashes the complete
payload before publishing, journals replacement files and preserves unrelated
user data. Its compiled manifest digest binds it to one exact app release.
Subsequent launches retain app updates; missing immutable assets can be repaired
without reinstalling the original XEXs.

The converter is [iso2god-next 1.3.0](https://github.com/georgewoodall82/iso2god-next/tree/fa351288d3bd55187201ebe18150a7057abe721b).
Its command-line package accepts a plain folder with `default.xex`; no ISO or GUI
is needed. Build that pinned source with `cargo build --release --locked -p iso2god-next`
(Rust 1.90 tested), then use the normal pinned Xbox devkit:

```bash
tools/build-god-container.sh .work/releases/tube360-vVERSION-xbox360.zip /path/to/iso2god-next
```

The input must be a clean production app/launcher ZIP with valid member hashes.
The bootstrap builds separately; the verified input app ZIP and its executable
bytes remain unchanged. Output is `tube360-vVERSION-xbox360-god.zip`, containing
one GOD header/data pair under `Content/0000000000000000`, installation notes
and a separate GOD manifest. The packaging reader independently checks the SVOD
hash hierarchy and XDVDFS file tree against every source payload byte.

Copy the ZIP's `Content` folder to the console drive root. Keep the GOD header
and its `.data` folder together, then launch Tube360 from the dashboard.
First launch installs the app; keep its writable `Apps/Tube360GOD` folder for
later launches and saved data. GOD does not change the console's existing
unsigned-homebrew launch requirements. Host installer/format checks do not
prove real dashboard discovery, launch or CRT output; those require console
testing.
