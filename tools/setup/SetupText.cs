using System;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;

namespace WorkIssues.Setup
{
    // The manager and its CLI have a stable Portuguese text contract. Translate only
    // complete messages at the presentation boundary. Never translate user data,
    // rewrite a path, rescan a runner or execute a transaction to change language.
    internal static class SetupText
    {
        internal static bool ForSystem(CultureInfo culture) =>
            String.Equals(culture.TwoLetterISOLanguageName, "pt", StringComparison.OrdinalIgnoreCase);

        private enum Kind { Plain, Label, Preference, Kit, Nested }

        private sealed class Line
        {
            internal readonly string Original, Translation;
            readonly Kind kind;
            readonly string[] parts;

            internal Line(string original, string translation, Kind mode=Kind.Plain)
            {
                Original=original;
                Translation=translation;
                kind=mode;
                parts=original.Split(new[]{"{0}", "{1}", "{2}"},StringSplitOptions.None);
            }

            internal string Render(string line, int depth)
            {
                if (parts.Length==1)
                    return line==Original ? Translation : null;
                var end=parts[parts.Length-1];
                if (line.Length<parts[0].Length+end.Length ||
                    !line.StartsWith(parts[0],StringComparison.Ordinal) ||
                    !line.EndsWith(end,StringComparison.Ordinal)) return null;

                int at=parts[0].Length, stop=line.Length-end.Length;
                var args=new string[parts.Length-1];
                for(int i=0;i<args.Length;++i)
                {
                    int next=i==args.Length-1 ? stop :
                        line.IndexOf(parts[i+1],at,stop-at,StringComparison.Ordinal);
                    if (next<at) return null;
                    args[i]=line.Substring(at,next-at);
                    at=next+parts[i+1].Length;
                }
                switch (kind)
                {
                    case Kind.Label:
                        args[0]=Label(args[0]);
                        break;
                    case Kind.Preference:
                        args[1]=From(reasons,args[1],depth+1) ?? "Invalid setting or text";
                        break;
                    case Kind.Kit:
                        args[0]=Kit(args[0],false);
                        break;
                    case Kind.Nested:
                        for (int i=0;i<args.Length;++i)
                            args[i]=From(rows,args[i],depth+1) ?? Generic(false);
                        break;
                }
                return String.Format(CultureInfo.InvariantCulture,Translation,args);
            }
        }

        private static string Label(string value)
        {
            switch(value)
            {
                case "manifesto interno": return "the internal manifest";
                case "referência da 0.6.0 anterior": return "the earlier 0.6.0 reference";
                case "referência pública do LARP": return "the public LARP reference";
                case "edição anterior do LARP": return "the earlier LARP edition";
                default: return value;
            }
        }
        internal static string Kit(string value,bool pt) =>
            pt || value==null ? value : value.Replace(" do VISE "," for VISE ");

        private static readonly Line[] reasons={
            new Line("tamanho inesperado","Unexpected file size"),
            new Line("use a codificação UTF-8","Use UTF-8 encoding"),
            new Line("linha {0} ({1})","Line {0} ({1})"),
            new Line("linha {0}","Line {0}"),
            new Line("valores aceitos para {0} = {1}","Allowed values for {0} = {1}"),
            new Line("chave desconhecida {0}","Unknown key {0}"),
            new Line("confira o campo {cash} em {0}","Check the {{cash}} field in {0}"),
            new Line("{0} deve estar entre {1} e {2}","{0} must be between {1} and {2}")
        };

        private static readonly Line[] rows={
            new Line("Instale o Adult Enterprise e confira a biblioteca.",
                "Install Adult Enterprise and check the library."),
            // Arguments, integrity and export
            new Line("Falta um argumento.",
                "A command-line argument is missing."),
            new Line("Argumento inválido ou repetido. Use --action Status, Check, Install, Update, Repair, Rollback, Remove, Recover ou RestoreSettings. Use --runner para indicar a raiz do VODKA ou a pasta do LARP (raiz ou bin).",
                "Invalid or repeated argument. Use --action Status, Check, Install, Update, Repair, Rollback, Remove, Recover or RestoreSettings. Use --runner to select the VODKA root or the LARP folder (root or bin)."),
            new Line("Use --settings-from com --action Install ou RestoreSettings.",
                "Use --settings-from with --action Install or RestoreSettings."),
            new Line("Informe --runner com a pasta do LARP ou VODKA antes de alterar arquivos.",
                "Specify the LARP or VODKA folder with --runner before changing files."),
            new Line("Use --lang en ou --lang pt-BR uma única vez.",
                "Use --lang en or --lang pt-BR only once."),
            new Line("O número da versão é inválido.",
                "Invalid version number."),
            new Line("O manifesto de arquivos está incompleto ou incompatível.",
                "The file manifest is incomplete or incompatible."),
            new Line("Não foi possível ler {0}. Confira o arquivo JSON.",
                "Could not read {0}. Check the JSON file.", Kind.Label),
            new Line("Arquivo ausente, vazio ou grande demais. Confira {0}.",
                "The file is missing, empty or too large. Check {0}.", Kind.Label),
            new Line("Recurso ausente no instalador. {0}",
                "Missing installer resource. {0}"),
            new Line("Há uma versão anterior do Work Issues nesta pasta. Use o gerenciador daquela versão para retirá-la antes da migração.",
                "An older version of Work Issues is in this folder. Remove it with its own installer before upgrading."),
            new Line("O registro da instalação é inválido. Preserve a pasta de backup.",
                "The installation record is invalid. Keep the backup folder."),
            new Line("Versão interna divergente.",
                "The installer contains a mismatched version."),
            new Line("O código-fonte desta versão não confere. Baixe novamente o instalador completo.",
                "The source code failed verification. Download the complete installer again."),
            new Line("Escolha um novo arquivo com a extensão .zip.",
                "Choose a new file with the .zip extension."),
            new Line("Já existe um arquivo com esse nome. Escolha outro local ou nome para preservar a cópia existente.",
                "A file with this name already exists. Choose another folder or name to preserve the existing copy."),
            new Line("A cópia do código-fonte não passou na conferência.",
                "The exported source archive failed verification."),
            new Line("Conteúdo danificado no instalador. Obtenha uma cópia íntegra da versão.",
                "The installer contains damaged files. Get a fresh copy of this version."),
            // Bundle and runner
            new Line("Recomendamos VISE 1.1.0 ou mais recente. Outras versões podem não funcionar.",
                "We recommend VISE 1.1.0 or later. Other versions may not work."),
            new Line("Arquivo obrigatório vazio. {0}",
                "Required file is empty. {0}"),
            new Line("Confira {0}. É necessária a DLL do VISE para Windows x64.",
                "Check {0}. The Windows x64 VISE DLL is required."),
            new Line("O runtime ou o VISE mudou. Confira a pasta novamente.",
                "The runner or VISE has changed. Check the folder again."),
            new Line("Pasta legada inválida.",
                "Invalid legacy folder."),
            new Line("Não foi possível confirmar a pasta selecionada. {0}",
                "Could not verify the selected folder. {0}"),
            new Line("A pasta de destino contém um link ou ponto de redirecionamento. {0}",
                "The destination contains a link or a reparse point. {0}"),
            new Line("Não foi possível confirmar que o arquivo tem um só caminho. {0}",
                "Could not verify that the file has only one path. {0}"),
            new Line("Caminho inválido.",
                "Invalid path."),
            new Line("Componente de caminho inválido.",
                "Invalid path component."),
            new Line("Destino fora do runtime.",
                "The destination is outside the runner folder."),
            new Line("Perfil 1.0.2.1 inválido.",
                "Invalid profile for 1.0.2.1."),
            new Line("O perfil 1.0.2.1 difere do pacote do VISE {0}.",
                "The 1.0.2.1 profile does not match the VISE {0} bundle."),
            new Line("Existe uma pasta no lugar de um arquivo. {0}",
                "Found a folder where a file was expected. {0}"),
            new Line("Existe um arquivo no lugar de uma pasta. {0}",
                "Found a file where a folder was expected. {0}"),
            new Line("Arquivo ausente. {0}",
                "Missing file. {0}"),
            new Line("O arquivo é maior que o esperado. Confira {0}.",
                "The file is larger than expected. Check {0}."),
            new Line("O arquivo diverge do backup registrado. Preserve {0}.",
                "The file differs from its recorded backup. Keep {0}."),
            new Line("Arquivo obrigatório ausente ou vazio. {0}",
                "A required file is missing or empty. {0}"),
            new Line("O arquivo mudou durante a operação. Confira {0}.",
                "The file changed during the operation. Check {0}."),
            new Line("Falha ao conferir {0}.",
                "Could not verify {0}."),
            new Line("O vise-bundle.json não corresponde ao VISE {0} deste conjunto. Mantenha os quatro arquivos do mesmo pacote.",
                "The vise-bundle.json file does not match VISE {0}. Keep all four files from the same bundle."),
            new Line("É necessário o VISE {0} x64 com o ViceHook {1} do pacote para Scarlett 1.0.2.1.",
                "Use VISE {0} x64 with its bundled ViceHook {1} for Scarlett 1.0.2.1."),
            new Line("A versão de {0} não corresponde ao VISE da instalação anterior. Nenhum módulo será trocado.",
                "The version of {0} does not match the previous VISE installation. No modules will be replaced."),
            new Line("LARP_MODS_DIR está definido. Confira se o runner usa também outra pasta de mods.",
                "LARP_MODS_DIR is set. Check whether the runner also uses another mods folder."),
            new Line("O VISF tem intimacy.enabled=1. Se houver dois turnos no clube, confira essa opção. Ela será mantida.",
                "VISF has intimacy.enabled=1. If the club offers two shifts, check this setting. Setup will leave it unchanged."),
            new Line("Feche o jogo e o launcher, depois tente novamente.",
                "Close the game and launcher, then try again."),
            new Line("Outra operação do Work Issues está em andamento. Aguarde e tente novamente.",
                "Another Work Issues operation is in progress. Wait for it to finish and try again."),
            // Selecting the effective VISE location
            new Line("Escolha a pasta do VODKA ou a pasta do LARP (raiz ou bin).",
                "Choose the VODKA folder or the LARP folder (root or bin)."),
            new Line("Escolha uma unidade local fixa.",
                "Choose a fixed local drive."),
            new Line("Use uma pasta separada para cada runtime. O vodka.exe deve ficar na raiz, sem LARP na raiz ou em bin.",
                "Use a separate folder for each runner. Keep vodka.exe in the root with no LARP in the root or bin."),
            new Line("Há dois runtimes do LARP. Escolha apenas um.",
                "Two LARP runners were found. Choose a folder with just one."),
            new Line("Não encontrei um executável compatível. Escolha a pasta do VODKA ou a pasta do LARP (raiz ou bin).",
                "No compatible executable found. Choose the VODKA folder or the LARP folder (root or bin)."),
            new Line("O runtime mudou. Confira a pasta novamente.",
                "The runner has changed. Check the folder again."),
            new Line("Falta o executável do LARP ou VODKA.",
                "The LARP or VODKA executable is missing."),
            new Line("É necessário um runtime para Windows x64.",
                "A Windows x64 runner is required."),
            new Line("Selecione o nome completo da pasta, sem abreviações ou apelidos.",
                "Use the full folder name without short names or aliases."),
            new Line("Selecione uma pasta sem links ou pontos de redirecionamento.",
                "Choose a folder without links or reparse points."),
            new Line("Caminho inseguro ou ambíguo. Confira plugins_dir, scripts_dir e profiles_dir em [vise] no vise.ini.",
                "Unsafe or ambiguous path. Check plugins_dir, scripts_dir and profiles_dir under [vise] in vise.ini."),
            new Line("Confira o tamanho e a codificação UTF-8 de vise.ini.",
                "Check the size and UTF-8 encoding of vise.ini."),
            new Line("Seção inválida em vise.ini.",
                "Invalid section in vise.ini."),
            new Line("Seção desconhecida em vise.ini. Confira a configuração do VISE.",
                "Unknown section in vise.ini. Check your VISE settings."),
            new Line("Seção [vise] duplicada.",
                "Duplicate [vise] section."),
            new Line("Chave inválida em [vise].",
                "Invalid key in [vise]."),
            new Line("Chave vazia ou duplicada em [vise].",
                "Empty or duplicate key in [vise]."),
            new Line("Ative {0} em [vise] antes de instalar.",
                "Enable {0} under [vise] before installing."),
            new Line("Use game_tick = frame em [vise].",
                "Use game_tick = frame under [vise]."),
            new Line("Falta a seção [vise] em vise.ini.",
                "The [vise] section is missing from vise.ini."),
            new Line("Use a pasta profiles padrão do VISE.",
                "Use the default VISE profiles folder."),
            new Line("Separe os plugins do VISE de mods, profiles, scripts e packages.",
                "Keep VISE plugins separate from mods, profiles, scripts and packages."),
            new Line("Confira {0} antes de instalar. Não foi possível verificar o pacote do VISE.",
                "Check {0} before installing. Setup could not verify the VISE package."),
            new Line("Confira a lista plugins em {0}.",
                "Check the plugins list in {0}."),
            new Line("Confira plugins em {0}.",
                "Check plugins in {0}."),
            new Line("O pacote {0} declara {1}. Desative o pacote conflitante no VISE antes de instalar.",
                "The package {0} declares {1}. Disable the conflicting VISE package before installing."),
            new Line("Este registro pertence a outra pasta de plugins. Restaure o vise.ini original e use o instalador correspondente.",
                "This record belongs to another plugin folder. Restore the original vise.ini and use the matching installer."),
            new Line("Confira a pasta de plugins do VISE. Ela precisa existir e ter um caminho local com menos de 150 caracteres.",
                "Check the VISE plugin folder. It must exist and use a local path shorter than 150 characters."),
            new Line("O arquivo lmb.toml contém um link.",
                "The lmb.toml file is a link."),
            new Line("Confira o lmb.toml. Desative clean_launch para carregar os mods.",
                "Check lmb.toml. Disable clean_launch to load mods."),
            new Line("Verifique se há uma segunda ponte XInput.",
                "Check for a second XInput bridge."),
            new Line("Há uma operação pendente no par. Conclua a operação com a ferramenta original.",
                "One of the two mods has a pending operation. Finish it with the original tool."),
            new Line("Já existe {0} em outra pasta. Faça uma cópia de segurança e retire a versão anterior pelo método original. {1}",
                "Another folder contains {0}. Make a backup and remove the previous version using its original method. {1}"),
            new Line("Não foi possível conferir um ASI vinculado. {0}",
                "Could not verify a linked ASI. {0}"),
            new Line("Já existe um módulo renomeado. Confira {0} em {1}.",
                "A renamed module already exists. Check {0} in {1}."),
            // AE and its manifest
            new Line("Instale o Adult Enterprise {0} com Onlygram na mesma pasta de plugins.",
                "Install Adult Enterprise {0} with Onlygram in the same plugin folder."),
            new Line("O manifesto do Adult Enterprise difere da revisão exigida. Confira os dois arquivos do mesmo pacote em Detalhes.",
                "The Adult Enterprise manifest does not match this release. Check both files against the same bundle in Details."),
            new Line("A edição do Adult Enterprise difere da validada para este pacote. Consulte Detalhes para conferir o módulo esperado.",
                "The Adult Enterprise edition does not match this release. See Details for the required module."),
            new Line("A lista de módulos incompatíveis está ausente ou inválida no manifesto do AE.",
                "The list of incompatible modules in the AE manifest is missing or invalid."),
            new Line("Outro provedor está presente na pasta de plugins. Use o gerenciador correspondente para resolver o conflito com {0}.",
                "Another provider is in the plugin folder. Use its own manager to resolve the conflict with {0}."),
            new Line("Há uma segunda cópia do Adult Enterprise na pasta de plugins. Confira {0}.",
                "There is a second copy of Adult Enterprise in the plugin folder. Check {0}."),
            new Line("Faltam definições de cena ou arquivos de animação. Instale o Adult Enterprise {0} com Onlygram na mesma pasta de plugins.",
                "Scene definitions or animation files are missing. Install Adult Enterprise {0} with Onlygram in the same plugin folder."),
            // Recovery journal and settings
            new Line("Lista de arquivos de recuperação corrompida.",
                "The recovery file list is damaged."),
            new Line("Use o gerenciador da versão anterior para concluir a recuperação pendente.",
                "Use the previous version's installer to finish the pending recovery."),
            new Line("Registro de operação pendente inválido. Preserve os backups.",
                "The pending operation record is invalid. Keep the backups."),
            new Line("O registro da instalação diverge do histórico. Preserve a pasta WorkIssues.backup.",
                "The installation record does not match the history. Keep the WorkIssues.backup folder."),
            new Line("Formato do backup incompatível.",
                "Incompatible backup format."),
            new Line("Conclua a recuperação pendente.",
                "Finish the pending recovery."),
            new Line("Conteúdo divergente ao conferir {0}.",
                "The contents of {0} failed verification."),
            new Line("Há outra operação pendente.",
                "Another operation is pending."),
            new Line("Operação interrompida. {0} Feche o jogo, preserve os backups e use Recuperar. {1}",
                "Operation interrupted. {0} Close the game, keep the backups and select Recover. {1}", Kind.Nested),
            new Line("A operação falhou e a situação anterior foi restaurada. {0}",
                "The operation failed. The previous state was restored. {0}", Kind.Nested),
            new Line("O backup pertence a outra instalação.",
                "The backup belongs to another installation."),
            new Line("O backup inicial não corresponde a uma instalação limpa.",
                "The original backup does not match a clean installation."),
            new Line("O arquivo foi alterado fora do instalador. Preserve {0}.",
                "The file was changed outside this installer. Keep {0}."),
            new Line("Revise {0} antes de continuar. {1}.",
                "Check {0} before continuing. {1}.", Kind.Preference),
            new Line("Os idiomas têm chaves ou campos de pagamento diferentes.",
                "The language files have different keys or payment fields."),
            new Line("Use o identificador da instalação e o da remoção separados por uma barra.",
                "Enter the installation ID and removal ID separated by a forward slash."),
            new Line("O histórico mudou. Confira os ajustes da última remoção antes de instalar.",
                "The history changed. Check the settings from the last removal before installing."),
            new Line("O registro não corresponde ao kit {0}.",
                "The record does not match release {0}."),
            new Line("O registro não corresponde ao par {0} do VISE {1}.",
                "The record does not match the {0} pair for VISE {1}."),
            new Line("Há arquivos ausentes ou modificados. Seus arquivos atuais foram preservados.",
                "Some files are missing or modified. Your current files were preserved."),
            new Line("O backup usa outra edição do Adult Enterprise. Os ajustes atuais foram preservados.",
                "The backup uses another edition of Adult Enterprise. Your current settings were preserved."),
            new Line("O backup é de outra compilação. Seus arquivos atuais foram preservados.",
                "The backup is from a different build. Your current files were preserved."),
            new Line("O backup de ajustes está incompleto.",
                "The settings backup is incomplete."),
            new Line("Confira os ajustes disponíveis para esta instalação antes de restaurar.",
                "Check the settings available for this installation before restoring them."),
            new Line("Ajustes e traduções da versão {0} restaurados. Histórico em {1}",
                "Settings and translations for version {0} restored. History in {1}"),
            new Line("Ajustes e traduções da versão {0} restaurados.",
                "Settings and translations for version {0} restored."),
            // Scan, history and actions
            new Line("Recuperação pendente",
                "Recovery pending"),
            new Line("Sem instalação gerenciada",
                "No managed installation"),
            new Line("Versão instalada  {0}",
                "Installed version  {0}"),
            new Line("Histórico de alterações em {0}",
                "Change history in {0}"),
            new Line("Versão anterior disponível  {0}",
                "Previous version available  {0}"),
            new Line("Feche o jogo e o launcher antes de alterar os arquivos.",
                "Close the game and launcher before changing files."),
            new Line("Há arquivos do Work Issues sem registro deste gerenciador. Preserve a instalação existente e confira o destino dos plugins.",
                "Unmanaged Work Issues files were found. Keep your existing installation and check the plugin destination."),
            new Line("Este registro pertence a outro conjunto do VISE e do Adult Enterprise. Use o instalador original.",
                "This record belongs to another VISE and Adult Enterprise pair. Use the original installer."),
            new Line("O módulo do Work Issues foi substituído por fora. Confira o arquivo antes de continuar.",
                "Work Issues was replaced outside this installer. Check the file before continuing."),
            new Line("Já existe uma versão mais recente. Use Voltar no instalador correspondente.",
                "A newer version is installed. Use Roll back in the matching installer."),
            new Line("Este pacote tem o mesmo número de versão, mas conteúdo diferente. Preserve a instalação atual.",
                "This package has the same version number but different contents. Keep the current installation."),
            new Line("Não há versão anterior registrada.",
                "No previous version is on record."),
            new Line("O ponto de retorno não corresponde a esta instalação.",
                "The rollback point does not match this installation."),
            new Line("Destino do WI  {0}",
                "WI destination  {0}"),
            new Line("LARP  •  VISE com versão não informada",
                "LARP  •  VISE version not reported"),
            new Line("VODKA  •  VISE com versão não informada",
                "VODKA  •  VISE version not reported"),
            new Line("LARP  •  VISE {0}",
                "LARP  •  VISE {0}"),
            new Line("VODKA  •  VISE {0}",
                "VODKA  •  VISE {0}"),
            new Line("Adult Enterprise {0} com Onlygram esperado por este pacote, SHA-256 do módulo  {1}",
                "Required Adult Enterprise {0} with Onlygram, module SHA-256  {1}"),
            new Line("SHA-256 do manifesto do Adult Enterprise  {0}",
                "Adult Enterprise manifest SHA-256  {0}"),
            new Line("Para verificar ou retirar esta versão, use o gerenciador {0}.",
                "To check or remove this version, use installer {0}.", Kind.Kit),
            new Line("Ajustes da mesma versão arquivados em {0}.",
                "Settings from this version were archived in {0}."),
            new Line("Sem restauração automática. {0}",
                "Automatic restoration is unavailable. {0}", Kind.Nested),
            new Line("Ausente  {0}",
                "Missing  {0}"),
            new Line("Personalizado  {0}",
                "Customized  {0}"),
            new Line("Não foi possível validar a versão anterior. {0}",
                "Could not verify the previous version. {0}", Kind.Nested),
            new Line("Estrutura do VISE e arquivos do Adult Enterprise {0} com Onlygram conferidos.",
                "VISE layout and Adult Enterprise {0} files with Onlygram verified."),
            new Line("Confira o catálogo e os dois gestos em Verificar biblioteca no gerenciador do Adult Enterprise.",
                "Check the catalog and both gestures using Verify library in the Adult Enterprise manager."),
            new Line("Ajustes personalizados disponíveis no backup {0}.",
                "Custom settings are available in backup {0}."),
            new Line("Não foi possível conferir ajustes arquivados. {0}",
                "Could not verify the archived settings. {0}", Kind.Nested),
            new Line("Repare a versão instalada com o instalador correspondente antes de atualizar.",
                "Repair the installed version with its original installer before updating."),
            new Line("Ação do gerenciador desconhecida.",
                "Unknown installer action."),
            new Line("O destino, o runtime ou o VISE mudou. Confira a pasta e confirme de novo.",
                "The destination, runner or VISE has changed. Check the folder and confirm again."),
            new Line("Use --settings-from com Install ou RestoreSettings.",
                "Use --settings-from with Install or RestoreSettings."),
            new Line("Não há recuperação pendente.",
                "No recovery is pending."),
            new Line("Situação anterior recuperada e conferida. Histórico em {0}",
                "Previous state recovered and verified. History in {0}"),
            new Line("Situação anterior recuperada e conferida.",
                "Previous state recovered and verified."),
            new Line("Conclua a operação pendente usando Recuperar.",
                "Use Recover to finish the pending operation."),
            new Line("Sem instalação gerenciada para remover.",
                "No managed installation to remove."),
            new Line("Work Issues ainda não está instalado nesta pasta.",
                "Work Issues is not installed in this folder yet."),
            new Line("A instalação já possui seus próprios ajustes.",
                "This installation already has its own settings."),
            new Line("Work Issues removido. Configurações arquivadas em {0}",
                "Work Issues removed. Settings archived in {0}"),
            new Line("Work Issues removido.",
                "Work Issues removed."),
            new Line("Versão {0} restaurada com os ajustes da época. Cópia da versão substituída em {1}",
                "Version {0} and its settings restored. Backup of the replaced version in {1}"),
            new Line("Versão {0} restaurada com os ajustes da época.",
                "Version {0} and its settings restored."),
            new Line("Use Atualizar para aplicar uma versão diferente.",
                "Use Update to install a different version."),
            new Line("Repare a instalação atual antes de atualizar. É necessário um backup que possa ser restaurado.",
                "Repair this installation before updating. A restorable backup is required."),
            new Line("Work Issues {0} já está instalado. Seus ajustes foram mantidos.",
                "Work Issues {0} is already installed. Your settings were kept."),
            new Line("Work Issues {0} instalado e conferido. Histórico de alterações em {1}",
                "Work Issues {0} installed and verified. Change history in {1}"),
            new Line("Work Issues {0} atualizado e conferido. Histórico de alterações em {1}",
                "Work Issues {0} updated and verified. Change history in {1}"),
            new Line("Work Issues {0} reparado e conferido. Histórico de alterações em {1}",
                "Work Issues {0} repaired and verified. Change history in {1}"),
            new Line("Work Issues {0} instalado e conferido.",
                "Work Issues {0} installed and verified."),
            new Line("Work Issues {0} atualizado e conferido.",
                "Work Issues {0} updated and verified."),
            new Line("Work Issues {0} reparado e conferido.",
                "Work Issues {0} repaired and verified."),
            new Line("Verificação concluída. Veja os resultados em Detalhes.",
                "Verification complete. See Details for the results."),
            // System errors are independent from the language Windows uses for native exception text
            new Line("Acesso negado. Confira as permissões da pasta. Código {0}.",
                "Access denied. Check folder permissions. Code {0}."),
            new Line("Caminho longo demais. Escolha uma pasta com um caminho menor. Código {0}.",
                "The path is too long. Choose a shorter path. Code {0}."),
            new Line("O Windows não encontrou o arquivo ou a pasta. Confira o destino. Código {0}.",
                "Windows could not find the file or folder. Check the destination. Code {0}."),
            new Line("Outro programa está usando um arquivo. Feche o programa e tente novamente. Código {0}.",
                "Another application is using a file. Close it and try again. Code {0}."),
            new Line("Confira a codificação UTF-8 do arquivo. Código {0}.",
                "Check the file's UTF-8 encoding. Code {0}."),
            new Line("O Windows não pôde concluir a operação. Confira a pasta e as permissões. Código {0}.",
                "Windows could not complete the operation. Check the folder and permissions. Code {0}."),
        };

        private static string From(Line[] choices,string value,int depth)
        {
            if (depth>4 || value==null) return null;
            foreach (var entry in choices) {
                var result=entry.Render(value,depth);
                if (result!=null) return result;
            }
            return null;
        }

        private static string Generic(bool pt) => pt
            ? "Não foi possível concluir a operação. Confira os arquivos, a pasta e as permissões."
            : "Could not complete the operation. Check the files, folder and permissions.";

        internal static string Message(string value,bool pt)
        {
            if (String.IsNullOrEmpty(value)) return value;
            // No automatic substitutions in text from paths, INIs, hashes or licenses.
            return String.Join("\n",value.Split('\n').Select(raw=>{
                var line=raw.TrimEnd('\r');
                if (line.Length==0) return raw;
                string english=From(rows,line,0);
                return (english==null ? Generic(pt) : pt ? line : english)
                         + (raw.EndsWith("\r",StringComparison.Ordinal) ? "\r" : "");
            }));
        }

        internal static string Failure(Exception error)
        {
            string raw=error.Message;
            var lines=raw.Split('\n');
            // A failed Check can contain the full inventory with one line
            // supplied by the OS. Do not discard the other, recognized details.
            if (lines.Length>1 && lines.Any(l=>From(rows,l.TrimEnd('\r'),0)!=null)) return raw;
            if (From(rows,raw,0)!=null) return raw;
            // Framework messages use the Windows culture. Keep the numeric reason
            // independent of it without exposing unrelated paths or stack traces.
            string code="0x"+error.HResult.ToString("X8",CultureInfo.InvariantCulture)+".";
            if (error is UnauthorizedAccessException || (error.HResult&0xffff)==5)
                return "Acesso negado. Confira as permissões da pasta. Código "+code;
            if (error is PathTooLongException)
                return "Caminho longo demais. Escolha uma pasta com um caminho menor. Código "+code;
            if (error is FileNotFoundException || error is DirectoryNotFoundException)
                return "O Windows não encontrou o arquivo ou a pasta. Confira o destino. Código "+code;
            if (error is IOException && ((error.HResult&0xffff)==32 || (error.HResult&0xffff)==33))
                return "Outro programa está usando um arquivo. Feche o programa e tente novamente. Código "+code;
            if (error is DecoderFallbackException || error is EncoderFallbackException)
                return "Confira a codificação UTF-8 do arquivo. Código "+code;
            return "O Windows não pôde concluir a operação. Confira a pasta e as permissões. Código "+code;
        }
    }
}
