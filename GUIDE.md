# Work Issues 0.6.0 · Installation and player guide

[Guia em português](GUIA.md) · [Notices and credits](NOTICE.md)

For adults using offline story mode on Windows x64. Use your own legally obtained game files. Work Issues (WI) adds Lucia's job, club shifts, earnings and career progress. Adult Enterprise (AE) runs the scenes and hosts the phone apps. Too Much Hot Together is optional.

**Before installing or switching versions**, finish the current scene and shift. Wait for Lucia's everyday outfit to return. Save in a separate slot and close the game and launcher. Back up saves, mod folders, settings, translations, manager histories, animation packs and favorites. Keep your old installers. If you already have WI, read [Updating and removal](#updating-and-removal) first.

## Where the files go

Start with a working Scarlett 1.0.2.1 installation. Install the complete Windows x64 VISE runner bundle with its bundled ViceHook and game profile. **VISE 1.1.0 or newer is recommended. Other versions may not work.** The installer checks the structure of the installed files. A version number alone cannot establish compatibility in game.

| Runner | Folder to select | Default plugin folder |
|---|---|---|
| LARP More Better | The More Better folder or its `bin` folder containing the LARP executable | `bin/plugins` |
| Standalone LARP | The folder containing the LARP executable | `plugins` |
| VODKA | The folder containing `vodka.exe` | `plugins` |

Use separate roots for the two runners. The effective path comes from `plugins_dir` in the `[vise]` section of `vise.ini`, next to `vise_core.dll`. With `plugins_dir=extras/asi`, the destination is `bin/extras/asi` on More Better and `extras/asi` beside `vodka.exe` on VODKA. The directory must already exist. Use a short local path under 150 characters with no links.

Leave VISE phone, text and save services enabled. Use its original `profiles/1.0.2.1.json`, frame ticks and the bundle's own DLLs. Turn off clean launch in More Better. Remove conflicting copies of either ASI from other plugin folders and the runner's `mods` directory using their original installation method. A VISE package can take priority over a standalone plugin. If Setup flags a `vise.mod.json`, check the named package and disable the conflicting package in VISE before continuing.

## Install

Install AE before WI. Use one installation method for each module. Keep both ASIs side by side in the same VISE plugin folder.

1. Run **AdultEnterprise-0.6.0-Setup.exe** outside the game directory. Select your runner. When the base library is missing, AE downloads and converts the OStimNG base automatically. Let that finish. If installing AE manually instead, follow its manual and open **AE-Animation-Manager.exe** to get the first base. Preserve any existing library.
2. For the WI installer, run **WorkIssues-0.6.0-Setup.exe** outside the game folder. It uses .NET Framework 4.8. Setup starts in Brazilian Portuguese on Portuguese-language systems and in English otherwise. Switch between **Português (Brasil)** and **English** at the top of the window. Your folder and choices stay in place. This only changes the installer language for this session. Your game language and INI files stay as they are. Select **Browse…** to find your copy, then check **Destination**. **LMB default** selects the usual More Better installation, so browse explicitly when testing a separate copy.
3. Select **Install Work Issues**. If offered, use **Yes** to import your custom settings from the matching last removal. Select **Check files** to check the installed files. **Details** shows the expected AE module and manifest hashes. Keep both installers outside the game folder for updates and removal. Leave the `WorkIssues.backup` and `AdultEnterprise.backup` histories next to the runner executable.
4. To verify animations or add compatible packs, close the game and use **AE-Animation-Manager.exe**. An Extra needs a compatible opening for both participants. The WI file check does not test the animation catalog.

### Manual install

Extract **WorkIssues-0.6.0-Manual.zip** to a separate folder. Copy the **contents** of its `plugins` folder into the effective folder listed above. Stop if older WI files are already present. Avoid a nested `plugins/plugins` folder. Only these four files go into the plugin folder.

| Relative path | Purpose |
|---|---|
| `WorkIssues.asi` | Game module |
| `WorkIssues/WorkIssues.ini` | Settings |
| `WorkIssues/locales/en.ini` | English |
| `WorkIssues/locales/pt-BR.ini` | Brazilian Portuguese |

Keep the guides and licenses outside the plugin folder. The WI manual archive contains no installer, runner, AE module or animation library. Manual installs have no manager receipt. To remove one, back up your settings and take out only the four files above. Leave unrelated files in place. To switch to Setup, finish this manual removal first.

## Updating and removal

1. Keep the previous VISE bundle in place until the old modules have been removed. In the original WI installer use **Remove**. This archives the three INIs and keeps AE installed. For an interrupted transaction, use **Recover** in the installer that started it. Preserve the backup folders.
2. If changing AE or VISE, remove any remaining dependent clients first, then restore AE using its original manager. For a VISE change, install the complete replacement bundle and keep the same plugin destination. Preserve AE settings, library and favorites. Never mix individual bridge DLLs between bundles.
3. Install the matching AE 0.6.0 and WI 0.6.0 pair. For a managed upgrade, import the last compatible removal when offered. Check your settings and both languages. Recognized defaults receive new text and missing keys. For manual upgrades, copy custom values into the new files by key. An older VODKA installation in `mods` must be removed by its old method before moving to VISE plugins. Keep each runner's backup history in its original location.
4. To go back, remove the new pair in the same order, restore the exact previous bundle and modules, then restore the matching settings. Use your earlier save if the old release cannot read the new career format. The installer does not convert saves.

**Coming from 0.5.1.** Remove WI and AE 0.5.1 with their original tools while VISE 0.9.10 and its bundled ViceHook 0.30.0 are still installed. Follow the steps above. Your previous invitation, wallet and club totals carry over. Start the career at level 1 and complete the audition at Jack of Hearts. If you return to 0.5.1, reinstall its original pair and defaults, then use **Restore settings** in the 0.6.0 installer if offered. It restores only the three compatible archived INIs. Otherwise use your separate backups. Check the result with the original 0.5.1 installer.

**Optional command line.** Always pass the intended root. A write operation requires `--runner`. Add `--lang en` for English or `--lang pt-BR` for Brazilian Portuguese. Without `--lang`, command output stays in Portuguese. Actions, paths and exported files are the same in both languages.

```powershell
.\WorkIssues-0.6.0-Setup.exe --lang en --runner "D:\Copies\More Better" --action Status
.\WorkIssues-0.6.0-Setup.exe --lang en --runner "D:\Copies\VODKA" --action Check
```

Use `--action Install` to install, or `--action Remove` with the original installer to remove. To import an archived customization, add `--settings-from INSTALL_ID/REMOVE_ID` to Install using the last matching removal shown by Status. **Source code** exports the corresponding source as `WorkIssues-0.6.0-source.zip`.

## Getting started

With Lucia in free roam, open **QoS → Professions → Stripper** on her phone. Her current level, next task and three clubs are available there. The QoS icon appears before the invitation. With the default story setting, complete **Boobie Time**, return to free roam as Lucia and put the phone away. When the message arrives, open **Onlygram** and read Boobie's conversation. Wait while he is typing. **Open QoS** at the end opens the same app. The offer stays between them.

| Phone action | Controller | Keyboard |
|---|---|---|
| Navigate | D-pad up or down | Up or down |
| Confirm | A | Enter or Space |
| Back | B | Backspace or Esc |
| Switch WI language | X | Tab |
| Turn pages | LB or RB | Page Up or Page Down |

Back at the QoS home screen always returns to the phone grid. To restore a hidden shortcut, follow **Onlygram → Boobie Ike → Open QoS → Settings → Show QoS**, then reopen the phone. If the option is locked, set `PhoneTile=true` in `WorkIssues/WorkIssues.ini` with the game closed.

### The audition

1. At Jack of Hearts, use the front desk by the ATM before the red curtain, or the back desk. Choose **Ask to meet Boobie**. Use the on-screen prompt, press **U** or hold D-pad right. Wait at the desk until Lucia has changed and the conversation ends.
2. Put away the phone and walk to the sound room. Leave the center clear and choose **Talk to Boobie Ike**. If a service is disabled, you can allow it for that meeting alone. To cancel before speaking to Boobie, return to either desk and choose **Cancel meeting**.
3. Start the lap dance. **X** changes the step. The timer shows how much confirmed dance time is left. While the prompt says Cancel, **A** cancels the dance. Wait until the prompt changes to Stop, then press **A** to return. If Lucia arrives first, wait in the sound room with the phone put away. The first step is saved once they are both back, free and in the correct outfit.
4. Accept the Extra. The scene starts with a compatible opening. Choose how to continue, use favorites or let automatic mode advance. When the requirements are met, return to the main scene menu and select **End Scene**, or use your configured AE shortcut. Wait for the payment, farewell and return of Lucia's everyday outfit. Check Onlygram for Boobie's follow-up.
5. After an interruption, check QoS and resume at either desk. If the first step was saved, only the Extra remains. For an older save in the booth, use the return prompt if available with the phone away and both locations clear.

### Shifts and limits

The audition unlocks the profession at all three clubs. Each must still be open. Use either desk at Jack of Hearts, the lobby at Nine1Nine or the ticket counter to the right of the entrance at Delights. Delights requires both **Boobie Time** and **First Impressions**. Other performers and occupied spaces have priority.

Use QoS settings to choose clients, enabled services, language, club rates and dance floor tips. A completed conversation, hug, kiss or available social dance improves a client's response. A refusal lowers it. Flirting earns no tips. The default hug and kiss last five and six seconds. Edit the existing `HugSeconds` and `KissSeconds` keys under `[Scenes]` with the game closed to choose 1–60 seconds.

A regular private dance pays once after 45 confirmed seconds by default. An Extra counts when you voluntarily end it after meeting its requirements. A pause adds no service time. Release the Back button after resuming. Losing a participant, changing characters or entering danger can interrupt a service. At Jack of Hearts, other interactions with one approaching dancer may briefly become unavailable during a shift.

Each private dance adds a quarter of a level and each completed Extra adds half a level. Your current offer keeps its price. The next offer uses your new tier. With default base rates, earnings are as follows.

| Levels | Tier | Private dance | Extra |
|---|---|---:|---:|
| 1–5 | Amateur | $375 | $750 |
| 6–10 | Beginner | $500 | $1,000 |
| 11–15 | Professional | $750 | $1,500 |
| 16–20 | Expert | $1,000 | $2,000 |

At levels 6, 11 and 16, Boobie invites Lucia for a review. Choose the review at either Jack desk, wait for the uniform and conversation, then go to the sound room for the Extra. Reviews queue in order. Reviews and the audition have separate payments and do not use the regular quota or grant regular career progress.

After **four private dances or two Extras**, whichever comes first across all three clubs, Lucia can still flirt. Bookings and tips resume after **eight in-game hours have passed since the last qualifying service and Lucia has ended her shift**. The clock starts when a private dance reaches its required duration or an Extra ends with its requirements met. The same window resets partial use. Sleeping, missions and ordinary play advance the clock. Midnight or changing clubs alone will not reset the quota. The older WIJ2 career format gets a one-time quota refresh on migration to WIJ3.

End a shift at the desk or by leaving the club. Wait for the everyday outfit to return before starting again. If asked to pick a replacement, use the game's wardrobe to choose a different complete outfit with no club pieces. Return to free roam, release the buttons and select **Keep this outfit**. The original outfit is recognized automatically when fully restored.

Resetting the profession in QoS requires confirmation. It clears that career's history, pending tasks, quota and progress in the current save. The invitation, preferences, wallet and other saves remain intact.
