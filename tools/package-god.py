#!/usr/bin/env python3
"""Bundle one verified XEX release with its writable-storage GOD bootstrap."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path, PurePosixPath
import re
import stat
import subprocess
import tempfile
import zipfile

from god_archive import read_god, require

ROOT = Path(__file__).resolve().parents[1]
VERSION = re.compile(r"[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9.-]+)?")


def sha(data):
    return hashlib.sha256(data).hexdigest()


def canonical(data):
    return (json.dumps(data, sort_keys=True, separators=(",", ":")) + "\n").encode()


def source_release(path):
    files, seen, total = {}, set(), 0
    with zipfile.ZipFile(path) as archive:
        require(len(archive.infolist()) <= 256, "Too many app release members")
        for entry in archive.infolist():
            require(not entry.is_dir() and entry.filename.startswith("Tube360/"),
                    "Expected one Tube360 app folder")
            name = entry.filename[len("Tube360/"):]
            parts = PurePosixPath(name).parts
            require(parts and not name.startswith("/") and "\\" not in name and
                    all(p not in (".", "..") and 0 < len(p) <= 255 for p in parts) and
                    all(32 <= ord(c) < 127 for c in name), "Unsafe app release name")
            require(str(PurePosixPath(name)) == name and name.casefold() not in seen,
                    "Duplicate or noncanonical app release name")
            require(not stat.S_ISLNK(entry.external_attr >> 16), "Release symlink refused")
            require(0 <= entry.file_size <= 64 * 1024 * 1024, "App file is too large")
            total += entry.file_size
            require(total <= 120 * 1024 * 1024, "App release is too large")
            seen.add(name.casefold())
            files[name] = archive.read(entry)
    manifest = json.loads(files["manifest.json"])
    require(manifest["layout"] == "launcher+app" and manifest["test_only"] is False and
            manifest["source_dirty"] is False, "Only clean production app releases are accepted")
    require(VERSION.fullmatch(manifest["version"]) and
            re.fullmatch("[0-9a-f]{40}", manifest["source_commit"]), "Invalid app version/source")
    require(manifest["title_id"] == "0x58545542", "Unexpected app title ID")
    require(set(files) == set(manifest["files"]) | {"manifest.json"}, "App member set mismatch")
    for name, digest in manifest["files"].items():
        require(sha(files[name]) == digest, f"App hash mismatch: {name}")
    require(files["default.xex"].startswith(b"XEX2") and files["tube360.xex"].startswith(b"XEX2")
            and files["default.xex"] != files["tube360.xex"], "Expected distinct app/launcher")
    for weight in (300, 400, 600, 700):
        for prefix in ("inter", "noto-sans-arabic"):
            require(f"{prefix}-{weight}.ttf" in files, "Missing bundled font")
    return files, manifest


def prepare(app_zip, directory):
    files, app = source_release(app_zip)
    payload = canonical({
        "schema": 1, "version": app["version"], "source_commit": app["source_commit"],
        "files": [{"path": name, "size": len(data), "sha256": sha(data)}
                  for name, data in sorted(files.items())],
    })
    folder = directory / (app["version"] + "-" + sha(payload)[:12])
    folder.mkdir(parents=True, exist_ok=True)
    stage = folder / "source"
    stage.mkdir(exist_ok=True)
    for name, data in files.items():
        target = stage / "payload" / name
        target.parent.mkdir(parents=True, exist_ok=True)
        require(not target.is_symlink(), "Staging symlink refused")
        target.write_bytes(data)
    (stage / "god-payload.json").write_bytes(payload)
    record = {
        "version": app["version"], "app_source_commit": app["source_commit"],
        "app_zip_sha256": sha(app_zip.read_bytes()), "manifest_sha256": sha(payload),
        "source": str(stage.resolve()), "work": str(folder.resolve()), "payload_files": len(files),
    }
    (folder / "input.json").write_bytes(canonical(record))
    return stage, record


def package(args, stage, record):
    # The original app archive remains immutable. Only the separately built
    # bootstrap is the root executable of the virtual disc.
    spec = importlib.util.spec_from_file_location("package_xbox", ROOT / "tools/package-xbox.py")
    helper = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(helper)
    bootstrap, original, replaced = helper.clean_xex(
        args.build_dir, args.xex_converter, "Tube360", "tube360-god-bootstrap")
    require(record["manifest_sha256"].encode() in bootstrap,
            "Bootstrap does not embed this exact payload manifest digest")
    require(b"Apps/Tube360GOD" in bootstrap or b"Apps\\Tube360GOD" in bootstrap,
            "Bootstrap writable-install path is absent")
    (stage / "default.xex").write_bytes(bootstrap)
    expected = {str(p.relative_to(stage)): p.read_bytes()
                for p in stage.rglob("*") if p.is_file()}
    require(len(expected) == record["payload_files"] + 2, "Unexpected files in GOD source")
    for name, data in expected.items():
        require(not helper.HOME_PREFIX.search(data) and not helper.PRIVATE_IP.search(data),
                f"Private machine data found in GOD source: {name}")
    revision = subprocess.check_output(["git", "-C", str(ROOT), "rev-parse", "HEAD"], text=True).strip()
    require(not subprocess.check_output(["git", "-C", str(ROOT), "status", "--porcelain"]),
            "Commit source changes before final GOD packaging")
    version = subprocess.check_output([str(args.iso2god), "--version"], text=True).strip()
    require(version == "iso2god-next 1.3.0", "Expected the pinned iso2god-next 1.3.0")
    args.output_dir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="god-output-", dir=Path(record["work"])) as tmp:
        converted = Path(tmp) / "converted"
        command = [str(args.iso2god), "--game-title", "Tube360", "--no-icon", str(stage), str(converted)]
        run = subprocess.run(command, check=True, capture_output=True, text=True)
        (Path(record["work"]) / "conversion.log").write_text(run.stdout + run.stderr)
        headers = list(converted.glob("58545542/00007000/*"))
        headers = [p for p in headers if p.is_file()]
        require(len(headers) == 1, "Expected exactly one GOD header")
        contents, verification = read_god(headers[0])
        require(contents == expected, "GOD file tree differs from the verified source bytes")
        public_record = {key: value for key, value in record.items() if key not in ("source", "work")}
        report = {
            **public_record, "format": "GOD with writable-storage bootstrap", "bootstrap_source_commit": revision,
            "bootstrap_sha256": sha(bootstrap), "bootstrap_original_sha256": sha(original),
            "bootstrap_home_prefix_replacements": replaced, "converter_version": version,
            "converter_sha256": sha(args.iso2god.read_bytes()), "verification": verification,
            "console_tested": False,
        }
        external = {}
        for path in converted.rglob("*"):
            if path.is_file():
                external["Content/0000000000000000/" + str(path.relative_to(converted))] = path.read_bytes()
        external["GOD-manifest.json"] = canonical(report)
        external["START-HERE-GOD.txt"] = (
            f"Tube360 {record['version']} - self-installing GOD\n\n"
            "Copy the Content folder to the root of an Xbox HDD or configured USB storage.\n"
            "Keep the GOD header and its .data folder together. Launch Tube360 from the dashboard.\n"
            "On first launch it installs the bundled app to Apps/Tube360GOD on writable storage.\n"
            "An existing install is reused; new installs prefer the HDD, then USB.\n"
            "Settings, account data, history, logs and updates live in that writable folder.\n"
            "The ordinary Apps/Tube360 installation is separate. Keep the writable install folder.\n"
            "Later launches preserve in-app updates and saved data. A new GOD bundle updates its files.\n"
            "Includes the 4:3 display correction, Screen calibration and Automatic update checks setting.\n"
            "The package, installer and extracted payload were checked on Ubuntu; console launch is unverified.\n"
            "The Xbox still needs its existing unsigned-homebrew launch support.\n"
            "App licences and privacy information are bundled inside payload/docs and payload/licenses.\n"
        ).encode()
        if args.stage_only:
            output = args.output_dir / f"tube360-v{record['version']}-xbox360-god"
            require(not output.exists() and not output.is_symlink(),
                    "Unpacked GOD stage already exists; refusing to replace it")
            with tempfile.TemporaryDirectory(prefix="god-stage-", dir=args.output_dir) as tmp:
                pending = Path(tmp) / "stage"
                pending.mkdir()
                for name, data in sorted(external.items()):
                    target = pending / name
                    target.parent.mkdir(parents=True, exist_ok=True)
                    target.write_bytes(data)
                os.rename(pending, output)
            (Path(record["work"]) / "verification.json").write_bytes(canonical(report))
            print(json.dumps({"stage": str(output.resolve()), "files": sorted(external),
                              "god_files": len(external), "payload_files": record["payload_files"],
                              "disc_files": len(contents), "source": str(stage.resolve())}))
            return
        output = args.output_dir / f"tube360-v{record['version']}-xbox360-god.zip"
        fd, temporary = tempfile.mkstemp(prefix=output.name + ".", dir=args.output_dir)
        try:
            with os.fdopen(fd, "wb") as stream, zipfile.ZipFile(
                    stream, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
                for name, data in sorted(external.items()):
                    entry = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
                    entry.compress_type = zipfile.ZIP_DEFLATED
                    archive.writestr(entry, data)
            os.replace(temporary, output)
        finally:
            if os.path.exists(temporary):
                os.unlink(temporary)
        digest = sha(output.read_bytes())
        output.with_suffix(".zip.sha256").write_text(f"{digest}  {output.name}\n")
        (Path(record["work"]) / "verification.json").write_bytes(canonical(report))
        print(json.dumps({"zip": str(output.resolve()), "sha256": digest,
                          "god_files": len(external), "payload_files": record["payload_files"],
                          "disc_files": len(contents),
                          "source": str(stage.resolve())}))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--app-zip", required=True, type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--prepare-only", action="store_true")
    mode.add_argument("--stage-only", action="store_true",
                      help="Verify and emit an unpacked GOD directory without creating a ZIP")
    parser.add_argument("--work-dir", type=Path, default=ROOT / ".work/god")
    parser.add_argument("--output-dir", type=Path, default=ROOT / ".work/releases")
    parser.add_argument("--iso2god", type=Path, default=ROOT / ".work/tools/iso2god-next/target/release/iso2god-next")
    parser.add_argument("--build-dir", type=Path, default=ROOT / ".work/god-build")
    parser.add_argument("--xex-converter", type=Path, default=ROOT / ".work/native-display/xsdk/tools/elf2xex.py")
    args = parser.parse_args()
    args.app_zip = args.app_zip.resolve()
    args.iso2god = args.iso2god.resolve()
    stage, record = prepare(args.app_zip, args.work_dir.resolve())
    if args.prepare_only:
        print(json.dumps(record))
    else:
        package(args, stage, record)


if __name__ == "__main__":
    main()
