# Work Issues 0.6.0

> [!IMPORTANT]
> **Your game files stay yours.** We do not publish, host, distribute or link to Rockstar Games or Take-Two game files or assets. These mods and their installers do not edit or replace the official game executable or asset archives on disk. We don't know where you got your files and can't tell you where or how to get them. You must supply your own lawfully obtained copy.
>
> The mods change behavior while the game runs. They write mod files and settings. Work Issues can also record progress through VISE and affect in-game earnings. Back up your saves before playing. Our own contributions are original. Adult Enterprise builds on OStimGTA, and licensed code and components remain credited to their authors. We're independent, with no official affiliation or endorsement. We don't support piracy or intellectual property infringement.

**An offline side job for Lucia.** Boobie has an opening at Jack of Hearts. Check the offer in Onlygram, take the audition and choose your own shifts. QoS keeps the club listings, earnings and career progress on Lucia's phone. This unofficial mod is for adults.

[Installation and play guide](GUIDE.md) · [Guia em português](GUIA.md) · [Build from source](BUILD.md) · [Credits](NOTICE.md)

## What's new in 0.6.0

- A dedicated QoS app and a private Onlygram conversation, with a link back to the career screen.
- An audition at Jack of Hearts, 20 levels, four pay tiers and three optional reviews. Set club rates, client preferences and services in QoS.
- Reactions to flirting, more outfit choices, a countdown during private dances and recovery of Lucia's everyday outfit after work.
- A shared limit across all three clubs. The first of four private dances or two Extras ends regular bookings until Lucia is off duty and eight in-game hours have passed since the last service.
- One Windows x64 installer for LARP, More Better and VODKA. It follows the active VISE plugin folder and keeps the install history in the selected runtime.

## Before playing

Keep a separate save from before the upgrade. Close the game and launcher. [Remove previous editions](GUIDE.md#updating-and-removal) with their original tools before replacing the pair. If you use a manual installation, keep the previous files and settings in a separate backup.

1. Use the complete Windows VISE bundle for Scarlett 1.0.2.1, with its own ViceHook and profile. VISE 1.1.0 or newer is recommended. Other versions may not work.
2. Install the matching Adult Enterprise 0.6.0 first. Its Setup downloads and converts the OStimNG base if missing. For an AE manual installation, open `AE-Animation-Manager.exe` for the first base.
3. Run `WorkIssues-0.6.0-Setup.exe` and select the same copy. You can switch between **English** and **Português (Brasil)** without changing in-game settings. For [manual installation](GUIDE.md#manual-install), copy the contents of the manual archive's `plugins` directory to the real plugin folder. The default is `bin/plugins` on More Better and `plugins` next to the runner on standalone LARP or VODKA.
4. In free roam as Lucia, open **QoS → Stripper**. With the default settings, the message arrives after **Boobie Time**. Talk to the hostess at either Jack desk after reading the invitation.

The source archive includes the mod, installer, build scripts, configuration, both languages and the necessary SDK inputs. For English command output, use `--lang en`, for example `WorkIssues-0.6.0-Setup.exe --lang en --action Status --runner "D:\Copies\LARP"`. The **Source code** button exports the same bytes. Original Work Issues code is licensed under [GPL-3.0-only](LICENSE). See [NOTICE.md](NOTICE.md) for third-party credits and terms.

