# Work Issues 0.6.0 · Notices

Work Issues is an independent, unofficial project. Copyright © 2026 Work Issues contributors. The original mod code, setup and build scripts are offered under the GNU General Public License version 3 only, without warranty. The full license is in `LICENSE`. Third-party materials retain their own licenses.

The **Source code** button exports the same archive as `WorkIssues-0.6.0-source.zip`. Build instructions are in `BUILD.md`. The distribution includes the corresponding sources for the WI program and installer, with their build scripts.

On 28 December 2026 the Work Issues contributors prepared version 0.6.0, including the career and phone changes, work outfits, service limits, pause handling and VISE plugin selection on LARP and VODKA. Use the effective `plugins_dir` from the selected copy's `[vise]` section. Remove an older edition with its original tools before switching. See [English instructions](GUIDE.md) or [instruções em português](GUIA.md).

## Included source interfaces and credits

- Adult Enterprise 0.6.0 provides scene ABI 2, Onlygram ABI 1 and the pair dance extension. The source archive contains its unmodified public headers and license under `upstream/AdultEnterprise/`. The module, the installer and the animation library are separate. The exact hashes of the compatible headers, module and manifest are in `tools/provider.json` in the source archive.
- [VISE 1.1.0](https://github.com/letilav0/VISE/tree/e447e6cd609ea392f3ad6ba88ffd07c0f780cb84), copyright © 2026 letilav0, provides the SDK interfaces, Game UI declarations, model catalog and ViceHook compatibility declarations. The source distribution includes the required headers, export definition and license. See [VISE MIT license](licenses/VISE-MIT.txt).
- [Kerosene](https://github.com/ACDevkit/Kerosene), copyright © 2026 ACDevkit and contributors, supplied the model data credited in the VISE catalog. See [Kerosene MIT license](licenses/Kerosene-MIT.txt).
- [ViceHook](https://github.com/0x000NULL/vicehook), copyright © 2026 Ethan Aldrich. See [ViceHook MIT license](licenses/ViceHook-MIT.txt). The [clip list](https://github.com/0x000NULL/vicehook/blob/d8f12019bdfceef918055c56d00c7e937dcc3284/menu/cliplist.h) was a reference for animation identifiers. The game calls use the compatibility layer shipped by VISE.
- The VISE native declarations credit ragetools/vi-natives and reditec. ViceHook separately credits the GTA VI NativeDB from ScriptHook VI (modpapi, revision 505c54a) under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). See the [ViceHook attribution and adaptation notes](https://github.com/0x000NULL/vicehook/blob/d8f12019bdfceef918055c56d00c7e937dcc3284/NOTICE.md). Work Issues uses identifiers through the VISE headers. No standalone native database or ViceHook runtime ships here.
- The [club](https://github.com/fxceless/VISF/blob/d49b6134b2e782faa663154b4b8fe4703b484c32/mods/intimacy/src/strip_club.rs) and [relative position](https://github.com/fxceless/VISF/blob/d49b6134b2e782faa663154b4b8fe4703b484c32/mods/intimacy/src/escort.rs) references from VISF informed local measurements. VISF is not a dependency.

## Game and third-party content

Rockstar Games, Take-Two and the authors of the referenced projects do not sponsor or endorse this release. Names and trademarks belong to their respective owners. The software license grants no rights to the game or to anyone else's animation library.

Obtain and use the game, LARP or VODKA, VISE, Adult Enterprise and any authorized packs separately. No Rockstar game files, third-party proprietary assets, game saves, animation packs or external runtime binaries are included. This project does not support piracy or infringement.
