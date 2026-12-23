# Building Work Issues 0.5.0

This source tree builds the x64 game module, Windows installer and manual package. All required mod source, interface headers, build inputs and installer resources are included. No game, installed mod, private repository, account or animation library is required to build.

## Toolchain

Use Windows x64, Python 3.10 or newer, CMake 3.24 or newer, Visual Studio 2022 with Desktop development with C++, a Windows SDK, .NET Framework 4.8 and a .NET SDK with Roslyn. Build in a short, writable local path outside the game and VODKA. No Python packages are needed.

The reference build uses Python 3.12.14 with zlib 1.3.2, CMake 4.3.4, MSVC 19.44.35228.0 (v143), Windows SDK 10.0.26100.0 and .NET SDK 10.0.302. The compiler script chooses the newest installed Roslyn SDK. Different SDKs, compression libraries or line endings can change the final hashes.

## Compile

Open PowerShell in the folder that contains this file and run

```powershell
python -I -B -S -X utf8 build.py
```

The script configures a Release x64 build, generates a ViceHook import library locally from the included definition, builds the module and embeds the four game-facing files and corresponding source archive in the EXE. It does not start an installer, access your saves or deploy anything. The output folder is `out/release`. Keep a previous release folder elsewhere before repeating a build.

- `WorkIssues-0.5.0-Setup.exe` is the standalone setup program.
- `WorkIssues-0.5.0-Manual.zip` contains the four mod files under `mods/`, the guide and notices.
- `WorkIssues-0.5.0-source.zip` contains the complete build inputs for both downloads.
- `SHA256SUMS.txt` records the three release digests.

## Check your build

Run this from the source root. The comparison file should come from a trusted release. Comparing a build to its own newly generated list only detects changes made afterwards.

```powershell
$checks = Get-Content -LiteralPath .\out\release\SHA256SUMS.txt
foreach ($line in $checks) {
    $hash, $file = $line -split '  ', 2
    $actual = Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path .\out\release $file)
    if ($actual.Hash -ne $hash) { throw "Hash mismatch for $file" }
}
Get-FileHash -Algorithm SHA256 -LiteralPath .\out\native\Release\WorkIssues.asi
```

The tested game module has SHA-256 `6f0f7aabb7ac7f2c765104a281ffd4593f88e33584456950383ee2abf0382a8d`. You can also use **Source code** in the installer and compare the exported ZIP with the published source ZIP.

## Source map

- `src/core` contains job rules, save data, payments and phone state.
- `src/host` runs the game script, processes prompts and uses the VISE interfaces.
- `src/content` holds location, cast, clothing and activity definitions.
- `src/provider` talks to the Adult Enterprise scene and phone services.
- `config` holds the default INI and both language files.
- `tools/setup` contains the Windows installer, UI, icon generator, settings migration and recovery journal. `tools/setup_build.py` builds these with Roslyn.
- `tools/host.json` and `upstream/AdultEnterprise/validated.json` contain compatibility checks for the tested host and provider. No runtime binaries are included.
- `tools/source-list.txt` lists all files to include in the source archive, including the list itself. Update it if you add files. Keep it sorted and use forward slashes.

A modified build may produce a different payload. Keep your build separate and do not overwrite an existing managed installation with modified files. Read [the license](LICENSE) and [third-party notices](NOTICE.md) before redistribution.
