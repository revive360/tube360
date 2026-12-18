# Preparing an Xbox release

v0.3.2 / build 7 is prepared locally; creating artifacts does not publish them. The maintainer integrates the final commit, checks the privacy findings and tests installation before publication. The owner’s console results from 2026-11-25 are in [CONSOLE-032-FINAL.md](CONSOLE-032-FINAL.md). Follow the ordered [repository transfer and publication procedure](REPOSITORY-TRANSFER.md), including the raw compatibility gate. See [changelog](../CHANGELOG.md) and [privacy audit](PRIVACY-AUDIT.md).

## App ZIP and 7z

After the [Xbox build](BUILD.md), from the repository root:

```bash
python3 tools/package-xbox.py --version 0.3.2
python3 -m zipfile -t .work/releases/tube360-v0.3.2-xbox360.zip
7z t .work/releases/tube360-v0.3.2-xbox360.7z
(cd .work/releases && sha256sum -c tube360-v0.3.2-xbox360.zip.sha256 tube360-v0.3.2-xbox360.7z.sha256)
```

Both archives contain the same files. Install 7z/7zz on the build host.
The default destination is `.work/releases/`; `--output-dir` and `--build-dir` select alternate directories.
`--app-name` overrides the title detected from the build cache and must match the build. The package contains one `Tube360/` folder with:

- `default.xex`, the stable `tube360-launcher.xex`, and `tube360.xex`, the app, both copied/converted from the current `client/build-x360` build;
- the four Inter and four Noto Sans Arabic TTF weights 300, 400, 600 and 700, with their license notices;
- inactive `settings.example.txt`, `nest.example.txt`;
- `START-HERE.txt`, `LICENSE`, `THIRD_PARTY.md`, third-party notices and a hash manifest.

Only this explicit list is copied. The app's settings, grants, tokens, Cast identity, history, Nest journal,
logs, cookies and machine config never become inputs. Source files used for license notices retain their
copyright statements. `nest.example.txt` starts with host/port and name. Its reader does not support leading comments. The sample addresses are documentation-only;
replace them with the user's real LAN address. Example suffixes remain inactive on installation.

Some prebuilt libraries embed absolute host paths in diagnostic strings. When the XEX contains `/home/…`,
the packager requires the matching linked ELF and the private xsdk `tools/elf2xex.py`. It first regenerates
the original XEX byte-for-byte (refusing a mismatched ELF/converter/title), then replaces `/home/<user>/`
prefixes with equal-length generic `/build/` paths in an ELF copy and converts that copy. String lengths,
ELF addresses and executable instructions are preserved. The original build is untouched. A final scan rejects
remaining home prefixes and `192.168.*` literals in every ZIP member. This check complements the repository
and visual audit; it does not infer whether an arbitrary string is someone's name or a live credential.

`manifest.json` records distribution version, source commit, dirty-tree status, original/packaged XEX hashes,
path replacements and hashes of every other member. ZIP metadata is fixed for repeatability; a clean commit
is required for the coordinator's final distributable. App packaging deliberately does not archive `.git`,
`.work` or an existing console installation.

## Matching source and relink materials

From 0.4.3 the release workflow builds and attaches these itself; nothing is assembled by hand.

- `tube360-source.tar.gz`: `git archive` of this public repository at the release commit. The YouTube core
  (`client/src/yt`, a private submodule) is not part of it.
- `tube360-relink.tar.gz`: one stripped relocatable object per program (`app-tube360.o`,
  `app-tube360-launcher.o`) that exports only the symbols the libraries need, the four FFmpeg archives under
  `ffmpeg-lib/`, the other link inputs (Mbed TLS, curl, libxsdk, SDL3, vulkan4xenon, fribidi as
  `libtube360-text.a`, …), `commands.json`, `relink.py` and `README.txt`. Replace `ffmpeg-lib/*.a` or the fribidi
  archive and run `XSDK_TOOLCHAIN=<prefix> python3 relink.py` inside the attested devkit image recorded in
  `CI-BUILD.json`; convert the resulting ELF files with xsdk's `elf2xex` as the build does. The kit carries no
  core source, no ELF and no rules key (its key library is the empty one).
- `tube360-dependencies-source.tar.gz`: the xsdk, vulkan4xenon and SDL-xenon sources used by the build.

The workflow first relinks with the real objects and checks that the result matches the build's program
layout, then publishes only the kit without the key.

## Integration acceptance

No publication, console upload, reboot or real-device tests are performed by the packager. On the final merged
build the coordinator should install the ZIP to fresh writable storage and check fonts/startup, account sign-in/out, history, library, subscriptions, Music, captions, both HD profiles/output
sizes and original/dubbed audio. Check native phone pairing separately from account login. Test Nest Wi-Fi
recovery and B/exit STOP, then a native sleep shutdown with the owner. Follow the hardware measurements in
[STANDALONE.md](STANDALONE.md#transport-and-qualification). Rebuild and regenerate artifacts after integration.

## Static website candidate

Run `python3 site/build.py` to build from the latest public release. Before v0.3.2 is published, prepare its
local candidate explicitly (the future asset link will only resolve after the coordinator publishes it):

```bash
python3 site/build.py --offline --no-cache-write --version v0.3.2 \
  --download-url https://github.com/revive360/tube360/releases/download/v0.3.2/tube360-v0.3.2-xbox360.zip \
  --size "$(stat -c %s .work/releases/tube360-v0.3.2-xbox360.zip)"
```

`--no-cache-write` keeps final artifact sizes out of the tracked cache while rendering the exact local values.
Runtime GitHub refresh never replaces a prepared page with a different release version. Rebuild after
publication, then inspect both languages at desktop and phone widths before deployment.
See [screenshot provenance](SCREENSHOTS.md).

## Signed release handoff

The release workflow needs two repository secrets: `TUBE360_CORE_TOKEN` (read access to the private core) and
`TUBE360_RULES_KEY_HEX` (the key that seals the rules). It fails early without them, so a pull request from a
fork does not build in CI.

Keep the stable launcher as `default.xex`; the update payload is the sanitized `tube360.xex` attached to the
release, identical to `Tube360/tube360.xex` in the ZIP/7z. Never sign one file and publish another. Build IDs
must be strictly higher than every build already offered, in both binary and manifest.

- **App manifest:** sign `app.json` and publish `app.json` + `app.json.sig` together, unchanged, at the root of
  the public `rules` branch (older apps keep finding new versions there). See [UPDATES.md](UPDATES.md).
- **Rules (0.4.3 and later):** `python3 tools/sign-updates.py --key <ed25519.pem> rules-v2 rules.json --min-app 0.4.3 --output-dir out/`
  (reads the sealing key from `~/.config/tube360/rules-v2.key`) and publish `rules.v2.bin` at
  `https://tube360.hypermind.space/rules/v2/`. The `rules.json` files on the `rules` branch only serve apps up to
  0.4.1 and are retired once 0.4.3 has reached them through the automatic update.

Release assets: `tube360-v<version>-xbox360.zip` and `.7z` with their `.sha256`, `tube360.xex` and `.sha256`,
`SHA256SUMS`, `CI-BUILD.json`, the attestation and the source/relink archives above. Install complete archives
once for older single-XEX installations. Never publish the private signing or sealing keys.
