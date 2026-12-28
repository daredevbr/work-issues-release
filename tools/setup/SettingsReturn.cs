using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;

namespace WorkIssues.Setup
{
    // All five earlier 0.9.10 builds share the WI module, SDKs and defaults.
    // The AE descriptor is keyed by its module digest, never by version alone.
    public sealed class LarpHistory
    {
        public Manifest common { get; set; }
        public Dictionary<string,string> providers { get; set; }
    }

    // Earlier lines are reinstalled by their own managers. This can
    // put back the exact three INIs from the same build, without interpreting
    // or writing any other provider's entry in the earlier receipt.
    internal static class SettingsReturn
    {
        internal const string Operation="RestoreSettings";
        // A 0.6.0 version string and even the WI module alone are ambiguous.
        // The 0.9.8 receipt predates the descriptor and pair extension fields.
        // The 0.9.9 receipt must match all four host entries and both fields.
        internal static Manifest PreviousBuild(Receipt state)
        {
            if (state.schema!=6 && state.schema!=7) throw Layout.InvalidManifest();
            bool hasDescriptor=state.schema==7;
            var pin=Codec.Read<Manifest>(Codec.Resource(hasDescriptor ? "wi.previous099" : "wi.previous"),
                                         "referência da 0.6.0 anterior");
            Release.CheckHost(pin.host);
            Layout.ValidateFiles(pin.files,true);
            Layout.ValidateFiles(state.files,true);
            if (pin.name!="Work Issues" || pin.schema!=3 || pin.version!="0.6.0" ||
                state.version!=pin.version || !Layout.ValidId(state.id) ||
                !Layout.ValidHash(pin.provider_manifest_sha256) ||
                state.provider_sha256!=pin.provider_sha256 || state.sdk_sha256!=pin.sdk_sha256 ||
                state.onlygram_sdk_sha256!=pin.onlygram_sdk_sha256 ||
                (hasDescriptor && (!Layout.ValidHash(pin.pair_dance_sdk_sha256) ||
                    state.pair_dance_sdk_sha256!=pin.pair_dance_sdk_sha256 ||
                    state.provider_manifest_sha256!=pin.provider_manifest_sha256)) ||
                !state.files.Select(f=>f.sha256).SequenceEqual(pin.files.Select(f=>f.sha256)) ||
                state.host==null || state.host.Count!=Layout.Dependencies.Length-(hasDescriptor ? 0 : 1) ||
                Layout.Dependencies.Where(name=>hasDescriptor || name!="vise-bundle.json")
                    .Any(name=>!state.host.TryGetValue(name,out var hash) || hash!=pin.host[name]))
                throw new IOException("O registro não corresponde ao kit "+(hasDescriptor ? "33e57c0." : "dc680b9."));
            return pin;
        }
        internal static Manifest LarpBuild(Receipt state)
        {
            Manifest pin;
            if (state.schema==9)
                pin=Codec.Read<Manifest>(Codec.Resource("wi.public051"),"referência pública do LARP");
            else if (state.schema==10)
            {
                var archive=Codec.Read<LarpHistory>(Codec.Resource("wi.larp0910"),"edição anterior do LARP");
                if (archive.common==null || archive.providers==null || !Layout.ValidHash(state.provider_sha256) ||
                    !archive.providers.TryGetValue(state.provider_sha256,out var descriptor) ||
                    !Layout.ValidHash(descriptor)) throw Layout.InvalidManifest();
                pin=archive.common;
                pin.provider_sha256=state.provider_sha256;
                pin.provider_manifest_sha256=descriptor;
            }
            else throw Layout.InvalidManifest();
            Release.CheckHost(pin.host);
            Release.CheckHost(state.host);
            Layout.ValidateFiles(pin.files);
            Layout.ValidateFiles(state.files);
            if (pin.name!="Work Issues" || pin.schema!=3 || pin.version!=(state.schema==9 ? "0.5.1" : "0.6.0") ||
                state.version!=pin.version || !Layout.ValidId(state.id) || String.IsNullOrEmpty(state.plugins_dir) ||
                state.provider_sha256!=pin.provider_sha256 || state.sdk_sha256!=pin.sdk_sha256 ||
                state.onlygram_sdk_sha256!=pin.onlygram_sdk_sha256 ||
                state.pair_dance_sdk_sha256!=pin.pair_dance_sdk_sha256 ||
                (state.schema==10 && !Layout.ValidHash(pin.pair_dance_sdk_sha256)) ||
                state.provider_manifest_sha256!=pin.provider_manifest_sha256 ||
                !state.files.Select(f=>f.sha256).SequenceEqual(pin.files.Select(f=>f.sha256)) ||
                Layout.Dependencies.Any(name=>state.host[name]!=pin.host[name]))
                throw new IOException("O registro não corresponde ao par "+pin.version+" do VISE "+Layout.PreviousVise+".");
            return pin;
        }
        internal static Receipt Earlier(byte[] raw)
        {
            if (raw==null) return null;
            var state=Codec.Read<Receipt>(raw,"active.json");
            if (!EarlierRelease(state)) return null;
            Validate(state);
            return state;
        }
        // Each version owns its last removal. A newer removal must not
        // obscure or replace the settings for the reinstalled version.
        private static int RemovalSchema(Receipt state)
        {
            if (state.schema==2 && state.version=="0.3.0") return 1;
            if (state.schema==4 && state.version=="0.4.0") return 2;
            if (state.schema==5 && state.version=="0.5.0") return 3;
            if (state.schema==6 && state.version=="0.6.0") return 4;
            if (state.schema==7 && state.version=="0.6.0") return 5;
            if (state.schema==9 && state.version=="0.5.1") return 7;
            if (state.schema==10 && state.version=="0.6.0") return 8;
            return 0;
        }
        private static bool EarlierRelease(Receipt state) => RemovalSchema(state)!=0;

        // The 0.3 manager also logged a provider before its four WI files.
        // Since 0.4 each WI manager owns exactly the four WI paths.
        private static int Offset(Receipt state) => state.schema==2 ? 1 : 0;
        private static void Validate(Receipt state)
        {
            if (!EarlierRelease(state) || !Layout.ValidId(state.id) ||
                state.files==null || state.files.Length!=Layout.State+Offset(state))
                throw Layout.InvalidManifest();
            if (state.schema>=9) { LarpBuild(state); return; }
            if (state.plugins_dir!=null) throw Layout.InvalidManifest();
            if (state.schema>=6) PreviousBuild(state);
            if (state.schema>=5 && (!Layout.ValidHash(state.sdk_sha256) ||
                !Layout.ValidHash(state.onlygram_sdk_sha256) || !Layout.ValidHash(state.provider_sha256)))
                throw Layout.InvalidManifest();
            for (int i=Layout.Plugin;i<Layout.State;++i) {
                var file=state.files[i+Offset(state)];
                if (file==null || file.path!=Layout.Legacy(Layout.Paths[i]) || !Layout.ValidHash(file.sha256))
                    throw Layout.InvalidManifest();
            }
        }
        internal static void VerifyDefaults(Receipt state,byte[][] current)
        {
            if (state==null) throw Layout.InvalidManifest();
            for (int i=Layout.Plugin;i<Layout.State;++i)
                if (Codec.Hash(current[i])!=state.files[i+Offset(state)].sha256)
                    throw new IOException("Há arquivos ausentes ou modificados. Seus arquivos atuais foram preservados.");
        }
        internal static string Plan(Runner runner,Receipt installed,byte[][] current,out byte[][] next)
        {
            next=null;
            VerifyDefaults(installed,current);
            runner.Match(installed.plugins_dir);
            var token=SettingsImport.LatestRemoval(runner,RemovalSchema(installed));
            if (token==null) return null;
            if (installed.schema>=6) {
                var pin=installed.schema>=9 ? LarpBuild(installed) : PreviousBuild(installed);
                runner.CheckHost(pin.host,installed.schema>=9 ? Layout.PreviousVise :
                    installed.schema==7 ? "0.9.9" : "0.9.8");
                runner.Location?.CheckCopies(runner,pin,current[Layout.Plugin].Length);
                runner.Verified(Layout.PluginRoot+"/AdultEnterprise.asi",pin.provider_sha256);
                runner.Verified(Layout.PluginRoot+"/AdultEnterprise.manifest.json",pin.provider_manifest_sha256);
            }
            var prior=SettingsImport.ReadRemoval(runner,token,out var folder,out var checkpoint);
            Validate(prior);
            int offset=Offset(installed);
            if (prior.id==installed.id || prior.schema!=installed.schema || prior.version!=installed.version ||
                prior.files[offset].sha256!=checkpoint.hashes[offset])
                throw Layout.InvalidManifest();
            if (installed.schema>=5 && (installed.provider_sha256!=prior.provider_sha256 ||
                installed.sdk_sha256!=prior.sdk_sha256 || installed.onlygram_sdk_sha256!=prior.onlygram_sdk_sha256))
                throw new IOException("O backup usa outra edição do Adult Enterprise. Os ajustes atuais foram preservados.");
            var restored=current.ToArray();
            bool changed=false;
            for (int i=Layout.Plugin;i<Layout.State;++i) {
                int old=i+offset;
                if (prior.files[old].sha256!=installed.files[old].sha256)
                    throw new IOException("O backup é de outra compilação. Seus arquivos atuais foram preservados.");
                if (i==Layout.Plugin) continue;
                if (!Layout.ValidHash(checkpoint.hashes[old])) throw Layout.InvalidManifest();
                var bytes=runner.Verified(folder+"/before/"+Layout.Archived[i],checkpoint.hashes[old]);
                // Reject incomplete or invalid edits. Never rewrite line endings
                // or transfer defaults from a different version on the way back.
                if (!bytes.SequenceEqual(Preferences.Merge(i,current[i],bytes,current[i])))
                    throw new IOException("O backup de ajustes está incompleto.");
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
                throw new IOException("Confira os ajustes disponíveis para esta instalação antes de restaurar.");
            var journal=new Journal(runner,installed.id,Operation,current);
            journal.Commit(restored);
            return "Ajustes e traduções da versão "+installed.version+" restaurados. Histórico em "+
                   runner.Resolve(journal.Folder);
        }
    }
}
