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
                throw new InvalidDataException("Separate the installation ID and the removal ID with a slash.");
            string history=Layout.History+"/"+ids[0];
            folder=history+"/changes/"+ids[1];
            var op=Codec.Read<Pending>(runner.Read(folder+"/operation.json"),"operation.json");
            if ((op.schema!=1 && op.schema!=2 && op.schema!=3 && op.schema!=7) || op.step!=ids[1] || op.session!=ids[0] ||
                op.operation!="Remove" || !Layout.ValidHash(op.digest) ||
                op.after==null || op.after.Length<2 || op.after.Last()!=null || (op.schema>=3 && op.after.Any(x=>x!=null)))
                throw Layout.InvalidManifest();
            before=Codec.Read<Checkpoint>(runner.Verified(folder+"/before.json",op.digest),"before.json");
            if (before.schema!=1 || before.hashes==null || before.hashes.Length<Layout.Paths.Length ||
                op.after.Length!=before.hashes.Length ||
                !Layout.ValidHash(before.hashes.Last())) throw Layout.InvalidManifest();
            var previous=Codec.Read<Receipt>(
                runner.Verified(folder+"/before/state.json",before.hashes.Last()),"state.json");
            if (previous.id!=ids[0] || previous.files==null ||
                previous.files.Length+1!=before.hashes.Length || previous.files.Any(f=>f==null))
                throw Layout.InvalidManifest();
            if (op.schema==7)
            {
                runner.Location.Match(op.plugins_dir);
                runner.Location.Match(previous.plugins_dir);
                if (previous.schema!=9 || previous.version!="0.5.1") throw Layout.InvalidManifest();
                Layout.ValidateFiles(previous.files);
            }
            else if (op.schema==3 && (previous.schema!=5 || previous.version!="0.5.0"))
                throw Layout.InvalidManifest();
            else if (op.schema<3 && previous.schema>=5) throw Layout.InvalidManifest();
            if (op.schema>=3 && (previous.files[0].sha256!=before.hashes[0] ||
                previous.files[0].sha256!="6F0F7AABB7AC7F2C765104A281FFD4593F88E33584456950383EE2ABF0382A8D"))
                throw Layout.InvalidManifest();
            return previous;
        }

        internal static void Apply(Runner runner,string token,byte[][] target)
        {
            if (token!=LatestRemoval(runner)) throw new IOException("The latest backup changed. Check again.");
            var previous=ReadRemoval(runner,token,out var folder,out var before);
            for (int i=Layout.Settings;i<Layout.State;++i)
            {
                string key=previous.schema<9 ? Layout.Paths[i].Replace("plugins/","mods/") : Layout.Paths[i];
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
