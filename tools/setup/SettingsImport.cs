using System;
using System.Globalization;
using System.IO;
using System.Linq;

namespace WorkIssues.Setup
{
    // Opt-in import from a completed removal in the same runner. Only three
    // known text files can be read. No module or destination is taken from
    // the previous installation's metadata.
    internal static class SettingsImport
    {
        // Offer just the newest removal from this runner. Do not silently
        // substitute an older backup if the latest one has no edits or fails.
        internal static string LatestRemoval(Runner runner,int? schema=null)
        {
            if (!runner.IsFolder(Layout.History) || runner.Exists(Layout.Pending)) return null;
            string selected=null;
            var latest=DateTimeOffset.MinValue;
            bool tied=false;
            foreach (var folder in Directory.EnumerateDirectories(runner.Resolve(Layout.History)))
            {
                string id=Path.GetFileName(folder);
                if (!Layout.ValidId(id)) continue;
                string changes=Layout.History+"/"+id+"/changes";
                if (!runner.IsFolder(changes)) continue;
                foreach (var item in Directory.EnumerateDirectories(runner.Resolve(changes)))
                {
                    string step=Path.GetFileName(item);
                    if (!Layout.ValidId(step)) continue;
                    string record=changes+"/"+step+"/operation.json";
                    if (!runner.Exists(record)) continue;
                    var operation=Codec.Read<Pending>(runner.Read(record),"operation.json");
                    if (operation.operation!="Remove" || (schema.HasValue && operation.schema!=schema)) continue;
                    if (!DateTimeOffset.TryParse(operation.timestamp,CultureInfo.InvariantCulture,
                        DateTimeStyles.AssumeUniversal,out var time)) throw Layout.InvalidManifest();
                    if (time<latest) continue;
                    tied=time==latest;
                    latest=time;
                    selected=id+"/"+step;
                }
            }
            return tied ? null:selected;
        }

        internal static string Suggest(Runner runner,byte[][] defaults)
        {
            if (runner.Exists(Layout.Paths[Layout.State])) return null;
            var selected=LatestRemoval(runner);
            if (selected==null) return null;
            var imported=defaults.Select(b=>b==null?null:(byte[])b.Clone()).ToArray();
            Apply(runner,selected,imported);
            return imported.Skip(Layout.Settings).Take(Layout.State-Layout.Settings).Select(Codec.Hash)
                .SequenceEqual(defaults.Skip(Layout.Settings).Take(Layout.State-Layout.Settings).Select(Codec.Hash))
                ? null : selected;
        }

        internal static Receipt ReadRemoval(Runner runner,string token,out string folder,out Checkpoint before)
        {
            var ids=token.Split('/');
            if (ids.Length!=2 || !Layout.ValidId(ids[0]) || !Layout.ValidId(ids[1]))
                throw new InvalidDataException("Use o identificador da instalação e o da remoção separados por uma barra.");
            string history=Layout.History+"/"+ids[0];
            folder=history+"/changes/"+ids[1];
            var op=Codec.Read<Pending>(runner.Read(folder+"/operation.json"),"operation.json");
            if (op.schema<1 || op.schema>runner.OperationSchema || op.step!=ids[1] || op.session!=ids[0] ||
                op.operation!="Remove" || !Layout.ValidHash(op.digest) ||
                op.after==null || op.after.Length<2 || op.after.Last()!=null ||
                (op.schema>=3 && op.after.Any(value=>value!=null)))
                throw Layout.InvalidManifest();
            before=Codec.Read<Checkpoint>(runner.Verified(folder+"/before.json",op.digest),"before.json");
            if (before.schema!=1 || before.hashes==null || before.hashes.Length<Layout.Paths.Length ||
                op.after.Length!=before.hashes.Length ||
                !Layout.ValidHash(before.hashes.Last())) throw Layout.InvalidManifest();
            var raw=runner.Verified(folder+"/before/state.json",before.hashes.Last());
            var previous=op.schema==Layout.OperationSchema || op.schema==Layout.LegacyOperation
                ? Receipt.Parse(raw) : Codec.Read<Receipt>(raw,"state.json");
            if (op.schema>=7)
            {
                if (runner.Location==null) throw Layout.InvalidManifest();
                runner.Match(op.plugins_dir);
                runner.Match(previous.plugins_dir);
                if (op.schema==7 || op.schema==8) SettingsReturn.LarpBuild(previous);
            }
            else if (op.plugins_dir!=null || previous.plugins_dir!=null) throw Layout.InvalidManifest();
            if (previous.id!=ids[0] || previous.files==null ||
                previous.files.Length+1!=before.hashes.Length || previous.files.Any(f=>f==null))
                throw Layout.InvalidManifest();
            if (op.schema>=4) {
                if (previous.schema!=op.schema+2) throw Layout.InvalidManifest();
                if (op.schema==4 || op.schema==5) SettingsReturn.PreviousBuild(previous);
                if (before.hashes[Layout.Plugin]!=previous.files[Layout.Plugin].sha256)
                    throw Layout.InvalidManifest();
            }
            if ((op.schema==3 && (previous.schema!=5 || previous.version!="0.5.0")) ||
                (op.schema<3 && previous.schema>=5)) throw Layout.InvalidManifest();
            return previous;
        }

        internal static void Apply(Runner runner,string token,byte[][] target)
        {
            var previous=ReadRemoval(runner,token,out var folder,out var before);
            if (previous.schema>=6 && token!=LatestRemoval(runner))
                throw new IOException("O histórico mudou. Confira os ajustes da última remoção antes de instalar.");
            for (int i=Layout.Settings;i<Layout.State;++i)
            {
                var key=previous.schema>=9 ? Layout.Paths[i] : Layout.Legacy(Layout.Paths[i]);
                int old=Array.FindIndex(previous.files,f=>f.path==key);
                if (old<0 || !Layout.ValidHash(previous.files[old].sha256) ||
                    !Layout.ValidHash(before.hashes[old])) throw Layout.InvalidManifest();
                var baseline=runner.Verified(previous.DefaultFile(old),previous.files[old].sha256);
                var edited=runner.Verified(folder+"/before/"+Layout.Archived[i],before.hashes[old]);
                target[i]=Preferences.Merge(i,baseline,edited,target[i]);
            }
            Preferences.ValidateBundle(target);
        }
    }
}
