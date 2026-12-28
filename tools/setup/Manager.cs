using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;

namespace WorkIssues.Setup
{
    internal enum ActionName { Status, Check, Install, Update, Repair, Rollback, Remove, Recover, RestoreSettings }

    internal sealed class Inventory
    {
        public string Destination, HostStamp, HostVersion, Family;
        public string Version, Previous, Problem, Backup, SettingsToken, EarlierKit;
        public bool HasHistory, Pending, CanRemove, Running, CanRollBack, Earlier;
        public ActionName Suggested = ActionName.Check;
        public readonly List<string> Notes = new List<string>();
        internal string Title => Pending ? "Recuperação pendente" :
            (Version == null ? "Sem instalação gerenciada" : "Versão instalada  " + Version);
        internal string Summary()
        {
            var info=new List<string> { Title };
            if (Backup!=null) info.Add("Histórico de alterações em " + Backup);
            if (Previous!=null) info.Add("Versão anterior disponível  " + Previous);
            info.AddRange(Notes);
            if (Problem!=null) info.Add(Problem);
            if (Running) info.Add("Feche o jogo e o launcher antes de alterar os arquivos.");
            return String.Join(Environment.NewLine,info);
        }
    }

    internal sealed class Manager
    {
        private readonly Runner runner;
        private readonly Release release;
        internal Manager(Runner instance, Release bundle) { runner=instance; release=bundle; }

        private byte[][] ReadFiles() => Layout.Paths.Select(path=>runner.Read(path,true)).ToArray();

        private void CheckOwnership(byte[][] current,Receipt state)
        {
            if (state!=null)
            {
                runner.Match(state.plugins_dir);
                if (state.schema!=runner.ReceiptSchema) throw Layout.InvalidManifest();
                if (runner.Location!=null) Journal.CheckReceipt(runner,state,current[Layout.State]);
            }
            runner.IsFolder(Layout.ModDir);
            runner.IsFolder(Layout.Locales);
            if (state==null)
            {
                if (current.Any(data=>data!=null))
                    throw new IOException("Há arquivos do Work Issues sem registro deste gerenciador. Preserve a instalação existente e confira o destino dos plugins.");
                return;
            }
            var hash=Codec.Hash(current[Layout.Plugin]);
            if (state.provider_sha256!=release.Meta.provider_sha256 ||
                state.provider_manifest_sha256!=release.Meta.provider_manifest_sha256 ||
                state.sdk_sha256!=release.Meta.sdk_sha256 || state.onlygram_sdk_sha256!=release.Meta.onlygram_sdk_sha256 ||
                state.pair_dance_sdk_sha256!=release.Meta.pair_dance_sdk_sha256 ||
                (runner.Location==null && Layout.Dependencies.Any(name=>state.host[name]!=release.Meta.host[name])))
                throw new IOException("Este registro pertence a outro conjunto do VISE e do Adult Enterprise. Use o instalador original.");
            if (hash!=null && hash!=state.files[Layout.Plugin].sha256)
                throw new IOException("O módulo do Work Issues foi substituído por fora. Confira o arquivo antes de continuar.");
        }
        private void CheckTarget(Receipt state,HostRead host)
        {
            if (state!=null)
            {
                var installed=Layout.VersionOf(state.version);
                if (installed>release.Version)
                    throw new IOException("Já existe uma versão mais recente. Use Voltar no instalador correspondente.");
                if (installed==release.Version &&
                    !state.files.Select(f=>f.sha256).SequenceEqual(release.Meta.files.Select(f=>f.sha256)))
                    throw new IOException("Este pacote tem o mesmo número de versão, mas conteúdo diferente. Preserve a instalação atual.");
            }
            if (host==null) runner.CheckHost(release.Meta.host);
            else host.Unchanged();
            runner.Location?.CheckPackages(runner);
            runner.Location?.CheckCopies(runner,release.Meta,release.Bytes[Layout.Plugin].Length);
            Provider.Check(runner,release.Meta.sdk_sha256,release.Meta.onlygram_sdk_sha256,
                           release.Meta.provider_sha256,release.Meta.provider_manifest_sha256);
        }

        private void VerifyPrevious(Receipt state,out byte[][] previous,out Receipt old)
        {
            if (state==null || state.previous==null) throw new IOException("Não há versão anterior registrada.");
            Checkpoint snapshot;
            previous=Journal.LoadSnapshot(runner,state.Folder+"/changes/"+state.previous,state.previousDigest,out snapshot);
            old=Receipt.Parse(previous[Layout.State]);
            if (old.id!=state.id || Layout.VersionOf(old.version)>=Layout.VersionOf(state.version) ||
                !Complete(previous,old))
                throw new IOException("O ponto de retorno não corresponde a esta instalação.");
            for (int i=Layout.Settings;i<Layout.State;++i)
                runner.Verified(old.DefaultFile(i),old.files[i].sha256);
            Preferences.ValidateBundle(previous);
            CheckOwnership(previous,old);
            if (runner.Location==null) runner.CheckHost(old.host);
            Provider.Check(runner,old.sdk_sha256,old.onlygram_sdk_sha256,
                           old.provider_sha256,old.provider_manifest_sha256);
        }

        private static bool Complete(byte[][] current, Receipt state)
        {
            for (int i=0;i<Layout.State;++i)
                if (current[i]==null || current[i].Length==0 ||
                    (i<Layout.Settings && Codec.Hash(current[i])!=state.files[i].sha256)) return false;
            return true;
        }
        private byte[][] PrepareContents(byte[][] current, Receipt state)
        {
            var next=new byte[Layout.Paths.Length][];
            Array.Copy(release.Bytes,next,Layout.State);
            if (state!=null)
            {
                for (int i=Layout.Settings;i<Layout.State;++i)
                {
                    byte[] baseline=runner.Verified(state.DefaultFile(i),state.files[i].sha256);
                    if (Codec.Hash(current[i])==state.files[i].sha256) continue;
                    next[i]=Preferences.Merge(i,baseline,current[i],release.Bytes[i]);
                }
            }
            Preferences.ValidateBundle(next);
            return next;
        }

        internal Inventory Inspect()
        {
            using (var guard=new Runner.Guard(runner)) return Scan(guard.Host);
        }
        private Inventory Scan(HostRead host)
        {
            var view=new Inventory {Running=runner.IsRunning(), Destination=runner.Destination,
                HostStamp=host?.Stamp, HostVersion=host?.Version, Family=host?.Family};
            view.Notes.Add("Destino do WI  "+runner.Destination);
            if (host!=null)
            {
                view.Notes.Add(host.Family+"  •  VISE "+(host.Version ?? "com versão não informada"));
                view.Notes.Add(HostRead.Advice);
            }
            // The name and version alone cannot distinguish two providers built
            // against the same ABI. Show the expected module even if it is absent.
            view.Notes.Add("Adult Enterprise "+Target.ProviderVersion+" com Onlygram esperado por este pacote, SHA-256 do módulo  "+
                release.Meta.provider_sha256.ToLowerInvariant());
            view.Notes.Add("SHA-256 do manifesto do Adult Enterprise  "+
                release.Meta.provider_manifest_sha256.ToLowerInvariant());
            try
            {
                view.HasHistory=runner.IsFolder(Layout.History);
                if (runner.Exists(Layout.Pending))
                {
                    Pending.Read(runner);
                    view.Pending=true;
                    view.Suggested=ActionName.Recover;
                    return view;
                }
                var current=ReadFiles();
                var earlier=SettingsReturn.Earlier(current[Layout.State]);
                if (earlier!=null)
                {
                    runner.Match(earlier.plugins_dir);
                    view.Earlier=true;
                    view.Version=earlier.version;
                    view.Backup=runner.Resolve(earlier.Folder);
                    view.EarlierKit=earlier.version+(earlier.schema>=9 ? " do VISE "+Layout.PreviousVise :
                        earlier.schema==7 ? " do VISE 0.9.9 (33e57c0)" :
                        earlier.schema==6 ? " do VISE 0.9.8 (dc680b9)" : "");
                    view.Notes.Add("Para verificar ou retirar esta versão, use o gerenciador "+view.EarlierKit+".");
                    try {
                        view.SettingsToken=SettingsReturn.Plan(runner,earlier,current,out _);
                        if (view.SettingsToken!=null) {
                            view.Suggested=ActionName.RestoreSettings;
                            view.Notes.Add("Ajustes da mesma versão arquivados em "+view.SettingsToken+".");
                        }
                    }
                    catch (Exception error) {
                        view.Notes.Add("Sem restauração automática. "+error.Message);
                    }
                    return view;
                }
                var state=current[Layout.State]==null ? null : Receipt.Parse(current[Layout.State]);
                CheckOwnership(current,state);
                if (state!=null)
                {
                    view.CanRemove=true;
                    view.Version=state.version;
                    view.Backup=runner.Resolve(state.Folder);
                    for (int i=0;i<Layout.State;++i)
                    {
                        if (current[i]==null) view.Notes.Add("Ausente  "+runner.Resolve(Layout.Paths[i]));
                        else if (Codec.Hash(current[i])!=state.files[i].sha256)
                            view.Notes.Add("Personalizado  "+runner.Resolve(Layout.Paths[i]));
                    }
                    if (state.previous!=null)
                    {
                        try
                        {
                            byte[][] previous; Receipt old;
                            VerifyPrevious(state,out previous,out old);
                            view.Previous=old.version;
                            view.CanRollBack=true;
                        }
                        catch (Exception e) { view.Notes.Add("Não foi possível validar a versão anterior. "+e.Message); }
                    }
                }
                view.Notes.AddRange(runner.Warnings());
                CheckTarget(state,host);
                view.Notes.Add("Estrutura do VISE e arquivos do Adult Enterprise "+Target.ProviderVersion+" com Onlygram conferidos.");
                view.Notes.Add("Confira o catálogo e os dois gestos em Verificar biblioteca no gerenciador do Adult Enterprise.");
                var next=PrepareContents(current,state);
                if (state==null)
                {
                    view.Suggested=ActionName.Install;
                    try {
                        view.SettingsToken=SettingsImport.Suggest(runner,next);
                        if (view.SettingsToken!=null)
                            view.Notes.Add("Ajustes personalizados disponíveis no backup "+view.SettingsToken+".");
                    }
                    catch (Exception error) {
                        view.Notes.Add("Não foi possível conferir ajustes arquivados. "+error.Message);
                    }
                }
                else if (Layout.VersionOf(state.version)<release.Version)
                {
                    if (!Complete(current,state))
                        throw new IOException("Repare a versão instalada com o instalador correspondente antes de atualizar.");
                    view.Suggested=ActionName.Update;
                }
                else if (!Complete(current,state) ||
                         !current.Take(Layout.State).Select(Codec.Hash).SequenceEqual(next.Take(Layout.State).Select(Codec.Hash)))
                    view.Suggested=ActionName.Repair;
            }
            catch (Exception error) { view.Problem=error.Message; }
            return view;
        }

        internal string Execute(ActionName action,string preferences=null,Inventory confirmed=null)
        {
            if (!Enum.IsDefined(typeof(ActionName),action))
                throw new InvalidDataException("Ação do gerenciador desconhecida.");
            using (var guard=new Runner.Guard(runner))
            {
                var host=guard.Host;
                if (confirmed!=null && (!String.Equals(confirmed.Destination,runner.Destination,StringComparison.OrdinalIgnoreCase)
                    || host==null || confirmed.HostStamp!=host.Stamp))
                    throw new IOException("O destino, o runtime ou o VISE mudou. Confira a pasta e confirme de novo.");
                if (preferences!=null && action!=ActionName.Install && action!=ActionName.RestoreSettings)
                    throw new IOException("Use --settings-from com Install ou RestoreSettings.");
                if (action==ActionName.Check || action==ActionName.Status)
                {
                    var view=Scan(host);
                    if (action==ActionName.Check && (view.Problem!=null || view.Earlier || view.Pending || view.Suggested==ActionName.Repair))
                        throw new IOException(view.Summary());
                    return view.Summary();
                }
                if (action==ActionName.Recover)
                {
                    if (!runner.Exists(Layout.Pending)) return "Não há recuperação pendente.";
                    return "Situação anterior recuperada e conferida. Histórico em " + Journal.Recover(runner);
                }
                if (runner.Exists(Layout.Pending))
                    throw new IOException("Conclua a operação pendente usando Recuperar.");
                runner.RequireStopped();
                // RestoreSettings validates the earlier host and both original modules in Plan.
                if (runner.Location!=null && (action==ActionName.Remove || action==ActionName.Rollback))
                {
                    host.Unchanged();
                    runner.Location.CheckCopies(runner,release.Meta,release.Bytes[Layout.Plugin].Length);
                }
                byte[][] current=ReadFiles();
                if (action==ActionName.RestoreSettings) return SettingsReturn.Restore(runner,preferences,current);
                Receipt state=current[Layout.State]==null ? null : Receipt.Parse(current[Layout.State]);
                if (state==null && action==ActionName.Remove) return "Sem instalação gerenciada para remover.";
                if (state==null && action!=ActionName.Install)
                    throw new IOException("Work Issues ainda não está instalado nesta pasta.");
                CheckOwnership(current,state);
                if (preferences!=null && state!=null) throw new IOException("A instalação já possui seus próprios ajustes.");
                if (action==ActionName.Remove)
                {
                    var removal=new Journal(runner,state.id,"Remove",current);
                    var next=new byte[Layout.Paths.Length][];
                    removal.Commit(next);
                    return "Work Issues removido. Configurações arquivadas em " +
                        runner.Resolve(removal.Folder + "/before");
                }
                if (action==ActionName.Rollback)
                {
                    byte[][] previous;
                    Receipt old;
                    VerifyPrevious(state,out previous,out old);
                    var rollback=new Journal(runner,state.id,"Rollback",current);
                    rollback.Commit(previous);
                    return "Versão " + old.version + " restaurada com os ajustes da época. Cópia da versão substituída em " +
                        runner.Resolve(rollback.Folder + "/before");
                }
                return Deploy(action,state,current,preferences,host);
            }
        }
        private string Deploy(ActionName requested, Receipt state, byte[][] current,string preferences,HostRead host)
        {
            CheckTarget(state,host);
            bool updating=state!=null && Layout.VersionOf(state.version)<release.Version;
            if (requested==ActionName.Repair && updating)
                throw new IOException("Use Atualizar para aplicar uma versão diferente.");
            if (updating && !Complete(current,state))
                throw new IOException("Repare a instalação atual antes de atualizar. É necessário um backup que possa ser restaurado.");
            byte[][] next=PrepareContents(current,state);
            if (preferences!=null) SettingsImport.Apply(runner,preferences,next);
            if (state!=null && !updating &&
                next.Take(Layout.State).Select(Codec.Hash).SequenceEqual(current.Take(Layout.State).Select(Codec.Hash)))
                return "Work Issues " + state.version + " já está instalado. Seus ajustes foram mantidos.";
            string id=state?.id ?? Layout.Id();
            string operation=state==null?"Install":updating?"Update":"Repair";
            var journal=new Journal(runner,id,operation,current);
            var receipt=new Receipt {
                plugins_dir=runner.Location?.Plugins,
                schema=runner.ReceiptSchema, id=id, version=release.Meta.version, installed=state?.installed ?? Layout.Time(),
                updated=Layout.Time(), sdk_sha256=release.Meta.sdk_sha256, onlygram_sdk_sha256=release.Meta.onlygram_sdk_sha256,
                pair_dance_sdk_sha256=release.Meta.pair_dance_sdk_sha256,provider_sha256=release.Meta.provider_sha256,
                provider_manifest_sha256=release.Meta.provider_manifest_sha256,
                files=runner.Location!=null ? release.Meta.files : release.Meta.files.Select(f=>
                    new Entry {path=Layout.Legacy(f.path),sha256=f.sha256}).ToArray(),
                hadWorkFolder=state?.hadWorkFolder ?? runner.IsFolder(Layout.ModDir),
                hadLocales=state?.hadLocales ?? runner.IsFolder(Layout.Locales),
                host=host?.Hashes ?? release.Meta.host, previous=updating ? journal.Step : state?.previous,
                previousDigest=updating ? journal.Digest : state?.previousDigest
            };
            next[Layout.State]=Codec.Json(receipt);
            // Defaults are immutable and keyed by digest. A user-edited setting
            // must never become the baseline for future upgrades.
            for (int i=Layout.Settings;i<Layout.State;++i)
            {
                string template=receipt.DefaultFile(i);
                if (!runner.Exists(template)) runner.Create(template,release.Bytes[i]);
                runner.Verified(template,receipt.files[i].sha256);
            }
            journal.Commit(next);
            string result=state==null?"instalado":updating?"atualizado":"reparado";
            return "Work Issues " + receipt.version + " " + result + " e conferido. Histórico de alterações em " +
                runner.Resolve(receipt.Folder);
        }
    }
}
