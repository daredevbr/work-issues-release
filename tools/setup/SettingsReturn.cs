using System;
using System.IO;
using System.Linq;

namespace WorkIssues.Setup
{
    // Both earlier lines are reinstalled by their own managers. This can
    // put back the exact three INIs from the same build, without interpreting
    // or writing any other provider's entry in the earlier receipt.
    internal static class SettingsReturn
    {
        internal const string Operation="RestoreSettings";
        internal static Receipt Earlier(byte[] raw)
        {
            if (raw==null) return null;
            var state=Codec.Read<Receipt>(raw,"active.json");
            if (!EarlierRelease(state)) return null;
            Validate(state);
            return state;
        }
        private static bool EarlierRelease(Receipt state) =>
            (state.schema==2 && state.version=="0.3.0") || (state.schema==4 && state.version=="0.4.0");

        // The 0.3 manager also logged a provider before its four WI files.
        // The 0.4 and 0.5 managers own exactly the four WI paths.
        private static int Offset(Receipt state) => state.schema==2 ? 1 : 0;
        private static void Validate(Receipt state)
        {
            if (!EarlierRelease(state) || !Layout.ValidId(state.id) ||
                state.files==null || state.files.Length!=Layout.State+Offset(state))
                throw Layout.InvalidManifest();
            for (int i=Layout.Plugin;i<Layout.State;++i) {
                var file=state.files[i+Offset(state)];
                if (file==null || file.path!=Layout.Paths[i] || !Layout.ValidHash(file.sha256))
                    throw Layout.InvalidManifest();
            }
        }
        internal static void VerifyDefaults(Receipt state,byte[][] current)
        {
            if (state==null) throw Layout.InvalidManifest();
            for (int i=Layout.Plugin;i<Layout.State;++i)
                if (Codec.Hash(current[i])!=state.files[i+Offset(state)].sha256)
                    throw new IOException("Files are missing or have changed. Your current files were kept.");
        }
        internal static string Plan(Runner runner,Receipt installed,byte[][] current,out byte[][] next)
        {
            next=null;
            VerifyDefaults(installed,current);
            var token=SettingsImport.LatestRemoval(runner,installed.schema==2?1:2);
            if (token==null) return null;
            var prior=SettingsImport.ReadRemoval(runner,token,out var folder,out var checkpoint);
            Validate(prior);
            int offset=Offset(installed);
            if (prior.id==installed.id || prior.schema!=installed.schema || prior.version!=installed.version ||
                prior.files[offset].sha256!=checkpoint.hashes[offset])
                throw Layout.InvalidManifest();
            var restored=current.ToArray();
            bool changed=false;
            for (int i=Layout.Plugin;i<Layout.State;++i) {
                int old=i+offset;
                if (prior.files[old].sha256!=installed.files[old].sha256)
                    throw new IOException("The backup comes from a different build. Your current files were kept.");
                if (i==Layout.Plugin) continue;
                if (!Layout.ValidHash(checkpoint.hashes[old])) throw Layout.InvalidManifest();
                var bytes=runner.Verified(folder+"/before/"+Layout.Archived[i],checkpoint.hashes[old]);
                // Reject incomplete or invalid edits. Never rewrite line endings
                // or transfer defaults from a different version on the way back.
                if (!bytes.SequenceEqual(Preferences.Merge(i,current[i],bytes,current[i])))
                    throw new IOException("The settings backup is incomplete.");
                restored[i]=bytes;
                changed|=!bytes.SequenceEqual(current[i]);
            }
            Preferences.ValidateBundle(restored);
            if (!changed) return null;
            next=restored;
            return token;
        }
        internal static string Restore(Runner runner,string expected,byte[][] current)
        {
            var installed=Earlier(current[Layout.State]);
            if (String.IsNullOrEmpty(expected) || installed==null ||
                Plan(runner,installed,current,out var restored)!=expected || restored==null)
                throw new IOException("Review the saved settings for this installation before restoring.");
            var journal=new Journal(runner,installed.id,Operation,current);
            journal.Commit(restored);
            return "Settings and translations for version "+installed.version+" restored. History in "+
                   runner.Resolve(journal.Folder);
        }
    }
}
