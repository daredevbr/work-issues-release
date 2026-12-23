# Work Issues 0.5.0 · Notices

Work Issues is an independent, unofficial project. Copyright © 2026 Work Issues contributors. The original mod code, setup and build scripts are offered under the GNU General Public License version 3 only, without warranty. The full license is in `LICENSE`. Third-party materials retain their own licenses.

Use the **Source code** button in the installer for an offline copy of the corresponding source, or download `WorkIssues-0.5.0-source.zip` from the [same release page](https://github.com/daredevbr/work-issues-release/releases/tag/v0.5.0). See `BUILD.md` in the source for the build instructions.

## Included source interfaces and credits

- [Adult Enterprise 0.5.0](https://github.com/daredevbr/adult-enterprise-release/releases/tag/v0.5.0) provides the public C headers for the scene interface (ABI 2) and Onlygram (ABI 1). The source distribution includes the unchanged headers and the project's license under `upstream/AdultEnterprise/`. Obtain the runtime and its compatible content separately.
- [VISE 0.9.8](https://github.com/letilav0/VISE/tree/3e5177ef8791db513c12c6522a041d66af00e963), copyright © 2026 letilav0, provides the SDK interfaces, Game UI declarations, model catalog and ViceHook compatibility declarations. The source distribution includes the required headers, export definition and license. See [VISE MIT license](licenses/VISE-MIT.txt).
- [Kerosene](https://github.com/ACDevkit/Kerosene), copyright © 2026 ACDevkit and contributors, supplied the model data credited in the VISE catalog. See [Kerosene MIT license](licenses/Kerosene-MIT.txt).
- [ViceHook](https://github.com/0x000NULL/vicehook), copyright © 2026 Ethan Aldrich. See [ViceHook MIT license](licenses/ViceHook-MIT.txt). The [clip list](https://github.com/0x000NULL/vicehook/blob/d8f12019bdfceef918055c56d00c7e937dcc3284/menu/cliplist.h) was a reference for animation identifiers. The game calls use the compatibility layer shipped by VISE.
- The VISE native declarations credit ragetools/vi-natives and reditec. ViceHook separately credits the GTA VI NativeDB from ScriptHook VI (modpapi, revision 505c54a) under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). See the [ViceHook attribution and adaptation notes](https://github.com/0x000NULL/vicehook/blob/d8f12019bdfceef918055c56d00c7e937dcc3284/NOTICE.md). Work Issues uses identifiers through the VISE headers. No standalone native database or ViceHook runtime ships here.
- The [club](https://github.com/fxceless/VISF/blob/d49b6134b2e782faa663154b4b8fe4703b484c32/mods/intimacy/src/strip_club.rs) and [relative position](https://github.com/fxceless/VISF/blob/d49b6134b2e782faa663154b4b8fe4703b484c32/mods/intimacy/src/escort.rs) references from VISF informed local measurements. VISF is not a dependency.

## Game and third-party content

Rockstar Games, Take-Two and the authors of the referenced projects do not sponsor or endorse this release. Names and trademarks belong to their respective owners. The software license grants no rights to the game or to anyone else's animation library.

Obtain and use the game, VODKA, VISE, Adult Enterprise and any authorized packs separately. No Rockstar game files, third-party proprietary assets, game saves, animation packs or external runtime binaries are included. This project does not support piracy or infringement.
