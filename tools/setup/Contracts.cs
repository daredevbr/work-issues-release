using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.Serialization;
using System.Runtime.Serialization.Json;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

namespace WorkIssues.Setup
{
    // These names are the entire write set outside the backup directory.
    // Manifests, INIs and previous receipts never supply destination paths.
    internal static class Layout
    {
        // LARP and the legacy manager have identical module versions but
        // distinct file ownership and recovery formats.
        internal const int ReceiptSchema = 11, OperationSchema = 9;
        internal const int LegacyReceipt = 8, LegacyOperation = 6;
        internal const string PluginRoot = "plugins";
        internal const string Vise = "1.1.0", Bridge = "0.34.0";
        internal const string PreviousVise = "0.9.10";
        internal const int Plugin = 0, Settings = 1, English = 2, Portuguese = 3, State = 4;
        internal const string History = "WorkIssues.backup";
        internal const string Pending = History + "/pending.json";
        internal const string ModDir = PluginRoot + "/WorkIssues";
        internal const string Locales = ModDir + "/locales";
        internal static readonly string[] Paths = {
            PluginRoot + "/WorkIssues.asi", ModDir + "/WorkIssues.ini",
            Locales + "/en.ini", Locales + "/pt-BR.ini", History + "/active.json"
        };
        internal static readonly string[] Archived = {
            "WorkIssues.bin", "WorkIssues.ini", "en.ini", "pt-BR.ini", "state.json"
        };
        internal static readonly string[] Dependencies = {"vise_core.dll", "ViceHook.dll", "xinput1_4.dll", "vise-bundle.json"};
        internal static readonly int[] WriteOrder = {Settings, English, Portuguese, Plugin, State};
        internal static readonly int[] RemoveOrder = {Plugin, Portuguese, English, Settings, State};
        internal static string DefaultRunner => Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "larp-more-better");
        internal static string Id() => Guid.NewGuid().ToString("N");
        internal static string Time() => DateTime.UtcNow.ToString("o");
        internal static bool ValidId(string id) => id != null && Regex.IsMatch(id, @"\A[a-f0-9]{32}\z");
        internal static bool ValidHash(string hash) => hash != null && Regex.IsMatch(hash, @"\A[A-F0-9]{64}\z");

        internal static Version VersionOf(string version)
        {
            Version v;
            if (version == null || !Regex.IsMatch(version, @"\A\d+\.\d+\.\d+\z") ||
                !Version.TryParse(version, out v) || v.ToString(3) != version)
                throw new InvalidDataException("O número da versão é inválido.");
            return v;
        }

        // Logical keys in old receipts are always relative to mods. Only
        // explicit legacy runtimes translate paths to that directory.
        internal static string Legacy(string path)
        {
            if (path==PluginRoot) return "mods";
            if (path!=null && path.StartsWith(PluginRoot+"/",StringComparison.Ordinal))
                return "mods"+path.Substring(PluginRoot.Length);
            return path;
        }
        internal static void ValidateFiles(Entry[] files, bool legacy=false)
        {
            if (files == null || files.Length != State) throw InvalidManifest();
            for (int i = 0; i < State; ++i)
                if (files[i] == null || files[i].path != (legacy ? Legacy(Paths[i]) : Paths[i]) || !ValidHash(files[i].sha256))
                    throw InvalidManifest();
        }
        internal static InvalidDataException InvalidManifest() =>
            new InvalidDataException("O manifesto de arquivos está incompleto ou incompatível.");
    }

    internal static class Codec
    {
        internal static readonly UTF8Encoding Utf8 = new UTF8Encoding(false, true);
        internal static string Hash(byte[] bytes)
        {
            if (bytes == null) return null;
            using (var sha = SHA256.Create())
                return BitConverter.ToString(sha.ComputeHash(bytes)).Replace("-", "");
        }
        internal static string HashFile(string path)
        {
            using (var file = File.OpenRead(path))
            using (var sha = SHA256.Create())
                return BitConverter.ToString(sha.ComputeHash(file)).Replace("-", "");
        }
        private static DataContractJsonSerializer Serializer<T>() =>
            new DataContractJsonSerializer(typeof(T), new DataContractJsonSerializerSettings {
                UseSimpleDictionaryFormat = true, MaxItemsInObjectGraph = 2048
            });
        internal static byte[] Json<T>(T data)
        {
            using (var stream = new MemoryStream())
            {
                Serializer<T>().WriteObject(stream, data);
                return stream.ToArray();
            }
        }
        internal static T Read<T>(byte[] bytes, string label) where T:class
        {
            try
            {
                if (bytes != null && bytes.Length > 0 && bytes.Length <= 1024 * 1024)
                {
                    using (var stream = new MemoryStream(bytes))
                    {
                        var item = Serializer<T>().ReadObject(stream) as T;
                        if (item != null) return item;
                    }
                }
            }
            catch (Exception e) when (e is SerializationException || e is FormatException ||
                                      e is System.Xml.XmlException || e is ArgumentException)
            {
                throw new InvalidDataException("Não foi possível ler " + label + ". Confira o arquivo JSON.", e);
            }
            throw new InvalidDataException("Arquivo ausente, vazio ou grande demais. Confira " + label + ".");
        }
        internal static byte[] Resource(string name)
        {
            using (var stream = Assembly.GetExecutingAssembly().GetManifestResourceStream(name))
            {
                if (stream == null) throw new InvalidDataException("Recurso ausente no instalador. " + name);
                using (var buffer = new MemoryStream())
                {
                    stream.CopyTo(buffer);
                    return buffer.ToArray();
                }
            }
        }
    }

    // Lowercase names keep the file format readable by the PowerShell 5.1 client.
    public sealed class Entry { public string path { get; set; } public string sha256 { get; set; } }
    public sealed class Manifest
    {
        public int schema { get; set; }
        public string name { get; set; }
        public string version { get; set; }
        public string source_sha256 { get; set; }
        public string sdk_sha256 { get; set; }
        public string onlygram_sdk_sha256 { get; set; }
        public string pair_dance_sdk_sha256 { get; set; }
        public string provider_sha256 { get; set; }
        public string provider_manifest_sha256 { get; set; }
        public Dictionary<string,string> host { get; set; }
        public Entry[] files { get; set; }
    }
    public sealed class HostInfo
    {
        public string schema { get; set; }
        public string abi { get; set; }
        public string version { get; set; }
        public string platform { get; set; }
        public string target_build { get; set; }
        public string vicehook_abi { get; set; }
        public string entry_proxy { get; set; }
    }
    public sealed class Receipt
    {
        public int schema { get; set; }
        public string id { get; set; }
        public string version { get; set; }
        public string plugins_dir { get; set; }
        public string installed { get; set; }
        public string updated { get; set; }
        public string sdk_sha256 { get; set; }
        public string onlygram_sdk_sha256 { get; set; }
        public string pair_dance_sdk_sha256 { get; set; }
        public string provider_sha256 { get; set; }
        public string provider_manifest_sha256 { get; set; }
        public Entry[] files { get; set; }
        public string previous { get; set; }
        public string previousDigest { get; set; }
        public bool hadWorkFolder { get; set; }
        public bool hadLocales { get; set; }
        public Dictionary<string,string> host { get; set; }
        internal string Folder => Layout.History + "/" + id;
        internal string DefaultFile(int i) => Folder + "/defaults/" + files[i].sha256 + ".ini";

        internal static Receipt Parse(byte[] bytes)
        {
            var state = Codec.Read<Receipt>(bytes,"active.json");
            bool legacy=state.schema==Layout.LegacyReceipt;
            if (!legacy && state.schema>=1 && state.schema<Layout.ReceiptSchema)
                throw new InvalidDataException("Há uma versão anterior do Work Issues nesta pasta. Use o gerenciador daquela versão para retirá-la antes da migração.");
            if ((legacy ? state.plugins_dir!=null : state.schema!=Layout.ReceiptSchema || String.IsNullOrEmpty(state.plugins_dir)) ||
                !Layout.ValidId(state.id) || !Layout.ValidHash(state.sdk_sha256) ||
                !Layout.ValidHash(state.onlygram_sdk_sha256) || !Layout.ValidHash(state.provider_sha256) ||
                !Layout.ValidHash(state.pair_dance_sdk_sha256) || !Layout.ValidHash(state.provider_manifest_sha256) ||
                (state.previous==null)!=(state.previousDigest==null) || (state.previous!=null &&
                (!Layout.ValidId(state.previous) || !Layout.ValidHash(state.previousDigest))))
                throw new InvalidDataException("O registro da instalação é inválido. Preserve a pasta de backup.");
            var version=Layout.VersionOf(state.version);
            if (version.Major!=0 || version.Minor!=6) throw Layout.InvalidManifest();
            Layout.ValidateFiles(state.files,legacy);
            Release.CheckHost(state.host);
            return state;
        }
    }

    // The EXE always uses its embedded release including when the CLI is used.
    // No module is run or loaded in order to inspect its contents.
    internal sealed class Release
    {
        internal readonly Manifest Meta;
        internal readonly byte[][] Bytes;
        internal readonly Version Version;
        internal static Release Embedded()
        {
            var meta = Codec.Read<Manifest>(Codec.Resource("wi.manifest"), "manifesto interno");
            if (meta.version != Assembly.GetExecutingAssembly().GetName().Version.ToString(3))
                throw new InvalidDataException("Versão interna divergente.");
            if (!Layout.ValidHash(meta.source_sha256) || Codec.Hash(Codec.Resource("wi.source"))!=meta.source_sha256)
                throw new InvalidDataException("O código-fonte desta versão não confere. Baixe novamente o instalador completo.");
            return new Release(meta, Enumerable.Range(0,Layout.State)
                .Select(i => Codec.Resource("wi.payload." + i)).ToArray());
        }
        internal string SourceName => "WorkIssues-" + Meta.version + "-source.zip";
        internal void ExportSource(string path)
        {
            // Independent from the runner and its transaction journal. Do not
            // open an existing file for writing, including a link or alias.
            if (String.IsNullOrEmpty(path) || path.Length<5 || path.IndexOf(':',2)>=0 ||
                !String.Equals(Path.GetExtension(path),".zip",StringComparison.OrdinalIgnoreCase))
                throw new IOException("Escolha um novo arquivo com a extensão .zip.");
            var full=Path.GetFullPath(path);
            if (File.Exists(full))
                throw new IOException("Já existe um arquivo com esse nome. Escolha outro local ou nome para preservar a cópia existente.");
            var data=Codec.Resource("wi.source");
            if (Codec.Hash(data)!=Meta.source_sha256) throw Layout.InvalidManifest();
            using (var file=new FileStream(full,FileMode.CreateNew,FileAccess.Write,FileShare.None))
            {
                file.Write(data,0,data.Length);
                file.Flush(true);
            }
            if (Codec.HashFile(full)!=Meta.source_sha256)
                throw new IOException("A cópia do código-fonte não passou na conferência.");
        }
        internal static void CheckHost(Dictionary<string,string> host)
        {
            if (host == null || host.Count!=Layout.Dependencies.Length ||
                Layout.Dependencies.Any(name => !host.ContainsKey(name) ||
                !Layout.ValidHash(host[name]))) throw Layout.InvalidManifest();
        }
        internal Release(Manifest metadata, byte[][] data)
        {
            Meta = metadata;
            Bytes = data;
            if (Meta.schema != 3 || Meta.name != "Work Issues" || !Layout.ValidHash(Meta.sdk_sha256) ||
                !Layout.ValidHash(Meta.onlygram_sdk_sha256) || !Layout.ValidHash(Meta.provider_sha256) ||
                !Layout.ValidHash(Meta.pair_dance_sdk_sha256) ||
                !Layout.ValidHash(Meta.provider_manifest_sha256) || data.Length != Layout.State)
                throw Layout.InvalidManifest();
            Version = Layout.VersionOf(Meta.version);
            Layout.ValidateFiles(Meta.files);
            CheckHost(Meta.host);
            for (int i = 0; i < data.Length; ++i)
                if (data[i] == null || data[i].Length == 0 || Codec.Hash(data[i]) != Meta.files[i].sha256)
                    throw new InvalidDataException("Conteúdo danificado no instalador. Obtenha uma cópia íntegra da versão.");
            Preferences.ValidateBundle(data);
        }
    }
}
