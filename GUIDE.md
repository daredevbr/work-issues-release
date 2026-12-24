# Work Issues 0.5.1

## Choose the right folder

Use LARP on Windows x64, offline story mode, Scarlett 1.0.2.1. Back up your saves, settings and mod folders. Finish any active scene or shift and close the game and launcher.

1. Find larp.exe and vise_core.dll. In LARP More Better they usually live in bin. You can select the application folder or bin in Setup. For a flat layout, select the folder containing larp.exe.
2. Use VISE 0.9.10 with the ViceHook 0.30.0 layer and the 1.0.2.1 profile from the same Windows runner bundle. Setup checks them and leaves them in place.
   https://github.com/letilav0/VISE/releases/tag/v0.9.10
3. Look in vise.ini beside the core. Under [vise], plugins_dir selects a folder relative to that core. Without this key the folder is plugins. For example, plugins_dir = extras/asi on More Better means bin/extras/asi. The entire pair must use that folder. Use a single [vise] section. The existing plugin path must be shorter than 150 characters. Use simple folder names, keep plugins apart from mods, profiles and scripts, and avoid links or parent segments. Keep the standard profiles folder, frame ticks and the phone, text and save services enabled. In More Better, turn off clean_launch before using mods.
4. Install Adult Enterprise 0.5.1 first. Keep AdultEnterprise.asi, AdultEnterprise.manifest.json and its AdultEnterprise data folder together. The AE manifest still identifies the 0.5.0 game module. Work Issues checks its exact module and manifest. You can set up the animation library separately before playing.
   https://github.com/daredevbr/adult-enterprise-release/releases/tag/v0.5.1
5. Open AE Animation Manager. Select the same runtime, add the permitted base and compatible packs, apply, then choose Verify. Look for both standing gestures and a two-person floor entry. Files on disk alone cannot guarantee playback.

## Moving from an older layout

Keep a separate backup of WorkIssues.asi and the full WorkIssues folder, including WorkIssues.ini, locales/en.ini and locales/pt-BR.ini. Keep WorkIssues.backup intact. Save your AE settings, library and histories separately. A change of mod folder does not require a save rollback.

- Already working in the effective VISE folder? Keep your single 0.5.0 copy. Both game modules are unchanged. Use the original installation method for maintenance.
- Installed by an earlier setup program? Finish any pending recovery and remove Work Issues with the matching program before moving its dependency. Keep the old installer and history. Never copy an active receipt to a different folder. The earlier VODKA setup belongs to that runtime. Leave a separate working installation where it is.
- Installed by hand in mods or a previous plugins folder? After backing up, move only the old Work Issues files outside every loader directory. Check the runtime, its parent on More Better and any custom mod path for duplicates. Use AE's own instructions to move its data. Never leave a second ASI in mods.
- Install AE first, then WI, using one method each. If Setup offers a previously saved configuration, check the location before accepting. Otherwise, close the game and copy your backed-up three INIs from the same 0.5.0 release into the corresponding new WorkIssues folder. Preserve a copy of the new defaults. For older releases, merge your edited values instead of overwriting files with an older format.
- To go back, remove WI first with the method you used. Restore the previous dependency and layout with the original tools, then reinstall WI and restore its matching INIs. Avoid mixing backups between layouts. If you see a pending change or a joint-install record, use the tool that created it before proceeding.

## Install with the EXE

Run WorkIssues-0.5.1-Setup.exe from a short local path outside the runtime. Select Browse, choose LARP, check Install folder and click Install Work Issues. Setup needs .NET Framework 4.8. It runs as the current user.

Keep WorkIssues.backup beside larp.exe. This is bin/WorkIssues.backup on the standard More Better layout. Use Details to see the exact destination and required AE hashes. Keep vise.ini pointed at the same folder while the installation is managed. If Setup offers Recover after an interruption, keep all backups, close the game and use Recover first. Setup never takes ownership of a manual installation.

## Manual install

1. Extract WorkIssues-0.5.1-Manual.zip outside the runtime. Compare its SHA-256 with SHA256SUMS.txt on the release page.
2. Locate the actual VISE plugin folder as described above. Stop if you find any existing copy of WI, a pending operation or an active WI installation record. Follow the migration instructions first.
3. Copy the contents of the extracted plugins folder into the VISE plugin folder. If Windows asks to replace files, cancel and review the destination. Avoid a nested plugins/plugins folder. Keep the four files together in this layout relative to the destination.

    WorkIssues.asi
    WorkIssues/WorkIssues.ini
    WorkIssues/locales/en.ini
    WorkIssues/locales/pt-BR.ini

A manual installation has no automatic backup. Keep your ZIP and edited files separately. Check that AdultEnterprise.asi and WorkIssues.asi are side by side.

## Find your first job

Finish Boobie Time. Switch to Lucia in free roam, outside a mission. Open Onlygram on her phone and read Boobie Ike's chat. Choose Read more to get through the three parts. If you see Typing..., give him a moment. The replies happen automatically. Once you've opened the chat and the last message has arrived, choose Open QoS.

No new notification? It's one per save. Open the chat directly. QoS keeps club stats and rates. Open a club and go to Preferences to toggle private dances, extras or the QoS shortcut. Everything starts enabled. Reopen the phone to refresh the icons. The chat still opens QoS if the shortcut is hidden.

## Pick a club

- Jack of Hearts. Use reception just inside the entrance.
- Nine1Nine. Check in at the lobby counter. The pole is upstairs beyond the booths.
- Delights. Use the ticket window on the right. Finish First Impressions as well as Boobie Time. The story has to leave the club open. Check the status in QoS.

Clock in at the desk, then approach available adult customers, a dancer or a free pole. Follow the prompts. If a customer turns you down, give them a moment. After a service, their menu opens again if they're still available.

## Controls

These are Xbox button names and default bindings. Let go between taps. If you changed your controls, follow your in-game prompts.

- Phone. D-pad up. With the VISE mouse and keyboard plugin, use Up Arrow.
- Onlygram and QoS. Move with D-pad up or down, or the arrow keys. Confirm with A, Enter or Space. Go back one level with B, Backspace or Esc.
- Phone text. LB and RB or Page Up and Page Down turn longer pages. X or Tab changes the WI language where offered.
- Desk or a single work prompt. Use Y when shown, hold D-pad right by itself for about half a second, or press U.
- Customer. Use the buttons beside each option. B goes back. With the default VISE keyboard plugin, Enter maps to A, X to X, F to Y and Backspace to B.
- Dance. X changes the move. A ends the dance. In a hug or kiss, A cancels.
- Extra. Return to the main scene panel and hold D-pad left for one second, or press End with the default AE bindings. Wait for the scene to finish.

## Money and records

Default tips are $10 to $50 per 15 seconds of active dancing, including private dances. At 45 seconds a private dance pays $500 once. Stay and dance or end it when you're ready. An extra pays $1,000 on a voluntary finish. Interrupted actions keep earnings already credited. Flirting, hugs and kisses don't pay.

A completed private dance or extra counts as one service. Each customer counts once per shift. Check the individual clubs in QoS to compare your totals.

## Finish up or remove the mod

Use the desk to clock out. Leaving the club or switching protagonists also ends a shift. Before changing files, finish your shift and any scene, wait for your normal outfit, save and close the game and launcher.

- EXE install. Open the matching installer, check the folder and choose Remove. Your settings stay in the backup.
- Manual install. Back up edited INIs. Remove only the four Work Issues files listed above. Leave other files, the shared plugin folder, VISE, Adult Enterprise, backups and your saves alone.

Remove Work Issues before removing a required dependency. Don't restore a save just to remove the mod.

## Need a hand?

If the phone or work prompts stay missing, check the story, the selected character and your club's status. Check that both 0.5.0 game modules share the effective VISE folder. The installer version is 0.5.1. Use Verify in AE Animation Manager to check both standing gestures and a compatible two-person floor scene. A missing library can prevent Work Issues from starting.

To change settings, close the game and edit WorkIssues/WorkIssues.ini inside the VISE plugin folder. Keep one entry per key. Language=auto follows the game. Use en or pt-BR to override it. If PhoneTile=false disables the shortcut, restore PhoneTile=true and reopen the phone.

For a bug report, include the versions, club, language, controls and the last action that worked. Leave out private paths, account details, saves and animation files.

Work Issues is an unofficial project. Use lawfully obtained game files and authorized animation packs. See NOTICE.md and LICENSE for credits and terms. The standalone installer also includes the corresponding source under Source code.
