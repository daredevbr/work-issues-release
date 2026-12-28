using System;
using System.IO;
using System.Linq;

namespace WorkIssues.Setup
{
    // On-disk checkpoints use only non-loadable filenames. active.json is
    // always the last file changed. Deleting pending.json is the commit point.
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
                throw new InvalidDataException("Lista de arquivos de recuperação corrompida.");
        }
    }

    public sealed class Pending
    {
        public int schema { get; set; }
        public string session { get; set; }
        public string plugins_dir { get; set; }
        public string step { get; set; }
        public string operation { get; set; }
        public string timestamp { get; set; }
        public string digest { get; set; }
        public string[] after { get; set; }

        internal string Folder => Layout.History + "/" + session + "/changes/" + step;
        // A prepared removal is recoverable, but it is not a source of
        // settings. Only the commit publishes operation.json in this case.
        internal string Preparation => Folder + (operation=="Remove" ? "/prepared.json" : "/operation.json");
        internal static Pending Read(Runner runner)
        {
            var marker = Codec.Read<Pending>(runner.Read(Layout.Pending),"pending.json");
            if (marker.schema>=1 && marker.schema<runner.OperationSchema)
                throw new InvalidDataException("Use o gerenciador da versão anterior para concluir a recuperação pendente.");
            if (marker.schema!=runner.OperationSchema || !Layout.ValidId(marker.session) || !Layout.ValidId(marker.step) ||
                !Layout.ValidHash(marker.digest))
                throw new InvalidDataException("Registro de operação pendente inválido. Preserve os backups.");
            runner.Match(marker.plugins_dir);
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
        // The observed VISE hashes belong to the installation, not to a
        // particular distribution. Verify the receipt against this session's
        // own changes, even when the user has since upgraded the host.
        internal static void CheckReceipt(Runner runner,Receipt receipt,byte[] bytes)
        {
            string folder=receipt.Folder+"/changes";
            string digest=Codec.Hash(bytes);
            if (runner.IsFolder(folder))
            foreach (string dir in Directory.EnumerateDirectories(runner.Resolve(folder)))
            {
                string step=Path.GetFileName(dir);
                if (!Layout.ValidId(step)) continue;
                string path=folder+"/"+step+"/operation.json";
                if (!runner.Exists(path)) continue;
                var op=Codec.Read<Pending>(runner.Read(path),"operation.json");
                if (op.schema==runner.OperationSchema && op.session==receipt.id && op.step==step &&
                    op.plugins_dir==receipt.plugins_dir && op.after!=null && op.after.Length==Layout.Paths.Length &&
                    op.after[Layout.State]==digest && op.after[Layout.Plugin]==receipt.files[Layout.Plugin].sha256)
                    return;
            }
            throw new InvalidDataException("O registro da instalação diverge do histórico. Preserve a pasta WorkIssues.backup.");
        }
        internal Journal(Runner local, string session, string operation, byte[][] files)
        {
            runner=local;
            oldFiles=files;
            before=Checkpoint.Capture(local,files);
            if (!Layout.ValidId(session)) throw Layout.InvalidManifest();
            marker=new Pending {
                plugins_dir=local.Location?.Plugins,
                schema=local.OperationSchema, session=session, step=Layout.Id(), timestamp=Layout.Time(),
                operation=operation, digest=Codec.Hash(Codec.Json(before))
            };
        }

        internal static byte[][] LoadSnapshot(Runner runner, string folder, string digest, out Checkpoint snapshot)
        {
            byte[] raw=runner.Verified(folder + "/before.json",digest);
            snapshot=Codec.Read<Checkpoint>(raw,"before.json");
            if (snapshot.schema!=1) throw new InvalidDataException("Formato do backup incompatível.");
            Checkpoint.Validate(snapshot.hashes);
            var files=new byte[Layout.Paths.Length][];
            for (int i=0;i<files.Length;++i)
                if (snapshot.hashes[i]!=null)
                    files[i]=runner.Verified(folder + "/before/" + Layout.Archived[i],snapshot.hashes[i]);
            return files;
        }
        // An earlier installation retains full ownership of its module and
        // receipt. Even crash recovery must never swap them in a text return.
        private static void CheckReturn(Runner owner,Pending record,Checkpoint snapshot,byte[][] files)
        {
            var state=SettingsReturn.Earlier(files[Layout.State]);
            SettingsReturn.VerifyDefaults(state,files);
            owner.Match(state.plugins_dir);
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
            if (runner.Exists(Layout.Pending)) throw new IOException("Conclua a recuperação pendente.");
            for (int i=0;i<oldFiles.Length;++i)
                if (oldFiles[i]!=null)
                    runner.Create(Folder + "/before/" + Layout.Archived[i],oldFiles[i]);
            runner.Create(Folder + "/before.json",Codec.Json(before));
            marker.after=next.Select(Codec.Hash).ToArray();
            if (marker.operation==SettingsReturn.Operation) CheckReturn(runner,marker,before,oldFiles);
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
                    throw new IOException("Conteúdo divergente ao conferir " + Layout.Paths[i] + ".");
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
                // A rename within this history makes the removal discoverable
                // at the same instant it stops being pending. An interruption
                // before this point still returns to the exact initial state.
                string hash=Codec.Hash(Codec.Json(marker));
                runner.Verified(Layout.Pending,hash);
                if (marker.operation=="Remove")
                {
                    runner.Verified(marker.Preparation,hash);
                    File.Move(runner.Resolve(Layout.Pending),runner.Resolve(Folder+"/operation.json"));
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
                        throw new IOException("Há outra operação pendente.");
                    Recover(runner);
                }
                catch (Exception failure)
                {
                    throw new IOException("Operação interrompida. " + error.Message +
                        " Feche o jogo, preserve os backups e use Recuperar. " + failure.Message,error);
                }
                throw new IOException("A operação falhou e a situação anterior foi restaurada. " + error.Message,error);
            }
        }

        internal static string Recover(Runner runner)
        {
            runner.RequireStopped();
            var record=runner.Read(Layout.Pending);
            var pending=Pending.Read(runner);
            runner.Verified(pending.Preparation,Codec.Hash(record));
            Checkpoint before;
            var oldFiles=LoadSnapshot(runner,pending.Folder,pending.digest,out before);
            if (pending.operation==SettingsReturn.Operation) CheckReturn(runner,pending,before,oldFiles);
            else if (oldFiles[Layout.State]!=null)
            {
                var state=Receipt.Parse(oldFiles[Layout.State]);
                runner.Match(state.plugins_dir);
                if (state.id!=pending.session) throw new InvalidDataException("O backup pertence a outra instalação.");
            }
            else if (oldFiles.Any(file=>file!=null))
                throw new InvalidDataException("O backup inicial não corresponde a uma instalação limpa.");
            // Every file must be one of the two known variants. Never overwrite
            // an unrelated manual repair that happened after the interruption.
            var current = Layout.Paths.Select(path => Codec.Hash(runner.Read(path,true))).ToArray();
            for (int i=0;i<current.Length;++i)
                if (current[i]!=before.hashes[i] && current[i]!=pending.after[i])
                    throw new IOException("O arquivo foi alterado fora do instalador. Preserve " + Layout.Paths[i] + ".");
            var order = oldFiles[Layout.Plugin]==null ? Layout.RemoveOrder : Layout.WriteOrder;
            foreach (int i in order) if (Writes(pending,i)) runner.Swap(i,current[i],oldFiles[i],pending.Folder);
            Verify(runner,before.hashes);
            before.RestoreFolders(runner);
            File.Delete(runner.Resolve(Layout.Pending));
            return runner.Resolve(pending.Folder);
        }
    }
}
