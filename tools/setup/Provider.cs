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
        private const string Binary="plugins/AdultEnterprise.asi";
        private const string Descriptor="plugins/AdultEnterprise.manifest.json";
        private const string Missing="Install Adult Enterprise 0.5.1 in the same VISE plugin folder. Its module still reports 0.5.0.";

        internal static void Check(Runner runner,string sdkHash,string phoneHash,string binaryHash,string manifestHash)
        {
            if (!runner.Exists(Binary) || !runner.Exists(Descriptor))
                throw new IOException(Missing);
            var meta=Codec.Read<ProviderManifest>(runner.Verified(Descriptor,manifestHash),"AdultEnterprise.manifest.json");
            if (meta.laboratory || meta.schema!=1 || meta.version!="0.5.0" || meta.provider!="Adult Enterprise" ||
                meta.abi!=2 || meta.module!="AdultEnterprise.asi" || meta.entry!="AdultEnterpriseGetApi" ||
                meta.onlygramAbi!=1 || meta.onlygramEntry!="AdultEnterpriseGetOnlygram" ||
                !String.Equals(meta.onlygramSdkSha256,phoneHash,StringComparison.OrdinalIgnoreCase) ||
                meta.arch!="x64" || meta.content!="AdultEnterprise" || meta.config!="AdultEnterprise.ini" ||
                !String.Equals(meta.sdkSha256,sdkHash,StringComparison.OrdinalIgnoreCase) ||
                !String.Equals(meta.sha256,binaryHash,StringComparison.OrdinalIgnoreCase))
                throw new IOException("This build of Adult Enterprise doesn't match the one we tested. Open Details for the required module hash.");
            runner.Verified(Binary,binaryHash);
            if (meta.conflicts==null || meta.conflicts.Length==0 ||
                meta.conflicts.Any(name=>name==null || !Regex.IsMatch(name,@"\A[A-Za-z0-9_-][A-Za-z0-9._-]{0,90}\.asi\z",RegexOptions.IgnoreCase)))
                throw new InvalidDataException("The AE manifest needs a valid list of incompatible modules.");
            foreach (var item in meta.conflicts)
                if (runner.Exists("plugins/"+item))
                    throw new IOException("Another provider is installed. Use the matching installer to resolve the conflict with "+item+".");
        }
    }
}
