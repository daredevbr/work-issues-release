using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace WorkIssues.Setup
{
    public sealed class VisePackage
    {
        // A script-only package may omit plugins. Keep JSON value types so
        // the serializer cannot silently convert a number into a filename.
        public object plugins { get; set; } = Array.Empty<object>();
    }

    // VISE resolves both paths below the directory that contains its core.
    // Paths inside the package are logical names, never instructions to write
    // to an absolute location or to the path in an old receipt.
    internal sealed class LarpLayout
    {
        internal static string ProfileHash(string version)
        {
            if (version==Layout.Vise) return "4F13109F83F8010214A173D26952297BA84E72FDE2EA01D2E1ECB859873F2BE4";
            if (version==Layout.PreviousVise) return "4716AFF968E8541F5920D983673C901961A6A1DB96353110E928FF70D6BDFA22";
            throw Layout.InvalidManifest();
        }
        internal readonly string Plugins, Profiles;
        private readonly string packages;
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
            const string choose="Escolha a pasta do VODKA ou a pasta do LARP (raiz ou bin).";
            if (String.IsNullOrWhiteSpace(path)) throw new IOException(choose);
            var selected=Path.GetFullPath(path).TrimEnd('\\');
            if (selected.StartsWith(@"\\",StringComparison.Ordinal) || selected.Length<=3 || !Directory.Exists(selected))
                throw new DirectoryNotFoundException(choose);
            string parent=Outer(selected);
            if (parent==null || parent.Length<=3 || new DriveInfo(Path.GetPathRoot(parent)).DriveType!=DriveType.Fixed)
                throw new IOException("Escolha uma unidade local fixa.");
            string bin=Path.Combine(parent,"bin");
            bool flat=Runners(parent).Length>0, nested=Runners(bin).Length>0;
            bool vodka=File.Exists(Path.Combine(parent,"vodka.exe"));
            if (File.Exists(Path.Combine(bin,"vodka.exe")) || (vodka && (flat || nested)))
                throw new IOException("Use uma pasta separada para cada runtime. O vodka.exe deve ficar na raiz, sem LARP na raiz ou em bin.");
            if (flat && nested) throw new IOException("Há dois runtimes do LARP. Escolha apenas um.");
            if (nested) return bin;
            if ((flat || vodka) && Same.Equals(parent,selected)) return parent;
            throw new IOException("Não encontrei um executável compatível. "+choose);
        }

        internal static string[] RuntimeFiles(Runner runner)
        {
            // Re-evaluate both levels even if the original selection was bin.
            if (!Same.Equals(Select(runner.Root),runner.Root))
                throw new IOException("O runtime mudou. Confira a pasta novamente.");
            if (runner.Exists("vodka.exe")) return new[]{"vodka.exe"};
            return Runners(runner.Root).OrderBy(s=>s,Same).ToArray();
        }

        internal static void CheckRuntime(Runner runner)
        {
            string[] found=RuntimeFiles(runner);
            if (found.Length==0) throw new IOException("Falta o executável do LARP ou VODKA.");
            foreach (string name in found)
            {
                using (var stream=File.Open(runner.Physical(name),FileMode.Open,FileAccess.Read,FileShare.Read))
                using (var reader=new BinaryReader(stream))
                {
                    Runner.RejectHardLink(stream,name);
                    const string message="É necessário um runtime para Windows x64.";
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
                throw new IOException("Selecione o nome completo da pasta, sem abreviações ou apelidos.");
            for (var dir=new DirectoryInfo(root);dir!=null;dir=dir.Parent)
                if ((dir.Attributes & FileAttributes.ReparsePoint)!=0)
                    throw new IOException("Selecione uma pasta sem links ou pontos de redirecionamento.");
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
                throw new IOException("Caminho inseguro ou ambíguo. Confira plugins_dir, scripts_dir e profiles_dir em [vise] no vise.ini.");
            return String.Join("/",parts);
        }

        internal LarpLayout(byte[] ini)
        {
            if (ini.Length>256*1024 || Array.IndexOf(ini,(byte)0)>=0)
                throw new InvalidDataException("Confira o tamanho e a codificação UTF-8 de vise.ini.");
            iniHash=Codec.Hash(ini);
            string text=Codec.Utf8.GetString(ini);
            if (text.Length!=0 && text[0]=='\uFEFF') text=text.Substring(1);
            bool vise=false,seen=false;
            var keys=new HashSet<string>(Same);
            string plugins=null,profiles=null,scripts="scripts";
            foreach (string raw in text.Split('\n'))
            {
                int comment=raw.IndexOfAny(new[]{'#',';'});
                string line=(comment<0 ? raw : raw.Substring(0,comment)).Trim(White);
                if (line.Length==0) continue;
                if (line[0]=='[')
                {
                    if (!line.EndsWith("]",StringComparison.Ordinal))
                        throw new IOException("Seção inválida em vise.ini.");
                    var section=line.Substring(1,line.Length-2).Trim(White);
                    vise=Same.Equals(section,"vise");
                    if (!vise && !Same.Equals(section,"luau") && !Same.Equals(section,"dev_bridge") && line!="[tracer]")
                        throw new IOException("Seção desconhecida em vise.ini. Confira a configuração do VISE.");
                    if (vise && seen) throw new IOException("Seção [vise] duplicada.");
                    seen|=vise;
                    continue;
                }
                if (!vise) continue;
                int eq=line.IndexOf('=');
                if (eq<1) throw new IOException("Chave inválida em [vise].");
                var key=line.Substring(0,eq).Trim(White);
                var value=line.Substring(eq+1).Trim(White);
                if (key.Length==0 || !keys.Add(key)) throw new IOException("Chave vazia ou duplicada em [vise].");
                if (Same.Equals(key,"plugins_dir")) plugins=Safe(value);
                if (Same.Equals(key,"profiles_dir")) profiles=Safe(value);
                if (Same.Equals(key,"scripts_dir")) scripts=Safe(value.TrimEnd('/','\\'));
                if (Same.Equals(key,"enable_save_blob") || Same.Equals(key,"game_ui_phone") || Same.Equals(key,"game_ui_text"))
                    if (value!="1" && !Same.Equals(value,"true")) throw new IOException("Ative "+key+" em [vise] antes de instalar.");
                if (Same.Equals(key,"game_tick") && !Same.Equals(value,"frame"))
                    throw new IOException("Use game_tick = frame em [vise].");
            }
            if (!seen) throw new IOException("Falta a seção [vise] em vise.ini.");
            Plugins=plugins ?? "plugins";
            Profiles=profiles ?? "profiles";
            packages=scripts.Substring(0,scripts.LastIndexOf('/')+1)+"packages";
            if (!Same.Equals(Profiles,"profiles")) throw new IOException("Use a pasta profiles padrão do VISE.");
            if (new[]{"mods","profiles","scripts"}.Contains(Plugins.Split('/')[0],Same) ||
                Same.Equals(Plugins,packages) || Plugins.StartsWith(packages+"/",StringComparison.OrdinalIgnoreCase))
                throw new IOException("Separe os plugins do VISE de mods, profiles, scripts e packages.");
        }

        // VISE 1.1.0 excludes a flat plugin by filename when a package
        // declares it. Only inspect the direct manifests. Never resolve a
        // path supplied in a manifest or descend into its content.
        internal void CheckPackages(Runner runner)
        {
            var root=runner.Physical(packages);
            try { File.GetAttributes(root); }
            catch (FileNotFoundException) { return; }
            catch (DirectoryNotFoundException) { return; }
            foreach (string dir in Directory.EnumerateDirectories(root))
            {
                string id=Path.GetFileName(dir);
                if (id==".disabled") continue;
                string file=packages+"/"+id+"/vise.mod.json";
                VisePackage package;
                try
                {
                    using (var stream=File.Open(runner.Physical(file),FileMode.Open,FileAccess.Read,FileShare.Read))
                    {
                        Runner.RejectHardLink(stream,file);
                        if (stream.Length>65536) throw Layout.InvalidManifest();
                        using (var data=new MemoryStream())
                        {
                            stream.CopyTo(data);
                            package=Codec.Read<VisePackage>(data.ToArray(),file);
                        }
                    }
                }
                catch (FileNotFoundException) { continue; }
                catch (Exception e) when (e is IOException || e is InvalidDataException || e is UnauthorizedAccessException)
                {
                    throw new IOException("Confira "+file+" antes de instalar. Não foi possível verificar o pacote do VISE.",e);
                }
                if (!(package.plugins is object[] plugins))
                    throw new IOException("Confira a lista plugins em "+file+".");
                foreach (object declared in plugins)
                {
                    string entry=declared as string;
                    if (String.IsNullOrWhiteSpace(entry)) throw new IOException("Confira plugins em "+file+".");
                    string name=entry.Replace('\\','/').Split('/').Last();
                    if (Same.Equals(name,"WorkIssues.asi") || Same.Equals(name,"AdultEnterprise.asi"))
                        throw new IOException("O pacote "+id+" declara "+name+". Desative o pacote conflitante no VISE antes de instalar.");
                }
            }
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
                throw new IOException("Este registro pertence a outra pasta de plugins. Restaure o vise.ini original e use o instalador correspondente.");
        }

        internal FileStream Lock(Runner runner)
        {
            // Keep the effective configuration unchanged through journal commit.
            FileStream ini=File.Open(runner.Physical("vise.ini"),FileMode.Open,FileAccess.Read,FileShare.Read);
            try
            {
                runner.Verified("vise.ini",iniHash);
                var dest=runner.Destination;
                if (!runner.IsFolder(Layout.PluginRoot) || dest.Length>=150 ||
                    Encoding.Default.GetString(Encoding.Default.GetBytes(dest))!=dest)
                    throw new IOException("Confira a pasta de plugins do VISE. Ela precisa existir e ter um caminho local com menos de 150 caracteres.");
                CheckParents(dest);
                string config=Path.Combine(Outer(runner.Root),"lmb.toml");
                if (!runner.Exists("vodka.exe") && File.Exists(config))
                {
                    if ((File.GetAttributes(config)&FileAttributes.ReparsePoint)!=0)
                        throw new IOException("O arquivo lmb.toml contém um link.");
                    using (var input=File.Open(config,FileMode.Open,FileAccess.Read,FileShare.Read))
                    using (var reader=new StreamReader(input,Codec.Utf8,false))
                    {
                        Runner.RejectHardLink(input,"lmb.toml");
                        if (input.Length>256*1024 || Regex.IsMatch(reader.ReadToEnd().TrimStart('\uFEFF'),
                            @"(?im)^\s*clean_launch\s*=\s*true\b"))
                            throw new IOException("Confira o lmb.toml. Desative clean_launch para carregar os mods.");
                    }
                }
                if (runner.Exists("xinput1_4_orig.dll")) throw new IOException("Verifique se há uma segunda ponte XInput.");
                // Only a validated, reinstalled pair can use the former profile.
                // A backup or an edited descriptor alone cannot select it.
                var prior=SettingsReturn.Earlier(runner.Read(Layout.Paths[Layout.State],true));
                if (prior!=null)
                {
                    Match(prior.plugins_dir);
                    runner.CheckHost(prior.host,Layout.PreviousVise);
                    runner.VerifyProfile(Profiles+"/1.0.2.1.json",Layout.PreviousVise);
                }
                foreach (string marker in new[]{"AdultEnterprise.backup/pending.json","AdultEnterprise.Library/pending.json",
                    "AE-WorkIssues-0.5.0/pair.json","AE-WorkIssues-0.5.0/pending.json"})
                    if (runner.Exists(marker)) throw new IOException("Há uma operação pendente no par. Conclua a operação com a ferramenta original.");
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
                    if (known) throw new IOException("Já existe "+name+" em outra pasta. Faça uma cópia de segurança e retire a versão anterior pelo método original. "+dir);
                    if ((File.GetAttributes(file)&FileAttributes.ReparsePoint)!=0)
                        throw new IOException("Não foi possível conferir um ASI vinculado. "+name);
                    var info=new FileInfo(file);
                    if (info.Length!=providerLength && info.Length!=metaSize) continue;
                    string hash=Codec.HashFile(file);
                    if (hash==meta.files[Layout.Plugin].sha256 || hash==meta.provider_sha256)
                        throw new IOException("Já existe um módulo renomeado. Confira "+name+" em "+dir+".");
                }
            }
        }
    }
}
