# Building Work Issues 0.6.0

Use the root of the extracted `WorkIssues-0.6.0-source.zip` on Windows x64. A short, writable local path outside the game folders is recommended. The archive includes the required headers, catalog, import definition, receipts for supported upgrade paths, license texts and resource files. You can build offline without game files, installed mods or animation packs.

## Tools

Use Visual Studio 2022 with Desktop development with C++, CMake 3.24 or newer, a Windows SDK, Python 3.10 or newer, .NET Framework 4.8 and a .NET SDK with Roslyn. No third-party Python packages are needed. The reference build used CPython 3.14.6, CMake 4.3.4, MSVC 19.44.35228 (v143), Windows SDK 10.0.26100.0 and .NET SDK 10.0.302. The installer build selects the newest installed Roslyn SDK.

## Reproduce the distribution

Open PowerShell at the folder containing `build.py` and run

```powershell
py -3.14 -I -B -S -X utf8 build.py
```

The script builds the Release x64 target with CMake, creates a ViceHook import library from its definition, checks the compiled ASI, assembles the installer and writes the following files to a new `out/release` directory. It never starts the game or installs the mod.

| File | Contents |
|---|---|
| `WorkIssues-0.6.0-Setup.exe` | Standalone installer, settings migration, rollback and matching source export |
| `WorkIssues-0.6.0-Manual.zip` | Four files under `plugins/`, both guides, notices and licenses |
| `WorkIssues-0.6.0-source.zip` | The corresponding source in a single `WorkIssues-0.6.0-source/` directory |
| `SHA256SUMS.txt` | SHA-256 of the three artifacts above |

Use a fresh extraction when repeating a build. Compare the resulting index with the supplied index. Use `Get-FileHash -Algorithm SHA256` to check each artifact. In the English installer, choose **Source code** or run `.\out\release\WorkIssues-0.6.0-Setup.exe --lang en --export-source PATH.zip` with an unused destination. The Portuguese button is **Código-fonte**. The language option changes human-readable messages only. Omitting it keeps command output in Portuguese. That archive should be byte-identical to the separate source ZIP.

For deterministic builds the archive uses the stored ZIP method, sorted paths, fixed timestamps and preserved line endings. The source list is in `tools/source-list.txt`. Toolchain differences or changes to source bytes may affect the hashes. The reference ASI has SHA-256 `99961f1ea63dd23fdbd8f7facce8bba9bc95ea36619de38792c31b17bb4a7add`. For a modified build use a separate folder and update its version and reference hash after reviewing the new module.

## Interface versions

The build uses VISE 1.1.0 headers, the VISE compatibility definition for ViceHook 0.34.0 and the public Adult Enterprise 0.6.0 headers for scene ABI 2, Onlygram ABI 1 and pair dance. The exact AE module, manifest and header fingerprints are in `tools/provider.json`. The original module and manifest are required at installation. The build does not need either binary. The four host digests in `tools/host.json` document the reference bundle. The installer checks the destination structure and records the VISE files it finds.

See [Notices](NOTICE.md) and the license files in this tree.
