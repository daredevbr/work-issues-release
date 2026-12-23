using System;
using System.IO;
using System.Linq;

namespace WorkIssues.Setup
{
    // On-disk checkpoints use only non-loadable filenames. active.json is
    // always written last. Removing or renaming pending.json commits the change.
    public sealed class Checkpoint
    {
        public int schema { get; set; }
        public bool hadWorkFolder { get; set; }
        public bool hadLocales { get; set; }
        public string[] hashes { get; set; }

        internal static Checkpoint Capture(Runner runner, byte[][] files) => new Checkpoint {
            schema=1, hadWorkFolder=runner.IsFolder(Layout.ModDir), hadLocales=runner.IsFolder(Layout.Locales),
            hashes=files.Select(Codec.Hash).ToArray()
        };
        internal void RestoreFolders(Runner runner)
        {
            if (!hadLocales) runner.EmptyOnly(Layout.Locales);
            if (!hadWorkFolder) runner.EmptyOnly(Layout.ModDir);
        }
        internal static void Validate(string[] digests)
        {
            if (digests==null || digests.Length!=Layout.Paths.Length ||
                digests.Any(digest => digest!=null && !Layout.ValidHash(digest)))
                throw new InvalidDataException("The recovery file list is damaged.");
        }
    }

    public sealed class Pending
    {
        public int schema { get; set; }
        public string session { get; set; }
        public string step { get; set; }
        public string operation { get; set; }
        public string timestamp { get; set; }
        public string digest { get; set; }
        public string[] after { get; set; }

        internal string Folder => Layout.History + "/" + session + "/changes/" + step;
        // Settings import only reads operation.json. Never create that record
        // for a removal until every target has reached its verified final state.
        internal string OperationFile => Folder + "/operation.json";
        internal string Preparation => operation=="Remove" ? Folder + "/prepared.json" : OperationFile;
        internal static Pending Read(Runner runner)
        {
            var marker = Codec.Read<Pending>(runner.Read(Layout.Pending),"pending.json");
            if (marker.schema==1 || marker.schema==2)
                throw new InvalidDataException("Use the previous version's installer to finish recovery.");
            if (marker.schema!=3 || !Layout.ValidId(marker.session) || !Layout.ValidId(marker.step) ||
                !Layout.ValidHash(marker.digest))
                throw new InvalidDataException("Invalid pending operation. Keep your backups.");
            Checkpoint.Validate(marker.after);
            return marker;
        }
    }

    internal sealed class Journal
    {
        private readonly Runner runner;
        private readonly Pending marker;
        private readonly Checkpoint before;
        private readonly byte[][] oldFiles;
        internal string Folder => marker.Folder;
        internal string Step => marker.step;
        internal string Digest => marker.digest;
        internal Journal(Runner local, string session, string operation, byte[][] files)
        {
            runner=local;
            oldFiles=files;
            before=Checkpoint.Capture(local,files);
            if (!Layout.ValidId(session)) throw Layout.InvalidManifest();
            marker=new Pending {
                schema=3, session=session, step=Layout.Id(), timestamp=Layout.Time(),
                operation=operation, digest=Codec.Hash(Codec.Json(before))
            };
        }

        internal static byte[][] LoadSnapshot(Runner runner, string folder, string digest, out Checkpoint snapshot)
        {
            byte[] raw=runner.Verified(folder + "/before.json",digest);
            snapshot=Codec.Read<Checkpoint>(raw,"before.json");
            if (snapshot.schema!=1) throw new InvalidDataException("Incompatible backup format.");
            Checkpoint.Validate(snapshot.hashes);
            var files=new byte[Layout.Paths.Length][];
            for (int i=0;i<files.Length;++i)
                if (snapshot.hashes[i]!=null)
                    files[i]=runner.Verified(folder + "/before/" + Layout.Archived[i],snapshot.hashes[i]);
            return files;
        }
        // An earlier installation retains full ownership of its module and
        // receipt. Even crash recovery must never swap them in a text return.
        private static void CheckReturn(Pending record,Checkpoint snapshot,byte[][] files)
        {
            var state=SettingsReturn.Earlier(files[Layout.State]);
            SettingsReturn.VerifyDefaults(state,files);
            if (state.id!=record.session || record.after.Any(h=>!Layout.ValidHash(h)) ||
                record.after[Layout.Plugin]!=snapshot.hashes[Layout.Plugin] ||
                record.after[Layout.State]!=snapshot.hashes[Layout.State])
                throw Layout.InvalidManifest();
        }
        private static bool Writes(Pending record,int i) =>
            record.operation!=SettingsReturn.Operation || (i>=Layout.Settings && i<Layout.State);

        internal void Prepare(byte[][] next)
        {
            // Do all potentially expensive copies before publishing the journal.
            if (runner.Exists(Layout.Pending)) throw new IOException("Finish recovery first.");
            for (int i=0;i<oldFiles.Length;++i)
                if (oldFiles[i]!=null)
                    runner.Create(Folder + "/before/" + Layout.Archived[i],oldFiles[i]);
            runner.Create(Folder + "/before.json",Codec.Json(before));
            marker.after=next.Select(Codec.Hash).ToArray();
            if (marker.operation==SettingsReturn.Operation) CheckReturn(marker,before,oldFiles);
            var record=Codec.Json(marker);
            runner.Create(marker.Preparation,record);
            Verify(runner,before.hashes);
            runner.RequireStopped();
            runner.Publish(Folder + "/pending.tmp",Layout.Pending,record);
        }
        private static void Verify(Runner local, string[] expected)
        {
            for (int i=0;i<Layout.Paths.Length;++i)
                if (Codec.Hash(local.Read(Layout.Paths[i],true))!=expected[i])
                    throw new IOException("Verification failed for " + Layout.Paths[i] + ".");
        }
        internal void Commit(byte[][] next)
        {
            try
            {
                Prepare(next);
                var order = next[Layout.Plugin]==null ? Layout.RemoveOrder : Layout.WriteOrder;
                foreach (int i in order) if (Writes(marker,i)) runner.Swap(i,before.hashes[i],next[i],Folder);
                Verify(runner,marker.after);
                if (next[Layout.State]==null)
                {
                    var installed=Receipt.Parse(oldFiles[Layout.State]);
                    if (!installed.hadLocales) runner.EmptyOnly(Layout.Locales);
                    if (!installed.hadWorkFolder) runner.EmptyOnly(Layout.ModDir);
                }
                string hash=Codec.Hash(Codec.Json(marker));
                runner.Verified(Layout.Pending,hash);
                if (marker.operation=="Remove")
                {
                    runner.Verified(marker.Preparation,hash);
                    File.Move(runner.Resolve(Layout.Pending),runner.Resolve(marker.OperationFile));
                }
                else File.Delete(runner.Resolve(Layout.Pending));
            }
            catch (Exception error)
            {
                if (!runner.Exists(Layout.Pending)) throw;
                try
                {
                    var pending=Pending.Read(runner);
                    if (pending.session!=marker.session || pending.step!=marker.step)
                        throw new IOException("Another operation is pending.");
                    Recover(runner);
                }
                catch (Exception failure)
                {
                    throw new IOException("Operation interrupted. " + error.Message +
                        " Close the game, keep your backups and choose Recover. " + failure.Message,error);
                }
                throw new IOException("Setup failed. The previous state was restored. " + error.Message,error);
            }
        }

        internal static string Recover(Runner runner)
        {
            runner.RequireStopped();
            var record=runner.Read(Layout.Pending);
            var pending=Pending.Read(runner);
            // The first 0.5 installer wrote operation.json during preparation.
            // Accept its interrupted records without reclassifying completed
            // operations. Two matching candidates would still be ambiguous.
            bool legacy=pending.operation=="Remove" && runner.Exists(pending.OperationFile);
            if (legacy && runner.Exists(pending.Preparation)) throw Layout.InvalidManifest();
            runner.Verified(legacy ? pending.OperationFile : pending.Preparation,Codec.Hash(record));
            Checkpoint before;
            var oldFiles=LoadSnapshot(runner,pending.Folder,pending.digest,out before);
            if (pending.operation==SettingsReturn.Operation) CheckReturn(pending,before,oldFiles);
            else if (oldFiles[Layout.State]!=null)
            {
                var state=Receipt.Parse(oldFiles[Layout.State]);
                if (state.id!=pending.session) throw new InvalidDataException("The backup belongs to a different installation.");
            }
            else if (oldFiles.Any(file=>file!=null))
                throw new InvalidDataException("The initial backup does not match a clean installation.");
            // Every file must be one of the two known variants. Never overwrite
            // an unrelated manual repair that happened after the interruption.
            var current = Layout.Paths.Select(path => Codec.Hash(runner.Read(path,true))).ToArray();
            for (int i=0;i<current.Length;++i)
                if (current[i]!=before.hashes[i] && current[i]!=pending.after[i])
                    throw new IOException("File changed outside setup. Keep " + Layout.Paths[i] + ".");
            if (legacy)
            {
                // Keep the exact bytes, even if recovery itself is interrupted.
                runner.Verified(pending.OperationFile,Codec.Hash(record));
                File.Move(runner.Resolve(pending.OperationFile),runner.Resolve(pending.Preparation));
            }
            var order = oldFiles[Layout.Plugin]==null ? Layout.RemoveOrder : Layout.WriteOrder;
            foreach (int i in order) if (Writes(pending,i)) runner.Swap(i,current[i],oldFiles[i],pending.Folder);
            Verify(runner,before.hashes);
            before.RestoreFolders(runner);
            File.Delete(runner.Resolve(Layout.Pending));
            return runner.Resolve(pending.Folder);
        }
    }
}
