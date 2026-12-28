"""Build Work Issues and its two Windows distributions without accessing a game."""
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath
import re
import runpy
import subprocess
from zipfile import ZIP_STORED, ZipFile, ZipInfo

ROOT = Path(__file__).resolve().parent
TOOLS = ROOT / "tools"
OUTPUT = ROOT / "out"
VERSION = "0.6.0"
MODULE_SHA256 = "99961f1ea63dd23fdbd8f7facce8bba9bc95ea36619de38792c31b17bb4a7add"
NAME = "WorkIssues-" + VERSION
PAYLOAD = ("plugins/WorkIssues.asi", "plugins/WorkIssues/WorkIssues.ini",
           "plugins/WorkIssues/locales/en.ini", "plugins/WorkIssues/locales/pt-BR.ini")


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def archive(entries):
    """Keep paths and timestamps independent of the checkout and the build clock."""
    buf = io.BytesIO()
    with ZipFile(buf, "w") as out:
        for path, data in sorted(entries.items()):
            info = ZipInfo(path, (2026, 1, 1, 0, 0, 0))
            info.create_system = 0
            info.external_attr = 0x20
            out.writestr(info, data, compress_type=ZIP_STORED)
    return buf.getvalue()


def sources():
    """Only listed build inputs go into the installer. Never sweep a working folder."""
    names = (TOOLS / "source-list.txt").read_text("utf-8").splitlines()
    require(names == sorted(names) and len(set(n.lower() for n in names)) == len(names),
            "Expected a sorted list of unique source paths")
    files = {}
    for name in names:
        p = PurePosixPath(name)
        path = ROOT / name
        require(re.fullmatch(r"[A-Za-z0-9_./-]+", name) and not p.is_absolute() and
                p.as_posix() == name and not {"..", ".git", "out", "__pycache__"}.intersection(p.parts)
                and path.is_file() and path.resolve(strict=True) == path,
                "Invalid or redirected build input: " + name)
        files[name] = path.read_bytes()
    require("tools/source-list.txt" in files, "Missing source list in build inputs")
    for folder in ("src", "config", "upstream", "tools/setup"):
        for item in (ROOT / folder).rglob("*"):
            if item.is_file():
                require(item.relative_to(ROOT).as_posix() in files,
                        "Add this source to tools/source-list.txt before packaging: " + item.name)
    return files


def manifest(files, payload, source):
    lock = json.loads(files["upstream/AdultEnterprise/validated.json"])
    pin = json.loads(files["tools/provider.json"])
    for header, key, field in (("runtime.h", "sdk_sha256", "sdkSha256"),
                               ("onlygram.h", "onlygram_sdk_sha256", "onlygramSdkSha256"),
                               ("pair_dance.h", "pair_dance_sdk_sha256", "pairDanceSdkSha256")):
        require(sha(files["upstream/AdultEnterprise/include/ae/" + header]).upper() == lock[key] == pin[field].upper(),
                "SDK header differs from release: " + header)
    require(pin["version"] == VERSION and lock["provider_sha256"] == pin["sha256"].upper() and
            lock["provider_manifest_sha256"] == pin["manifestSha256"].upper(), "Incorrect AE release")
    require(set(lock) == {"provider_sha256", "provider_manifest_sha256", "sdk_sha256",
                          "onlygram_sdk_sha256", "pair_dance_sdk_sha256"} and
            all(re.fullmatch("[A-F0-9]{64}", value) for value in lock.values()), "Invalid AE SDK lock")
    return {"schema": 3, "name": "Work Issues", "version": VERSION, **lock,
            "source_sha256": sha(source).upper(), "host": json.loads(files["tools/host.json"]),
            "files": [{"path": n, "sha256": sha(payload[n]).upper()} for n in PAYLOAD]}


def folder(parent, name):
    path = parent / name
    require(path.resolve() == path, "Refusing redirected output: " + name)
    path.mkdir(exist_ok=True)
    return path


def main():
    require(os.name == "nt", "Use Windows x64, Visual Studio 2022 and the desktop .NET Framework.")
    files = sources()
    require(("project(WorkIssues VERSION " + VERSION + " ") in files["CMakeLists.txt"].decode("utf8"),
            "Wrong module version")
    output = folder(ROOT, "out")
    dist = output / "release"
    require(not dist.exists(), "Keep your old out/release folder elsewhere before building again.")
    native = folder(output, "native")
    args = ["cmake", "-S", str(ROOT), "-B", str(native), "-G", "Visual Studio 17 2022", "-A", "x64",
            "-DVISE=" + str(ROOT / "upstream/VISE"),
            "-DAE_SDK=" + str(ROOT / "upstream/AdultEnterprise/include")]
    subprocess.run(args, check=True)
    subprocess.run(["cmake", "--build", str(native), "--config", "Release", "--target", "WorkIssues",
                    "--parallel", "3"], check=True)
    plugin = (native / "Release/WorkIssues.asi").read_bytes()
    require(sha(plugin) == MODULE_SHA256, "Unexpected ASI. Check the reference compiler and source snapshot.")
    for symbol in (b"AdultEnterpriseGetApi", b"AdultEnterpriseGetOnlygram", b"WorkIssuesOnlygramV1"):
        require(symbol + b"\0" in plugin, "Missing required interface: " + symbol.decode("ascii"))
    payload = {PAYLOAD[0]: plugin}
    for path in PAYLOAD[1:]:
        payload[path] = files["config/" + path.removeprefix("plugins/WorkIssues/")]
    src = archive({NAME + "-source/" + n: b for n, b in files.items()})
    meta = manifest(files, payload, src)
    shared = {k: b for k, b in files.items()
              if k in ("LICENSE", "NOTICE.md", "GUIDE.md", "GUIA.md") or k.startswith("licenses/")}
    resources = {**shared, **{"payload/" + n: b for n, b in payload.items()},
                 "manifest.json": (json.dumps(meta, ensure_ascii=False, indent=2) + "\n").encode("utf8")}
    folder(output, "setup")
    compiler = runpy.run_path(str(TOOLS / "setup_build.py"))
    exe = compiler["assemble"](resources, meta, src, files["tools/return-098.json"], files["tools/return-099.json"])
    require(sources() == files, "Source files changed during the build. Please rebuild.")
    manual = archive({**shared, **payload})
    artifacts = {NAME + "-Setup.exe": exe, NAME + "-Manual.zip": manual, NAME + "-source.zip": src}
    sums = "".join(sha(b) + "  " + n + "\n" for n, b in sorted(artifacts.items()))
    dist.mkdir()
    for name, data in {**artifacts, "SHA256SUMS.txt": sums.encode("ascii")}.items():
        with (dist / name).open("xb") as f:
            f.write(data)
    print(sha(plugin), " WorkIssues.asi")
    print(sums, end="")


if __name__ == "__main__":
    main()
