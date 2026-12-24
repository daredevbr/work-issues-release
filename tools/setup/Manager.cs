using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;

namespace WorkIssues.Setup
{
    internal enum ActionName { Status, Check, Install, Update, Repair, Rollback, Remove, Recover, RestoreSettings }

    internal sealed class Inventory
    {
        public string Destination;
        public bool HasHistory;
        public string Version, Previous, Problem, Backup, SettingsToken;
        public bool Pending, CanRemove, Running, CanRollBack, Earlier;
        public ActionName Suggested = ActionName.Check;
        public readonly List<string> Notes = new List<string>();
        internal string Title => Pending ? "Recovery required" :
            (Version == null ? "No managed installation found" : "Installed version  " + Version);
        internal string Summary()
        {
            var info=new List<string> { Title };
            if (Backup!=null) info.Add("Change history in " + Backup);
            if (Previous!=null) info.Add("Previous version available  " + Previous);
            info.AddRange(Notes);
            if (Problem!=null) info.Add(Problem);
            if (Running) info.Add("Close the game and launcher before changing any files.");
            return String.Join(Environment.NewLine,info);
        }
    }

    internal sealed class Manager
    {
        private readonly Runner runner;
        private readonly Release release;
        internal Manager(Runner instance, Release bundle) { runner=instance; release=bundle; }

        private byte[][] ReadFiles() => Layout.Paths.Select(path=>runner.Read(path,true)).ToArray();

        private void CheckOwnership(byte[][] current,Receipt state)
        {
            if (runner.Location!=null && state!=null)
            {
                runner.Location.Match(state.plugins_dir);
                if (state.provider_sha256!=release.Meta.provider_sha256 ||
                    state.provider_manifest_sha256!=release.Meta.provider_manifest_sha256 ||
                    state.sdk_sha256!=release.Meta.sdk_sha256 ||
                    state.onlygram_sdk_sha256!=release.Meta.onlygram_sdk_sha256 ||
                    Layout.Dependencies.Any(name=>state.host[name]!=release.Meta.host[name]) ||
                    (state.version==release.Meta.version &&
                     !state.files.Select(f=>f.sha256).SequenceEqual(release.Meta.files.Select(f=>f.sha256))))
                    throw new IOException("Different release on record. Use the matching installer.");
            }
            runner.IsFolder(Layout.ModDir);
            runner.IsFolder(Layout.Locales);
            if (state==null)
            {
                if (current.Any(data=>data!=null))
                    throw new IOException("Existing Work Issues files have no setup record. Back them up first. For a manual install, follow the removal steps in the guide.");
                return;
            }
            var hash=Codec.Hash(current[Layout.Plugin]);
            if (hash!=null && hash!=state.files[Layout.Plugin].sha256)
                throw new IOException("WorkIssues.asi was changed outside setup. Check the file before continuing.");
        }
        private void CheckTarget(Receipt state)
        {
            if (state!=null)
            {
                var installed=Layout.VersionOf(state.version);
                if (installed>release.Version)
                    throw new IOException("A newer version is installed. Use Roll back in that version's installer.");
                if (installed==release.Version &&
                    (!state.files.Select(f=>f.sha256).SequenceEqual(release.Meta.files.Select(f=>f.sha256)) ||
                    state.sdk_sha256!=release.Meta.sdk_sha256 || state.onlygram_sdk_sha256!=release.Meta.onlygram_sdk_sha256 ||
                    state.provider_sha256!=release.Meta.provider_sha256))
                    throw new IOException("This package has the same version number but different files. Keep your current installation.");
            }
            runner.CheckHost(release.Meta.host);
            runner.Location?.CheckCopies(runner,release.Meta,release.Bytes[Layout.Plugin].Length);
            Provider.Check(runner,release.Meta.sdk_sha256,release.Meta.onlygram_sdk_sha256,release.Meta.provider_sha256,release.Meta.provider_manifest_sha256);
        }

        private void VerifyPrevious(Receipt state,out byte[][] previous,out Receipt old)
        {
            if (state==null || state.previous==null) throw new IOException("No previous version is on record.");
            Checkpoint snapshot;
            previous=Journal.LoadSnapshot(runner,state.Folder+"/changes/"+state.previous,state.previousDigest,out snapshot);
            old=Receipt.Parse(previous[Layout.State]);
            runner.Location?.Match(old.plugins_dir);
            if (old.id!=state.id || Layout.VersionOf(old.version)>=Layout.VersionOf(state.version) ||
                !Complete(previous,old))
                throw new IOException("The restore point belongs to a different installation.");
            for (int i=Layout.Settings;i<Layout.State;++i)
                runner.Verified(old.DefaultFile(i),old.files[i].sha256);
            Preferences.ValidateBundle(previous);
            runner.CheckHost(old.host);
            Provider.Check(runner,old.sdk_sha256,old.onlygram_sdk_sha256,old.provider_sha256,old.provider_manifest_sha256);
        }

        private static bool Complete(byte[][] current, Receipt state)
        {
            for (int i=0;i<Layout.State;++i)
                if (current[i]==null || current[i].Length==0 ||
                    (i<Layout.Settings && Codec.Hash(current[i])!=state.files[i].sha256)) return false;
            return true;
        }
        private byte[][] PrepareContents(byte[][] current, Receipt state)
        {
            var next=new byte[Layout.Paths.Length][];
            Array.Copy(release.Bytes,next,Layout.State);
            if (state!=null)
            {
                for (int i=Layout.Settings;i<Layout.State;++i)
                {
                    byte[] baseline=runner.Verified(state.DefaultFile(i),state.files[i].sha256);
                    if (Codec.Hash(current[i])==state.files[i].sha256) continue;
                    next[i]=Preferences.Merge(i,baseline,current[i],release.Bytes[i]);
                }
            }
            Preferences.ValidateBundle(next);
            return next;
        }

        internal Inventory Inspect()
        {
            using (new Runner.Guard(runner)) return Scan();
        }
        private Inventory Scan()
        {
            var view=new Inventory {Running=runner.IsRunning(), Destination=runner.Destination};
            view.HasHistory=runner.IsFolder(Layout.History);
            view.Notes.Add("Work Issues destination  "+runner.Destination);
            // The name and version alone cannot distinguish two providers built
            // against the same ABI. Show the expected module even if it is absent.
            view.Notes.Add("Required Adult Enterprise 0.5.0 with Onlygram, module SHA-256  "+
                release.Meta.provider_sha256.ToLowerInvariant());
            view.Notes.Add("Required AE manifest SHA-256  "+release.Meta.provider_manifest_sha256.ToLowerInvariant());
            try
            {
                if (runner.Exists(Layout.Pending))
                {
                    Pending.Read(runner);
                    view.Pending=true;
                    view.Suggested=ActionName.Recover;
                    return view;
                }
                var current=ReadFiles();
                var earlier=SettingsReturn.Earlier(current[Layout.State]);
                if (earlier!=null)
                {
                    view.Earlier=true;
                    view.Version=earlier.version;
                    view.Backup=runner.Resolve(earlier.Folder);
                    view.Notes.Add("To check or remove this version, use the installer for "+earlier.version+".");
                    try {
                        view.SettingsToken=SettingsReturn.Plan(runner,earlier,current,out _);
                        if (view.SettingsToken!=null) {
                            view.Suggested=ActionName.RestoreSettings;
                            view.Notes.Add("Settings for the same version saved in "+view.SettingsToken+".");
                        }
                    }
                    catch (Exception error) {
                        view.Notes.Add("Automatic restore unavailable. "+error.Message);
                    }
                    return view;
                }
                var state=current[Layout.State]==null ? null : Receipt.Parse(current[Layout.State]);
                CheckOwnership(current,state);
                if (state!=null)
                {
                    view.CanRemove=true;
                    view.Version=state.version;
                    view.Backup=runner.Resolve(state.Folder);
                    for (int i=0;i<Layout.State;++i)
                    {
                        if (current[i]==null) view.Notes.Add("Missing  "+Layout.Paths[i]);
                        else if (Codec.Hash(current[i])!=state.files[i].sha256)
                            view.Notes.Add("Customized  "+Layout.Paths[i]);
                    }
                    if (state.previous!=null)
                    {
                        try
                        {
                            byte[][] previous; Receipt old;
                            VerifyPrevious(state,out previous,out old);
                            view.Previous=old.version;
                            view.CanRollBack=true;
                        }
                        catch (Exception e) { view.Notes.Add("Could not verify the previous version. "+e.Message); }
                    }
                }
                view.Notes.AddRange(runner.Warnings());
                CheckTarget(state);
                view.Notes.Add("Verified VISE 0.9.10, ViceHook 0.30.0 and Adult Enterprise 0.5.0 with Onlygram.");
                view.Notes.Add("Library contents are not checked here. Use Verify in AE Animation Manager before playing.");
                var next=PrepareContents(current,state);
                if (state==null)
                {
                    view.Suggested=ActionName.Install;
                    try {
                        view.SettingsToken=SettingsImport.Suggest(runner,next);
                        if (view.SettingsToken!=null)
                            view.Notes.Add("Custom settings available in backup "+view.SettingsToken+".");
                    }
                    catch (Exception error) {
                        view.Notes.Add("Could not check the saved settings. "+error.Message);
                    }
                }
                else if (Layout.VersionOf(state.version)<release.Version)
                {
                    if (!Complete(current,state))
                        throw new IOException("Repair your current version with its installer before updating.");
                    view.Suggested=ActionName.Update;
                }
                else if (!Complete(current,state) ||
                         !current.Take(Layout.State).Select(Codec.Hash).SequenceEqual(next.Take(Layout.State).Select(Codec.Hash)))
                    view.Suggested=ActionName.Repair;
            }
            catch (Exception error) { view.Problem=error.Message; }
            return view;
        }

        internal string Execute(ActionName action,string preferences=null)
        {
            if (!Enum.IsDefined(typeof(ActionName),action))
                throw new InvalidDataException("Unknown setup action.");
            using (new Runner.Guard(runner))
            {
                if (preferences!=null && action!=ActionName.Install && action!=ActionName.RestoreSettings)
                    throw new IOException("Use --settings-from with Install or RestoreSettings.");
                if (action==ActionName.Check || action==ActionName.Status)
                {
                    var view=Scan();
                    if (action==ActionName.Check && (view.Problem!=null || view.Earlier || view.Pending || view.Suggested==ActionName.Repair))
                        throw new IOException(view.Summary());
                    return view.Summary();
                }
                if (action==ActionName.Recover)
                {
                    if (!runner.Exists(Layout.Pending)) return "No pending recovery.";
                    return "Previous state restored and verified. History in " + Journal.Recover(runner);
                }
                if (runner.Exists(Layout.Pending))
                    throw new IOException("Choose Recover to finish the interrupted operation.");
                runner.RequireStopped();
                byte[][] current=ReadFiles();
                if (action==ActionName.Remove || action==ActionName.Rollback || action==ActionName.RestoreSettings)
                {
                    runner.CheckHost(release.Meta.host);
                    if (current[Layout.State]!=null)
                        runner.Location.Match(Codec.Read<Receipt>(current[Layout.State],"active.json").plugins_dir);
                    runner.Location.CheckCopies(runner,release.Meta,release.Bytes[Layout.Plugin].Length);
                }
                if (action==ActionName.RestoreSettings) return SettingsReturn.Restore(runner,preferences,current);
                Receipt state=current[Layout.State]==null ? null : Receipt.Parse(current[Layout.State]);
                if (state==null && action==ActionName.Remove) return "No managed installation to remove.";
                if (state==null && action!=ActionName.Install)
                    throw new IOException("Work Issues is not installed in this folder yet.");
                CheckOwnership(current,state);
                if (preferences!=null && state!=null) throw new IOException("This installation already has its own settings.");
                if (action==ActionName.Remove)
                {
                    var removal=new Journal(runner,state.id,"Remove",current);
                    var next=new byte[Layout.Paths.Length][];
                    removal.Commit(next);
                    return "Work Issues removed. Settings saved in " +
                        runner.Resolve(removal.Folder + "/before");
                }
                if (action==ActionName.Rollback)
                {
                    byte[][] previous;
                    Receipt old;
                    VerifyPrevious(state,out previous,out old);
                    var rollback=new Journal(runner,state.id,"Rollback",current);
                    rollback.Commit(previous);
                    return "Version " + old.version + " restored with its original settings. Previous build saved in " +
                        runner.Resolve(rollback.Folder + "/before");
                }
                return Deploy(action,state,current,preferences);
            }
        }
        private string Deploy(ActionName requested, Receipt state, byte[][] current,string preferences)
        {
            CheckTarget(state);
            bool updating=state!=null && Layout.VersionOf(state.version)<release.Version;
            if (requested==ActionName.Repair && updating)
                throw new IOException("Use Update to install a different version.");
            if (updating && !Complete(current,state))
                throw new IOException("Repair the current installation before updating. Setup needs a working backup.");
            byte[][] next=PrepareContents(current,state);
            if (preferences!=null) SettingsImport.Apply(runner,preferences,next);
            if (state!=null && !updating &&
                next.Take(Layout.State).Select(Codec.Hash).SequenceEqual(current.Take(Layout.State).Select(Codec.Hash)))
                return "Work Issues " + state.version + " is already installed. Your settings were kept.";
            string id=state?.id ?? Layout.Id();
            string operation=state==null?"Install":updating?"Update":"Repair";
            var journal=new Journal(runner,id,operation,current);
            var receipt=new Receipt {
                plugins_dir=runner.Location?.Plugins,
                schema=9, provider_manifest_sha256=release.Meta.provider_manifest_sha256, id=id, version=release.Meta.version, installed=state?.installed ?? Layout.Time(),
                updated=Layout.Time(), sdk_sha256=release.Meta.sdk_sha256, onlygram_sdk_sha256=release.Meta.onlygram_sdk_sha256,
                provider_sha256=release.Meta.provider_sha256,
                files=release.Meta.files,
                hadWorkFolder=state?.hadWorkFolder ?? runner.IsFolder(Layout.ModDir),
                hadLocales=state?.hadLocales ?? runner.IsFolder(Layout.Locales),
                host=release.Meta.host, previous=updating ? journal.Step : state?.previous,
                previousDigest=updating ? journal.Digest : state?.previousDigest
            };
            next[Layout.State]=Codec.Json(receipt);
            // Defaults are immutable and keyed by digest. A user-edited setting
            // must never become the baseline for future upgrades.
            for (int i=Layout.Settings;i<Layout.State;++i)
            {
                string template=receipt.DefaultFile(i);
                if (!runner.Exists(template)) runner.Create(template,release.Bytes[i]);
                runner.Verified(template,receipt.files[i].sha256);
            }
            journal.Commit(next);
            string result=state==null?"installed":updating?"updated":"repaired";
            return "Work Issues " + receipt.version + " " + result + " and verified. Change history in " +
                runner.Resolve(receipt.Folder);
        }
    }
}
