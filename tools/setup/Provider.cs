using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.RegularExpressions;

namespace WorkIssues.Setup
{
    // Only the AE manager owns its binary, metadata, INI and content tree.
    // Inspect the dependency without loading executable code from a runner.
    public sealed class ProviderManifest
    {
        public int schema { get; set; }
        public bool laboratory { get; set; }
        public string provider { get; set; }
        public string version { get; set; }
        public int abi { get; set; }
        public int onlygramAbi { get; set; }
        public string onlygramEntry { get; set; }
        public string onlygramSdkSha256 { get; set; }
        public string module { get; set; }
        public string entry { get; set; }
        public string arch { get; set; }
        public string sha256 { get; set; }
        public string sdkSha256 { get; set; }
        public string content { get; set; }
        public string config { get; set; }
        public string[] conflicts { get; set; }
    }

    internal static class Provider
    {
        private const string Binary=Layout.PluginRoot+"/AdultEnterprise.asi";
        private const string Descriptor=Layout.PluginRoot+"/AdultEnterprise.manifest.json";
        private const string Assets=Layout.PluginRoot+"/AdultEnterprise/";
        private const string Missing="Instale o Adult Enterprise "+Target.ProviderVersion+" com Onlygram na mesma pasta de plugins.";

        internal static void Check(Runner runner,string sdkHash,string phoneHash,string binaryHash,string manifestHash)
        {
            if (!runner.Exists(Binary) || !runner.Exists(Descriptor))
                throw new IOException(Missing);
            // Parse exactly the bytes that match the descriptor selected for this build.
            var descriptor=runner.Read(Descriptor);
            if (Codec.Hash(descriptor)!=manifestHash)
                throw new IOException("O manifesto do Adult Enterprise difere da revisão exigida. Confira os dois arquivos do mesmo pacote em Detalhes.");
            var meta=Codec.Read<ProviderManifest>(descriptor,"AdultEnterprise.manifest.json");
            if (meta.laboratory || meta.schema!=1 || meta.version!=Target.ProviderVersion || meta.provider!="Adult Enterprise" ||
                meta.abi!=2 || meta.module!="AdultEnterprise.asi" || meta.entry!="AdultEnterpriseGetApi" ||
                meta.onlygramAbi!=1 || meta.onlygramEntry!="AdultEnterpriseGetOnlygram" ||
                !String.Equals(meta.onlygramSdkSha256,phoneHash,StringComparison.OrdinalIgnoreCase) ||
                meta.arch!="x64" || meta.content!="AdultEnterprise" || meta.config!="AdultEnterprise.ini" ||
                !String.Equals(meta.sdkSha256,sdkHash,StringComparison.OrdinalIgnoreCase) ||
                !String.Equals(meta.sha256,binaryHash,StringComparison.OrdinalIgnoreCase))
                throw new IOException("A edição do Adult Enterprise difere da validada para este pacote. Consulte Detalhes para conferir o módulo esperado.");
            var binary=runner.Verified(Binary,binaryHash);
            if (meta.conflicts==null || meta.conflicts.Length==0 ||
                meta.conflicts.Any(name=>name==null || !Regex.IsMatch(name,@"\A[A-Za-z0-9_-][A-Za-z0-9._-]{0,90}\.asi\z",RegexOptions.IgnoreCase)))
                throw new InvalidDataException("A lista de módulos incompatíveis está ausente ou inválida no manifesto do AE.");
            foreach (var item in meta.conflicts)
                if (runner.Exists(Layout.PluginRoot+"/"+item))
                    throw new IOException("Outro provedor está presente na pasta de plugins. Use o gerenciador correspondente para resolver o conflito com "+item+".");
            foreach (var path in Directory.EnumerateFiles(runner.Resolve(Layout.PluginRoot),"*.asi"))
            {
                var name=Path.GetFileName(path);
                if (String.Equals(name,meta.module,StringComparison.OrdinalIgnoreCase)) continue;
                var other=Layout.PluginRoot+"/"+name;
                if (new FileInfo(runner.Resolve(other)).Length==binary.Length &&
                    Codec.Hash(runner.Read(other))==binaryHash)
                    throw new IOException("Há uma segunda cópia do Adult Enterprise na pasta de plugins. Confira "+name+".");
            }
            // AE can install the two modules before its optional library.
            // The legacy path keeps the admission rule of its original kit.
            if (runner.Location!=null) return;
            if (!ContainsFile(runner,Assets+"data/scenes",".json") ||
                !ContainsFile(runner,Assets+"animations",".oanim"))
                throw new IOException("Faltam definições de cena ou arquivos de animação. "+Missing);
        }

        private static bool ContainsFile(Runner runner,string root,string extension)
        {
            // Resolve every directory before descending, including user pack
            // subfolders. No reparse point or path from a manifest is followed.
            if (!runner.IsFolder(root)) return false;
            var queue=new Queue<string>();
            queue.Enqueue(root);
            while (queue.Count!=0)
            {
                var current=queue.Dequeue();
                foreach (var file in Directory.EnumerateFileSystemEntries(runner.Resolve(current)))
                {
                    var relative=current+"/"+Path.GetFileName(file);
                    var resolved=runner.Resolve(relative);
                    if (Directory.Exists(resolved)) queue.Enqueue(relative);
                    else if (String.Equals(Path.GetExtension(resolved),extension,StringComparison.OrdinalIgnoreCase)
                             && new FileInfo(resolved).Length>0) return true;
                }
            }
            return false;
        }
    }
}
