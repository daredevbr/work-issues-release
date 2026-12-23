# Work Issues 0.5.0

Adults only. Offline story mode on Windows x64. English and Brazilian Portuguese.

## Get set up

1. Start with your own game files for Scarlett 1.0.2.1 and a working VODKA runner. Back up your saves and settings. Close the game and launcher before changing files.
2. Install the Windows runner bundle from VISE 0.9.8. Use Install-VISE.cmd and keep the included ViceHook 0.30.0. Leave standalone DLLs out.
   https://github.com/letilav0/VISE/releases/tag/v0.9.8
3. Install Adult Enterprise 0.5.0 first. Open AE Animation Manager, choose the VODKA folder, add the permitted base and any compatible packs, apply, then select Verify. Look for both gestures and a two-person floor entry before setting up Work Issues.
   https://github.com/daredevbr/adult-enterprise-release/releases/tag/v0.5.0
4. Choose one method below. Point every tool at the folder containing vodka.exe. No game files or animations come with Work Issues.

## Install with the EXE

Keep WorkIssues-0.5.0-Setup.exe in a short local folder outside VODKA. Open it, check the VODKA folder and click Install Work Issues. Use Browse to pick a different runner. Setup needs .NET Framework 4.8. No admin rights or compiler required.

Setup checks the AE module, its manifest and the presence of scene and animation files. Only the animation manager checks the library contents. For a manual AE install, keep AdultEnterprise.asi, AdultEnterprise.manifest.json and the AdultEnterprise folder together in mods.

Keep WorkIssues.backup in the runner folder. Open the same EXE to check your files, repair the install or remove the mod. An interrupted change may offer Recover. Keep the backup in place, close the game and choose Recover before trying again. Check Details for the exact problem.

## Manual install

1. Extract WorkIssues-0.5.0-Manual.zip into a new folder outside VODKA.
2. Look in your runner's mods folder. If WorkIssues.asi or a WorkIssues folder is already there, stop. Back up any edits and use the original installation method to remove the previous copy. If you used the EXE, use that same EXE to remove it and finish any pending recovery first.
3. Copy the contents of the extracted mods folder into the runner's existing mods folder. Keep the layout below. If Windows asks to replace files, cancel and check the destination. Don't create a second mods folder.

    mods/WorkIssues.asi
    mods/WorkIssues/WorkIssues.ini
    mods/WorkIssues/locales/en.ini
    mods/WorkIssues/locales/pt-BR.ini

A manual install has no setup record or automatic backup. The EXE will refuse to take over those files. Keep your original ZIP. You can compare its SHA-256 with SHA256SUMS.txt on the release page.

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
- Manual install. Back up edited INIs. Remove only the four Work Issues files listed above. Leave other files, the shared mods folder, VISE, Adult Enterprise, backups and your saves alone.

Remove Work Issues before removing a required dependency. Don't restore a save just to remove the mod.

## Need a hand?

If the phone or work prompts stay missing, check the story, the selected character and your club's status. Confirm both mods are version 0.5.0 in the same runner. Use Verify in AE Animation Manager to check both standing gestures and a compatible two-person floor scene. A missing library can prevent Work Issues from starting.

To change settings, close the game and edit mods/WorkIssues/WorkIssues.ini. Keep one entry per key. Language=auto follows the game. Use en or pt-BR to override it. If PhoneTile=false disables the shortcut, restore PhoneTile=true and reopen the phone.

For a bug report, include the versions, club, language, controls and the last action that worked. Leave out private paths, account details, saves and animation files.

Work Issues is an unofficial project. Use lawfully obtained game files and authorized animation packs. See NOTICE.md and LICENSE for credits and terms. The standalone installer also includes the corresponding source under Source code.
