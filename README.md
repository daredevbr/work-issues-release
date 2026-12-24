# Work Issues

> [!IMPORTANT]
> **Your game files stay yours.** We do not publish, host, distribute or link to Rockstar Games or Take-Two game files or assets. These mods and their installers do not edit or replace the official game executable or asset archives on disk. We don't know where you got your files and can't tell you where or how to get them. You must supply your own lawfully obtained copy.
>
> The mods change behavior while the game runs. They write mod files and settings. Work Issues can also record progress through VISE and affect in-game earnings. Back up your saves before playing. Our own contributions are original. Adult Enterprise builds on OStimGTA, and licensed code and components remain credited to their authors. We're independent, with no official affiliation or endorsement. We don't support piracy or intellectual property infringement.

**Three clubs. One very private inbox.** An unofficial, adults-only side job for offline story mode on Windows x64.

Boobie Ike has a shift going spare. Take the offer, pick a club and clock in at the desk. Want to stick to the dance floor? Turn off private dances and extras. Want to see which club actually paid the bills? Your phone keeps the receipts. Jason stays out of it. The secret is part of the story and has no effect on the relationship.

[Download Work Issues 0.5.1](https://github.com/daredevbr/work-issues-release/releases/tag/v0.5.1) · [Install, migrate and play](GUIDE.md) · [Build from source](BUILD.md) · [Credits](NOTICE.md)

## What changed in 0.5.1

Setup now follows the VISE plugin folder on **LARP**. In LARP More Better the usual destination is `bin/plugins`. The two game modules keep their original 0.5.0 identities, settings and interfaces. If you already have one working copy of each module there, keep it. The fix changes where the installer looks and writes.

## First time here?

Start with a working offline installation of **Scarlett 1.0.2.1** on Windows x64. Close the game and launcher. Back up your saves, mod folders and settings.

1. Install the [VISE 0.9.10 Windows runner bundle](https://github.com/letilav0/VISE/releases/tag/v0.9.10) with its own ViceHook 0.30.0 and 1.0.2.1 profile. Keep the bundle together beside `larp.exe`.
2. Install [Adult Enterprise 0.5.1](https://github.com/daredevbr/adult-enterprise-release/releases/tag/v0.5.1) in that runtime. Use AE Animation Manager to add a permitted base and any compatible packs, apply, then choose **Verify**. Look for both standing gestures and a two-person floor entry before playing.
3. Install Work Issues last. Choose one method below. If you used `mods` before, [migrate your settings first](GUIDE.md#moving-from-an-older-layout).

| Download | What to do |
|---|---|
| `WorkIssues-0.5.1-Setup.exe` | Run this outside the game folder. Select the LARP folder or its `bin` folder, check **Install folder**, then choose **Install Work Issues**. Keep this EXE for checks and removal. It needs .NET Framework 4.8. |
| `WorkIssues-0.5.1-Manual.zip` | Extract elsewhere and follow [Manual install](GUIDE.md#manual-install). Copy the contents of `plugins` into the folder selected by VISE. |

The **Source code** button exports the same archive as `WorkIssues-0.5.1-source.zip`. Neither a compiler nor Python is needed to play.

**Verification scope.** The original pair loaded under VISE 0.9.10 in LARP More Better 0.8.1. Installation checks cover the destination, package files and history. A full playthrough and phone navigation on this build remain unverified.

## Your first shift

Finish **Boobie Time**. Once Lucia is back in free roam, look for **New message on Onlygram**. Open Boobie's conversation and choose **Read more** as the messages arrive. When you reach the end, tap **Open QoS**. That's **Queen of Spades**, your club directory and earnings tracker. Already got the invite in this save? Check the chat before waiting for another ping.

| Venue | Where to start |
|---|---|
| Jack of Hearts | Reception just inside the entrance. Two poles on stage. |
| Nine1Nine | The lobby counter. Head upstairs past the booths for the pole. |
| Delights | The ticket window on the right. Finish **First Impressions** as well. The venue must be open in your story. |

Use the work prompt, press **U** or hold **D-pad right** on its own at the desk. Your outfit changes for the shift. Use the same desk to clock out. Leaving the club or switching characters also ends your shift.

## Pick your pace

- Dance on the floor, join the dancers or take an available pole. Default tips are **$10–$50 every 15 seconds** of active dancing.
- Flirt with an available adult customer. Hugs and kisses earn nothing. When you finish, you can talk to that customer again if they're still available.
- A private dance pays **$500 once at 45 seconds**, plus tips. Keep dancing as long as you like. Ending early keeps tips already earned.
- An optional extra uses Adult Enterprise. A completed session pays **$1,000** at the default settings. An interruption doesn't count as a finish.

QoS tracks each club separately. One completed private dance or extra counts as one service. The same customer counts once per shift. Your preferences and stats belong to that save. English and Brazilian Portuguese are included.

## Coming up in 0.6

We're trying a softer finish to hugs and kisses. The new defaults are five seconds for a hug and six for a kiss. Imported timings stay yours, including the current four and five seconds. The **0.5.1** installer keeps the 0.5.0 gameplay defaults.

## Credits and use

This fan project is independent of Rockstar Games and Take-Two. Bring your own legitimate game files and only use animation packs you have permission to use. We don't supply game files, animation packs or third-party proprietary assets, and we don't support piracy or infringement.

Work Issues code and setup are licensed under [GPL-3.0-only](LICENSE). Redistributable SDK headers and other credited material retain their respective terms. See [NOTICE.md](NOTICE.md).
