using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Threading;
using Microsoft.Win32.SafeHandles;

namespace WorkIssues.Setup
{
    // No registry changes, process termination, shell script or admin privileges.
    // Operations stay on a local runner volume. Every move is between fixed
    // destinations and a private staging folder on that volume.
    internal sealed class Runner
    {
        internal readonly string Root;
        internal readonly LarpLayout Location;
        internal string Plugins => Location?.Plugins ?? "mods";
        internal int ReceiptSchema => Location==null ? Layout.LegacyReceipt : Layout.ReceiptSchema;
        internal int OperationSchema => Location==null ? Layout.LegacyOperation : Layout.OperationSchema;
        internal void Match(string plugins)
        {
            if (Location!=null) Location.Match(plugins);
            else if (plugins!=null) throw Layout.InvalidManifest();
        }
        internal string Destination => Physical(Plugins);
        private readonly Func<bool> running;
        internal Runner(string path) : this(path, DetectProcess) { }
        // Only the unit tests supply a synthetic process inventory. Neither
        // CLI nor UI accepts a flag to suppress checking for the game.
        internal Runner(string path, Func<bool> processInventory, bool legacyFixture=false)
        {
            running=processInventory ?? throw new ArgumentNullException(nameof(processInventory));
            // Historical mods/ transactions use explicit synthetic fixtures only.
            // Production always resolves VISE plugins, including on VODKA.
            if (legacyFixture)
            {
                Root=Path.GetFullPath(path).TrimEnd('\\');
                if (Root.StartsWith(@"\\",StringComparison.Ordinal) || Root.Length<=3)
                    throw new IOException("Pasta legada inválida.");
                for (var dir=new DirectoryInfo(Root);dir!=null;dir=dir.Parent)
                    RejectLink(dir.FullName,dir.Attributes);
                Require("vodka.exe");
                return;
            }
            Root=LarpLayout.Select(path);
            Location=new LarpLayout(Read("vise.ini"));
        }

        [StructLayout(LayoutKind.Sequential)]
        private struct FileInformation
        {
            public uint Attributes;
            public System.Runtime.InteropServices.ComTypes.FILETIME Created, Accessed, Written;
            public uint Serial, SizeHigh, SizeLow, LinkCount, IndexHigh, IndexLow;
        }
        [DllImport("kernel32.dll", SetLastError=true)]
        [return: MarshalAs(UnmanagedType.Bool)]
        private static extern bool GetFileInformationByHandle(SafeFileHandle file, out FileInformation info);
        [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
        private static extern SafeFileHandle CreateFile(string path,uint access,uint sharing,IntPtr security,
            uint creation,uint attributes,IntPtr template);

        internal static SafeFileHandle HoldDirectory(string path,out string identity)
        {
            // FILE_READ_ATTRIBUTES, share read/write, OPEN_EXISTING,
            // FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT.
            var handle=CreateFile(path,0x80,3,IntPtr.Zero,3,0x02200000,IntPtr.Zero);
            FileInformation info;
            if (handle.IsInvalid || !GetFileInformationByHandle(handle,out info) ||
                (info.Attributes & 0x410)!=0x10)
            {
                handle.Dispose();
                throw new IOException("Não foi possível confirmar a pasta selecionada. "+path);
            }
            identity=FileIdentity(info);
            return handle;
        }
        private static string FileIdentity(FileInformation info) =>
            info.Serial.ToString("X8")+info.IndexHigh.ToString("X8")+info.IndexLow.ToString("X8");

        private static void RejectLink(string path, FileAttributes attributes)
        {
            if ((attributes & FileAttributes.ReparsePoint) != 0)
                throw new IOException("A pasta de destino contém um link ou ponto de redirecionamento. " + path);
        }
        internal static string SingleIdentity(FileStream stream, string path)
        {
            FileInformation info;
            if (!GetFileInformationByHandle(stream.SafeFileHandle,out info) || info.LinkCount != 1)
                throw new IOException("Não foi possível confirmar que o arquivo tem um só caminho. " + path);
            return FileIdentity(info);
        }
        internal static void RejectHardLink(FileStream stream, string path) => SingleIdentity(stream,path);
        internal string Resolve(string relative) => Physical(Location==null ? Layout.Legacy(relative) : Location.Map(relative));
        internal string Physical(string relative)
        {
            if (String.IsNullOrEmpty(relative) || Path.IsPathRooted(relative) || relative.Contains(":"))
                throw new IOException("Caminho inválido.");
            string current = Root;
            foreach (string part in relative.Split('\\','/'))
            {
                if (part.Length == 0 || part == "." || part == ".." || part.EndsWith(" ") || part.EndsWith("."))
                    throw new IOException("Componente de caminho inválido.");
                current = Path.Combine(current,part);
                try { RejectLink(current, File.GetAttributes(current)); }
                catch (FileNotFoundException) { }
                catch (DirectoryNotFoundException) { }
            }
            string full = Path.GetFullPath(current);
            if (!full.StartsWith(Root + "\\",StringComparison.OrdinalIgnoreCase))
                throw new IOException("Destino fora do runtime.");
            return full;
        }
        internal void VerifyProfile(string relative,string version)
        {
            using (var stream=File.Open(Physical(relative),FileMode.Open,FileAccess.Read,FileShare.Read))
            {
                RejectHardLink(stream,relative);
                if (stream.Length>1024*1024) throw new IOException("Perfil 1.0.2.1 inválido.");
                using (var data=new MemoryStream())
                {
                    stream.CopyTo(data);
                    if (Codec.Hash(data.ToArray())!=LarpLayout.ProfileHash(version))
                        throw new IOException("O perfil 1.0.2.1 difere do pacote do VISE "+version+".");
                }
            }
        }
        internal bool Exists(string path)
        {
            var full = Resolve(path);
            if (Directory.Exists(full)) throw new IOException("Existe uma pasta no lugar de um arquivo. " + path);
            return File.Exists(full);
        }
        internal bool IsFolder(string path)
        {
            var full = Resolve(path);
            if (File.Exists(full)) throw new IOException("Existe um arquivo no lugar de uma pasta. " + path);
            return Directory.Exists(full);
        }
        internal void EmptyOnly(string relative)
        {
            var full = Resolve(relative);
            if (Directory.Exists(full) && !Directory.EnumerateFileSystemEntries(full).Any())
                Directory.Delete(full,false);
        }
        internal byte[] Read(string relative, bool optional = false)
        {
            if (!Exists(relative))
            {
                if (optional) return null;
                throw new FileNotFoundException("Arquivo ausente. " + relative);
            }
            using (var stream = File.Open(Resolve(relative), FileMode.Open,FileAccess.Read,FileShare.Read))
            {
                RejectHardLink(stream,relative);
                if (stream.Length > 64 * 1024 * 1024)
                    throw new IOException("O arquivo é maior que o esperado. Confira " + relative + ".");
                using (var data = new MemoryStream())
                {
                    stream.CopyTo(data);
                    return data.ToArray();
                }
            }
        }
        internal byte[] Verified(string relative, string expected)
        {
            var data = Read(relative);
            if (Codec.Hash(data) != expected)
                throw new InvalidDataException("O arquivo diverge do backup registrado. Preserve " + relative + ".");
            return data;
        }
        internal void Require(string relative)
        {
            if (!Exists(relative) || new FileInfo(Resolve(relative)).Length == 0)
                throw new IOException("Arquivo obrigatório ausente ou vazio. " + relative);
        }
        internal void Create(string relative, byte[] bytes)
        {
            string dest = Resolve(relative);
            Directory.CreateDirectory(Path.GetDirectoryName(dest));
            using (var stream = new FileStream(Resolve(relative), FileMode.CreateNew,
                FileAccess.Write,FileShare.None, 32768, FileOptions.WriteThrough))
            {
                stream.Write(bytes,0,bytes.Length);
                stream.Flush(true);
            }
            Verified(relative, Codec.Hash(bytes));
        }
        internal void Publish(string temp, string relative, byte[] bytes)
        {
            Create(temp,bytes);
            File.Move(Resolve(temp),Resolve(relative));
            Verified(relative,Codec.Hash(bytes));
        }

        // All previous bytes are already journaled. Compare the current file
        // again just before publishing. A racing edit aborts the transaction.
        internal void Swap(int index, string expected, byte[] next, string transaction)
        {
            string path = Layout.Paths[index];
            string after = Codec.Hash(next);
            string temp = transaction + "/swap-" + Layout.Id();
            if (expected != after && next != null) Create(temp+".tmp", next);
            string current = Codec.Hash(Read(path,true));
            if (current != expected)
                throw new IOException("O arquivo mudou durante a operação. Confira " + path + ".");
            if (current == after) return;
            string dest = Resolve(path);
            Directory.CreateDirectory(Path.GetDirectoryName(dest));
            string old = temp + ".bin";
            if (next == null) File.Move(dest,Resolve(old));
            else if (current == null) File.Move(Resolve(temp+".tmp"),dest);
            else File.Replace(Resolve(temp+".tmp"),dest,Resolve(old));
            if (current != null)
            {
                Verified(old,current);
                File.Delete(Resolve(old)); // only redundant bytes, also present in the snapshot
            }
            if (Codec.Hash(Read(path,true)) != after) throw new IOException("Falha ao conferir " + path + ".");
        }

        internal void CheckHost(Dictionary<string,string> expected, string version=Layout.Vise)
        {
            Release.CheckHost(expected);
            if (Location==null)
                foreach (string path in new[]{"vodka.exe","vise.ini","profiles/1.0.2.1.json"}) Require(path);
            else if (version!=Layout.Vise && version!=Layout.PreviousVise) throw Layout.InvalidManifest();
            const string bundle="vise-bundle.json";
            var descriptor=Read(bundle);
            if (Codec.Hash(descriptor)!=expected[bundle])
                throw new IOException("O vise-bundle.json não corresponde ao VISE "+version+
                    " deste conjunto. Mantenha os quatro arquivos do mesmo pacote.");
            HostInfo vise = Codec.Read<HostInfo>(descriptor, bundle);
            string bridge=version==Layout.Vise ? Layout.Bridge : "0.30.0";
            if (vise.schema != "vise.bundle_manifest.v1" || vise.abi != "1.1" ||
                vise.platform != "windows-x64" || vise.target_build != "1.0.2.1" ||
                vise.version != version || vise.vicehook_abi != bridge || vise.entry_proxy != "xinput1_4.dll")
                throw new IOException("É necessário o VISE "+version+" x64 com o ViceHook "+bridge+" do pacote para Scarlett 1.0.2.1.");
            foreach (string path in Layout.Dependencies)
            {
                if (path==bundle) continue;
                Require(path);
                if (Codec.Hash(Read(path)) != expected[path])
                    throw new IOException("A versão de " + path + " não corresponde ao VISE da instalação anterior. Nenhum módulo será trocado.");
            }
        }
        internal string[] Warnings()
        {
            var messages = new List<string>();
            if (!String.IsNullOrWhiteSpace(Environment.GetEnvironmentVariable("LARP_MODS_DIR")))
                messages.Add("LARP_MODS_DIR está definido. Confira se o runner usa também outra pasta de mods.");
            if (Exists("mods.ini") && File.ReadLines(Resolve("mods.ini")).Any(line =>
                System.Text.RegularExpressions.Regex.IsMatch(line, @"^\s*intimacy\.enabled\s*=\s*1\s*(?:[#;].*)?$",
                    System.Text.RegularExpressions.RegexOptions.IgnoreCase)))
                messages.Add("O VISF tem intimacy.enabled=1. Se houver dois turnos no clube, confira essa opção. Ela será mantida.");
            return messages.ToArray();
        }
        internal bool IsRunning() => running() || (Location!=null && LarpLayout.Busy());
        private static bool DetectProcess()
        {
            foreach (var name in new[]{"vodka","vodka-launcher","game_scarlett_master","larp","larp-launcher","larp-more-better"})
            {
                var running = Process.GetProcessesByName(name);
                foreach (var process in running) process.Dispose();
                if (running.Length != 0) return true;
            }
            return false;
        }
        internal void RequireStopped()
        {
            if (IsRunning()) throw new IOException("Feche o jogo e o launcher, depois tente novamente.");
        }
        internal sealed class Guard : IDisposable
        {
            private readonly Mutex mutex;
            private readonly FileStream config;
            internal readonly HostRead Host;
            internal Guard(Runner runner) : this(runner.Root)
            {
                try
                {
                    config=runner.Location?.Lock(runner);
                    if (config!=null) Host=new HostRead(runner);
                }
                catch { Dispose(); throw; }
            }
            internal Guard(string root)
            {
                string key = Codec.Hash(Codec.Utf8.GetBytes(root.ToUpperInvariant()));
                mutex = new Mutex(false,@"Local\WorkIssues-" + key);
                try
                {
                    if (!mutex.WaitOne(0))
                    {
                        mutex.Dispose();
                        throw new IOException("Outra operação do Work Issues está em andamento. Aguarde e tente novamente.");
                    }
                }
                catch (AbandonedMutexException) { /* the journal will identify any incomplete transaction */ }
            }
            public void Dispose()
            {
                try { try { Host?.Dispose(); } finally { config?.Dispose(); } }
                finally { mutex.ReleaseMutex(); mutex.Dispose(); }
            }
        }
    }
}
