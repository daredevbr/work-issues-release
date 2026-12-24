using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace WorkIssues.Setup
{
    // VISE resolves both paths below the directory that contains its core.
    // Paths inside the package are logical names, never instructions to write
    // to an absolute location or to the path in an old receipt.
    internal sealed class LarpLayout
    {
        internal const string ProfileHash="4716AFF968E8541F5920D983673C901961A6A1DB96353110E928FF70D6BDFA22";
        internal readonly string Plugins, Profiles;
        private readonly string iniHash;
        private static readonly StringComparer Same=StringComparer.OrdinalIgnoreCase;
        private static readonly char[] White={' ','\t','\r'};

        private static readonly Regex RuntimeName=new Regex(@"\A(?:cnf-)?larp[a-z0-9_.-]*\.exe\z",
            RegexOptions.IgnoreCase|RegexOptions.CultureInvariant);
        private static readonly Regex OtherTool=new Regex(@"setup|launcher|install|crash|updat|helper|gpufixer",
            RegexOptions.IgnoreCase|RegexOptions.CultureInvariant);

        internal static bool Busy()
        {
            var list=System.Diagnostics.Process.GetProcesses();
            try
            {
                foreach (var item in list)
                {
                    try { if (RuntimeName.IsMatch(item.ProcessName+".exe")) return true; }
                    catch (InvalidOperationException) when (item.HasExited) { }
                }
                return false;
            }
            finally { foreach (var item in list) item.Dispose(); }
        }

        private static string Outer(string root) =>
            Same.Equals(Path.GetFileName(root),"bin") ? Path.GetDirectoryName(root) : root;

        private static string[] Runners(string root)
        {
            if (!Directory.Exists(root)) return new string[0];
            CheckParents(root);
            return Directory.EnumerateFiles(root,"*.exe")
                .Select(Path.GetFileName)
                .Where(p=>RuntimeName.IsMatch(p) && !OtherTool.IsMatch(p)).ToArray();
        }

        internal static string Select(string path)
        {
            if (String.IsNullOrWhiteSpace(path)) throw new IOException("Choose your LARP folder or its bin folder.");
            var selected=Path.GetFullPath(path).TrimEnd('\\');
            if (selected.StartsWith(@"\\",StringComparison.Ordinal) || selected.Length<=3 || !Directory.Exists(selected))
                throw new DirectoryNotFoundException("Choose a local LARP folder.");
            string parent=Outer(selected);
            if (parent==null || parent.Length<=3 || new DriveInfo(Path.GetPathRoot(parent)).DriveType!=DriveType.Fixed)
                throw new IOException("Choose a fixed local drive.");
            string bin=Path.Combine(parent,"bin");
            bool flat=Runners(parent).Length>0, nested=Runners(bin).Length>0;
            if (flat && nested) throw new IOException("Two LARP runtimes found. Choose a single runtime.");
            if (nested) return bin;
            if (flat && Same.Equals(parent,selected)) return parent;
            throw new IOException("No LARP runtime found. Choose the LARP folder or its bin folder.");
        }

        internal static void CheckRuntime(Runner runner)
        {
            string[] found=Runners(runner.Root);
            if (found.Length==0) throw new IOException("Missing LARP runtime.");
            foreach (string name in found)
            {
                using (var stream=File.Open(runner.Physical(name),FileMode.Open,FileAccess.Read,FileShare.Read))
                using (var reader=new BinaryReader(stream))
                {
                    Runner.RejectHardLink(stream,name);
                    const string message="Expected a Windows x64 LARP runtime.";
                    if (stream.Length<64 || reader.ReadUInt16()!=0x5a4d) throw new IOException(message);
                    stream.Position=60;
                    long offset=reader.ReadUInt32();
                    if (offset<64 || offset>stream.Length-24) throw new IOException(message);
                    stream.Position=offset;
                    if (reader.ReadUInt32()!=0x4550 || reader.ReadUInt16()!=0x8664)
                        throw new IOException(message);
                }
            }
        }

        [System.Runtime.InteropServices.DllImport("kernel32.dll",CharSet=System.Runtime.InteropServices.CharSet.Unicode)]
        private static extern uint GetLongPathName(string name,StringBuilder buffer,uint length);

        private static void CheckParents(string root)
        {
            var expanded=new StringBuilder(32768);
            uint length=GetLongPathName(root,expanded,(uint)expanded.Capacity);
            if (length==0 || length>=expanded.Capacity || !Same.Equals(root,expanded.ToString()))
                throw new IOException("Select the full folder name, without short paths or aliases.");
            for (var dir=new DirectoryInfo(root);dir!=null;dir=dir.Parent)
                if ((dir.Attributes & FileAttributes.ReparsePoint)!=0)
                    throw new IOException("Choose a runtime without links or reparse points.");
        }

        private static string Safe(string value)
        {
            var parts=value.Replace('\\','/').Split('/');
            if (value.Length==0 || value.Length>149 ||
                parts.Any(p=>!Regex.IsMatch(p,@"\A[A-Za-z0-9_-][A-Za-z0-9_. -]*\z") || p.Length==0 || p=="." || p==".." || p.EndsWith(".") || p.EndsWith(" ") ||
                    p.IndexOfAny(Path.GetInvalidFileNameChars())>=0 ||
                    p.Any(c=>Char.IsControl(c)) ||
                    Regex.IsMatch(p,@"\A(?:con|nul|aux|prn|conin\$|conout\$|com[0-9¹²³]|lpt[0-9¹²³]) *(?:\.|\z)",
                                  RegexOptions.IgnoreCase|RegexOptions.CultureInvariant)) ||
                parts.Any(p=>p.EndsWith(".backup",StringComparison.OrdinalIgnoreCase) ||
                    Same.Equals(p,"AdultEnterprise.Library") || Same.Equals(p,"AE-WorkIssues-0.5.0")))
                throw new IOException("Unsafe or ambiguous path in vise.ini. Check [vise] plugins_dir and profiles_dir.");
            return String.Join("/",parts);
        }

        internal LarpLayout(byte[] ini)
        {
            if (ini.Length>256*1024 || Array.IndexOf(ini,(byte)0)>=0)
                throw new InvalidDataException("Check the size and UTF-8 encoding of vise.ini.");
            iniHash=Codec.Hash(ini);
            string text=Codec.Utf8.GetString(ini);
            if (text.Length!=0 && text[0]=='\uFEFF') text=text.Substring(1);
            bool vise=false,seen=false;
            var keys=new HashSet<string>(Same);
            string plugins=null,profiles=null;
            foreach (string raw in text.Split('\n'))
            {
                int comment=raw.IndexOfAny(new[]{'#',';'});
                string line=(comment<0 ? raw : raw.Substring(0,comment)).Trim(White);
                if (line.Length==0) continue;
                if (line[0]=='[')
                {
                    if (!line.EndsWith("]",StringComparison.Ordinal))
                        throw new IOException("Invalid section in vise.ini.");
                    var section=line.Substring(1,line.Length-2).Trim(White);
                    vise=Same.Equals(section,"vise");
                    if (!vise && !Same.Equals(section,"luau") && !Same.Equals(section,"dev_bridge") && line!="[tracer]")
                        throw new IOException("Unknown section in vise.ini. Check your VISE version.");
                    if (vise && seen) throw new IOException("Duplicate [vise] section.");
                    seen|=vise;
                    continue;
                }
                if (!vise) continue;
                int eq=line.IndexOf('=');
                if (eq<1) throw new IOException("Invalid key in [vise].");
                var key=line.Substring(0,eq).Trim(White);
                var value=line.Substring(eq+1).Trim(White);
                if (key.Length==0 || !keys.Add(key)) throw new IOException("Empty or repeated key in [vise].");
                if (Same.Equals(key,"plugins_dir")) plugins=Safe(value);
                if (Same.Equals(key,"profiles_dir")) profiles=Safe(value);
                if (Same.Equals(key,"enable_save_blob") || Same.Equals(key,"game_ui_phone") || Same.Equals(key,"game_ui_text"))
                    if (value!="1" && !Same.Equals(value,"true")) throw new IOException("Enable "+key+" in [vise] before setup.");
                if (Same.Equals(key,"game_tick") && !Same.Equals(value,"frame"))
                    throw new IOException("Use game_tick = frame in [vise].");
            }
            if (!seen) throw new IOException("Missing [vise] section in vise.ini.");
            Plugins=plugins ?? "plugins";
            Profiles=profiles ?? "profiles";
            if (!Same.Equals(Profiles,"profiles")) throw new IOException("Use the standard profiles folder for VISE.");
            if (new[]{"mods","profiles","scripts"}.Contains(Plugins.Split('/')[0],Same))
                throw new IOException("Keep VISE plugins separate from mods, profiles and scripts.");
        }

        internal string Map(string path)
        {
            if (path==Layout.PluginRoot) return Plugins;
            if (path!=null && path.StartsWith(Layout.PluginRoot+"/",StringComparison.Ordinal))
                return Plugins+path.Substring(Layout.PluginRoot.Length);
            return path;
        }

        internal void Match(string saved)
        {
            if (!Same.Equals(saved,Plugins))
                throw new IOException("This record belongs to another plugin folder. Restore the original vise.ini and use its matching installer.");
        }

        internal FileStream Lock(Runner runner)
        {
            // Keep the effective configuration unchanged through journal commit.
            FileStream ini=File.Open(runner.Physical("vise.ini"),FileMode.Open,FileAccess.Read,FileShare.Read);
            try
            {
                runner.Verified("vise.ini",iniHash);
                CheckRuntime(runner);
                var dest=runner.Destination;
                if (!runner.IsFolder(Layout.PluginRoot) || dest.Length>=150 ||
                    Encoding.Default.GetString(Encoding.Default.GetBytes(dest))!=dest)
                    throw new IOException("Check the existing VISE plugin folder. Use a local path shorter than 150 characters.");
                CheckParents(dest);
                string config=Path.Combine(Outer(runner.Root),"lmb.toml");
                if (File.Exists(config))
                {
                    if ((File.GetAttributes(config)&FileAttributes.ReparsePoint)!=0)
                        throw new IOException("Linked lmb.toml is not supported.");
                    using (var input=File.Open(config,FileMode.Open,FileAccess.Read,FileShare.Read))
                    using (var reader=new StreamReader(input,Codec.Utf8,false))
                    {
                        Runner.RejectHardLink(input,"lmb.toml");
                        if (input.Length>256*1024 || Regex.IsMatch(reader.ReadToEnd().TrimStart('\uFEFF'),
                            @"(?im)^\s*clean_launch\s*=\s*true\b"))
                            throw new IOException("Check lmb.toml. Turn off clean_launch to load mods.");
                    }
                }
                if (runner.Exists("xinput1_4_orig.dll")) throw new IOException("Check for a second XInput bridge.");
                runner.VerifyProfile(Profiles+"/1.0.2.1.json");
                foreach (string marker in new[]{"AdultEnterprise.backup/pending.json","AdultEnterprise.Library/pending.json",
                    "AE-WorkIssues-0.5.0/pair.json","AE-WorkIssues-0.5.0/pending.json"})
                    if (runner.Exists(marker)) throw new IOException("Another operation owns the pair. Finish it with the original tool first.");
                return ini;
            }
            catch { ini.Dispose(); throw; }
        }

        internal void CheckCopies(Runner runner,Manifest meta,long metaSize)
        {
            var active=runner.Physical(Plugins);
            string provider=runner.Resolve(Layout.PluginRoot+"/AdultEnterprise.asi");
            long providerLength=File.Exists(provider) ? new FileInfo(provider).Length : -1;
            var dirs=new HashSet<string>(Same){active,runner.Physical("mods"),runner.Physical("plugins")};
            var current=new DirectoryInfo(runner.Root);
            if (Same.Equals(current.Name,"bin") && current.Parent!=null)
            {
                dirs.Add(Path.Combine(current.Parent.FullName,"mods"));
                dirs.Add(Path.Combine(current.Parent.FullName,"plugins"));
            }
            foreach (string dir in dirs)
            {
                if (!Directory.Exists(dir)) continue;
                CheckParents(dir);
                foreach (var file in Directory.EnumerateFiles(dir,"*.asi",SearchOption.TopDirectoryOnly))
                {
                    var name=Path.GetFileName(file);
                    bool known=Same.Equals(name,"WorkIssues.asi") || Same.Equals(name,"AdultEnterprise.asi");
                    if (Same.Equals(active,dir) && known) continue;
                    if (known) throw new IOException("Another location contains "+name+". Back it up and use the previous install method to remove it first. "+dir);
                    if ((File.GetAttributes(file)&FileAttributes.ReparsePoint)!=0)
                        throw new IOException("Cannot verify a linked ASI. "+name);
                    var info=new FileInfo(file);
                    if (info.Length!=providerLength && info.Length!=metaSize) continue;
                    string hash=Codec.HashFile(file);
                    if (hash==meta.files[Layout.Plugin].sha256 || hash==meta.provider_sha256)
                        throw new IOException("A renamed module is already present. Check "+name+" in "+dir+".");
                }
            }
        }
    }
}
