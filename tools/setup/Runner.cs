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
        private readonly Func<bool> running;
        internal Runner(string path) : this(path, DetectProcess) { }
        // Only the unit tests supply a synthetic process inventory. Neither
        // CLI nor UI accepts a flag to suppress checking for the game.
        internal Runner(string path, Func<bool> processInventory)
        {
            running=processInventory ?? throw new ArgumentNullException(nameof(processInventory));
            if (String.IsNullOrWhiteSpace(path)) throw new IOException("Choose your VODKA folder.");
            Root = Path.GetFullPath(path).TrimEnd('\\');
            if (Root.StartsWith(@"\\", StringComparison.Ordinal) || Root.Length <= 3 ||
                !Directory.Exists(Root))
                throw new DirectoryNotFoundException("Choose the local folder that contains vodka.exe.");
            for (var dir = new DirectoryInfo(Root); dir != null; dir = dir.Parent)
                RejectLink(dir.FullName, dir.Attributes);
            if (!Exists("vodka.exe")) throw new IOException("No vodka.exe here. Choose the VODKA runner folder.");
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

        private static void RejectLink(string path, FileAttributes attributes)
        {
            if ((attributes & FileAttributes.ReparsePoint) != 0)
                throw new IOException("The destination contains a link or reparse point. " + path);
        }
        private static void RejectHardLink(FileStream stream, string path)
        {
            FileInformation info;
            if (!GetFileInformationByHandle(stream.SafeFileHandle,out info) || info.LinkCount != 1)
                throw new IOException("Could not confirm this file has only one link. " + path);
        }
        internal string Resolve(string relative)
        {
            if (String.IsNullOrEmpty(relative) || Path.IsPathRooted(relative) || relative.Contains(":"))
                throw new IOException("Invalid path.");
            string current = Root;
            foreach (string part in relative.Split('\\','/'))
            {
                if (part.Length == 0 || part == "." || part == ".." || part.EndsWith(" ") || part.EndsWith("."))
                    throw new IOException("Invalid path component.");
                current = Path.Combine(current,part);
                try { RejectLink(current, File.GetAttributes(current)); }
                catch (FileNotFoundException) { }
                catch (DirectoryNotFoundException) { }
            }
            string full = Path.GetFullPath(current);
            if (!full.StartsWith(Root + "\\",StringComparison.OrdinalIgnoreCase))
                throw new IOException("Destination outside VODKA.");
            return full;
        }
        internal bool Exists(string path)
        {
            var full = Resolve(path);
            if (Directory.Exists(full)) throw new IOException("Expected a file but found a folder. " + path);
            return File.Exists(full);
        }
        internal bool IsFolder(string path)
        {
            var full = Resolve(path);
            if (File.Exists(full)) throw new IOException("Expected a folder but found a file. " + path);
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
                throw new FileNotFoundException("Missing file. " + relative);
            }
            using (var stream = File.Open(Resolve(relative), FileMode.Open,FileAccess.Read,FileShare.Read))
            {
                RejectHardLink(stream,relative);
                if (stream.Length > 64 * 1024 * 1024)
                    throw new IOException("File larger than expected. Check " + relative + ".");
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
                throw new InvalidDataException("File does not match the backup record. Keep " + relative + ".");
            return data;
        }
        internal void Require(string relative)
        {
            if (!Exists(relative) || new FileInfo(Resolve(relative)).Length == 0)
                throw new IOException("A required file is missing or empty. " + relative);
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
                throw new IOException("File changed during setup. Check " + path + ".");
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
            if (Codec.Hash(Read(path,true)) != after) throw new IOException("Could not verify " + path + ".");
        }

        internal void CheckHost(Dictionary<string,string> expected)
        {
            foreach (string path in new[]{"vodka.exe","vise.ini","vise-bundle.json","profiles/1.0.2.1.json"})
                Require(path);
            HostInfo vise = Codec.Read<HostInfo>(Read("vise-bundle.json"), "vise-bundle.json");
            if (vise.schema != "vise.bundle_manifest.v1" || vise.abi != "1.1" ||
                vise.platform != "windows-x64" || vise.target_build != "1.0.2.1" ||
                vise.version != "0.9.8" || vise.vicehook_abi != "0.30.0" || vise.entry_proxy != "xinput1_4.dll")
                throw new IOException("Install VISE 0.9.8 x64 for Scarlett 1.0.2.1 with ViceHook 0.30.0 from the same bundle.");
            foreach (string path in Layout.Dependencies)
            {
                Require(path);
                if (Codec.HashFile(Resolve(path)) != expected[path])
                    throw new IOException("The version of " + path + " does not match the tested VISE bundle. No module will be replaced.");
            }
        }
        internal string[] Warnings()
        {
            var messages = new List<string>();
            if (!String.IsNullOrWhiteSpace(Environment.GetEnvironmentVariable("LARP_MODS_DIR")))
                messages.Add("LARP_MODS_DIR is set. Check whether the runner also loads mods from another folder.");
            if (Exists("mods.ini") && File.ReadLines(Resolve("mods.ini")).Any(line =>
                System.Text.RegularExpressions.Regex.IsMatch(line, @"^\s*intimacy\.enabled\s*=\s*1\s*(?:[#;].*)?$",
                    System.Text.RegularExpressions.RegexOptions.IgnoreCase)))
                messages.Add("VISF has intimacy.enabled=1. Check this option if you see duplicate club shifts. Setup will leave it alone.");
            return messages.ToArray();
        }
        internal bool IsRunning() => running();
        private static bool DetectProcess()
        {
            foreach (var name in new[]{"vodka","game_scarlett_master","larp"})
            {
                var running = Process.GetProcessesByName(name);
                foreach (var process in running) process.Dispose();
                if (running.Length != 0) return true;
            }
            return false;
        }
        internal void RequireStopped()
        {
            if (IsRunning()) throw new IOException("Close the game and VODKA, then try again.");
        }
        internal sealed class Guard : IDisposable
        {
            private readonly Mutex mutex;
            internal Guard(string root)
            {
                string key = Codec.Hash(Codec.Utf8.GetBytes(root.ToUpperInvariant()));
                mutex = new Mutex(false,@"Local\WorkIssues-" + key);
                try
                {
                    if (!mutex.WaitOne(0))
                    {
                        mutex.Dispose();
                        throw new IOException("Another Work Issues operation is running. Wait for it to finish and try again.");
                    }
                }
                catch (AbandonedMutexException) { /* the journal will identify any incomplete transaction */ }
            }
            public void Dispose() { mutex.ReleaseMutex(); mutex.Dispose(); }
        }
    }
}
