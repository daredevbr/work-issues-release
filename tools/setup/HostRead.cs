using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text.RegularExpressions;

namespace WorkIssues.Setup
{
    // An observation lasts one operation. The compiled host is a reference
    // for developers, not a whitelist of distributions for the player.
    internal sealed class HostRead : IDisposable
    {
        internal const string Advice="Recomendamos VISE 1.1.0 ou mais recente. Outras versões podem não funcionar.";
        private const string Descriptor="vise-bundle.json";
        private readonly List<IDisposable> held=new List<IDisposable>();
        internal readonly Dictionary<string,string> Hashes=new Dictionary<string,string>();
        internal readonly string Stamp, Family, Version;
        private readonly bool described;
        private readonly string[] executables;
        private readonly Runner runner;

        internal HostRead(Runner local)
        {
            runner=local;
            try
            {
                var parts=new List<string>{runner.Root,runner.Destination};
                held.Add(Runner.HoldDirectory(runner.Root,out string rootId));
                held.Add(Runner.HoldDirectory(runner.Destination,out string pluginsId));
                parts.Add(rootId);
                parts.Add(pluginsId);
                executables=LarpLayout.RuntimeFiles(runner);
                Family=executables.Contains("vodka.exe",StringComparer.OrdinalIgnoreCase) ? "VODKA" : "LARP";
                foreach (var exe in executables) Pin(exe,parts);
                LarpLayout.CheckRuntime(runner);
                Pin("vise.ini",parts);
                Pin(runner.Location.Profiles+"/1.0.2.1.json",parts);
                described=runner.Exists(Descriptor);
                foreach (var file in Layout.Dependencies)
                {
                    if (file==Descriptor && !described)
                    {
                        // Keep the four keys of receipt 11. The stamp distinguishes
                        // a missing descriptor from a file with zero bytes.
                        Hashes[file]=Codec.Hash(Array.Empty<byte>());
                        parts.Add(file+" absent");
                        continue;
                    }
                    Hashes[file]=Pin(file,parts,file!=Descriptor);
                }
                if (described) Version=ReadVersion();
                Stamp=Codec.Hash(Codec.Utf8.GetBytes(String.Join("\n",parts)));
                Unchanged();
            }
            catch { Dispose(); throw; }
        }

        private string Pin(string name,List<string> parts,bool dll=false)
        {
            if (name!=Descriptor) runner.Require(name);
            var file=File.Open(runner.Physical(name),FileMode.Open,FileAccess.Read,FileShare.Read);
            held.Add(file);
            string identity=Runner.SingleIdentity(file,name);
            if (file.Length==0 && name!=Descriptor)
                throw new IOException("Arquivo obrigatório vazio. "+name);
            if (dll) CheckDll(file,name);
            file.Position=0;
            string digest;
            using (var sha=SHA256.Create())
                digest=BitConverter.ToString(sha.ComputeHash(file)).Replace("-","");
            parts.Add(name+" "+identity+" "+digest);
            return digest;
        }

        private static void CheckDll(FileStream file,string name)
        {
            // Read PE32+ headers only. No LoadLibrary or code from the destination.
            string error="Confira "+name+". É necessária a DLL do VISE para Windows x64.";
            using (var reader=new BinaryReader(file,Codec.Utf8,true))
            {
                if (file.Length<64 || reader.ReadUInt16()!=0x5a4d) throw new IOException(error);
                file.Position=60;
                long pe=reader.ReadUInt32();
                if (pe<64 || pe>file.Length-24) throw new IOException(error);
                file.Position=pe;
                if (reader.ReadUInt32()!=0x4550 || reader.ReadUInt16()!=0x8664) throw new IOException(error);
                int count=reader.ReadUInt16();
                file.Position=pe+20;
                int optional=reader.ReadUInt16();
                long sections=pe+24+optional;
                if (count<1 || count>96 || optional<112 || sections+40L*count>file.Length ||
                    (reader.ReadUInt16() & 0x2002)!=0x2002 || reader.ReadUInt16()!=0x20b)
                    throw new IOException(error);
                bool code=false;
                for (int i=0;i<count;i++)
                {
                    file.Position=sections+40L*i+16;
                    long size=reader.ReadUInt32(),offset=reader.ReadUInt32();
                    if (size==0) continue;
                    if (offset<sections+40L*count || offset+size>file.Length) throw new IOException(error);
                    file.Position=sections+40L*i+36;
                    if ((reader.ReadUInt32() & 0x20000000)!=0) code=true;
                }
                if (!code) throw new IOException(error);
            }
        }

        private string ReadVersion()
        {
            if (new FileInfo(runner.Physical(Descriptor)).Length>1024*1024) return null;
            try
            {
                string version=Codec.Read<HostInfo>(runner.Read(Descriptor),Descriptor).version;
                return version!=null && Regex.IsMatch(version,@"\A[A-Za-z0-9][A-Za-z0-9 ._+-]{0,47}\z")
                    ? version : null;
            }
            catch (InvalidDataException) { return null; }
        }

        internal void Unchanged()
        {
            if (runner.Exists(Descriptor)!=described ||
                !executables.SequenceEqual(LarpLayout.RuntimeFiles(runner),StringComparer.OrdinalIgnoreCase))
                throw new IOException("O runtime ou o VISE mudou. Confira a pasta novamente.");
        }

        public void Dispose()
        {
            foreach (var file in held) file.Dispose();
            held.Clear();
        }
    }
}
