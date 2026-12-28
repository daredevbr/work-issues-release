using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Windows.Forms;
using Paths = WorkIssues.Setup.Layout;

namespace WorkIssues.Setup
{
    internal sealed class Window : Form
    {
        private const int W=776,H=568;
        private readonly Release release;
        private readonly float scale;
        private readonly Panel page;
        private readonly Label destination,location,headline,copy,installed,previous,notice,detected;
        private readonly SetupButton primary,undo,remove,backup,source,browse,usual,details,guide;
        private readonly Label subtitle,language,folder,installedTitle,packageTitle,previousTitle;
        private readonly RadioButton portuguese,english;
        private bool pt,applying;
        private string result;
        private string T(string br,string en) => pt ? br : en;
        private string M(string raw) => SetupText.Message(raw,pt);
        internal string DetailsText => M(lastResult)+report;
        internal bool Portuguese
        {
            get { return pt; }
            set { (value ? portuguese : english).Checked=true; }
        }
        private readonly ToolTip hint = new ToolTip { AutoPopDelay=15000, InitialDelay=350 };
        private string root,report="",lastResult="";
        private bool busy;
        private Inventory inventory;
        private Color dot=Palette.Muted;

        private int D(int value) => (int)Math.Round(value*scale);
        private Rectangle Rect(int x,int y,int w,int h) => new Rectangle(D(x),D(y),D(w),D(h));
        private Font Face(float size, bool bold=false) => new Font(bold?"Segoe UI Semibold":"Segoe UI",
            size*scale,FontStyle.Regular,GraphicsUnit.Pixel);

        internal Window(string path,Release package, float scaleForTest=0,bool? startPortuguese=null)
        {
            root=path; release=package;
            using (var g=CreateGraphics()) scale=scaleForTest>0 ? scaleForTest : g.DpiX/96f;
            pt=startPortuguese ?? SetupText.ForSystem(CultureInfo.CurrentUICulture);
            AutoScaleMode=AutoScaleMode.None;
            FormBorderStyle=FormBorderStyle.FixedSingle;
            MaximizeBox=false;
            StartPosition=FormStartPosition.CenterScreen;
            BackColor=Palette.Background; ForeColor=Palette.Bright;
            Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
            AutoScroll=true;
            Rectangle available=Screen.FromControl(this).WorkingArea;
            ClientSize=scaleForTest>0 ? new Size(D(W),D(H)) :
                new Size(Math.Min(D(W),available.Width-40),Math.Min(D(H),available.Height-64));
            if (ClientSize.Height < D(H) && available.Width>=D(W)+60)
                Width+=SystemInformation.VerticalScrollBarWidth;
            page=new Panel { Bounds=Rect(0,0,W,H), BackColor=Palette.Background };
            Controls.Add(page);
            page.Paint+=Background;

            LabelAt("Work Issues",99,12,201,42,29,Palette.Bright,true);
            subtitle=LabelAt("",101,55,214,23,15,Palette.Muted);
            language=LabelAt("",333,11,232,20,12,Palette.Muted,true);
            portuguese=LanguageAt("Português (Brasil)",331,148,pt);
            english=LanguageAt("English",483,88,!pt);
            source=ButtonAt("",600,27,146,42,SaveSource);
            folder=LabelAt("",32,104,450,23,13,Palette.Muted,true);
            detected=LabelAt("",484,104,261,23,13,Palette.Pink,true,ContentAlignment.MiddleRight);
            detected.AutoEllipsis=true;
            location=LabelAt("",45,139,423,38,15,Palette.Bright);
            location.AutoEllipsis=true;
            destination=LabelAt("",33,183,712,21,13,Palette.Muted);
            destination.AutoEllipsis=true;
            browse=ButtonAt("",482,135,110,46,async ()=>await Choose());
            usual=ButtonAt("",600,135,146,46,async ()=>await SelectPath(Paths.DefaultRunner));

            headline=LabelAt("",71,216,650,34,22,Palette.Bright,true);
            copy=LabelAt("",52,258,672,61,16,Palette.Muted,false,ContentAlignment.TopLeft);
            installedTitle=LabelAt("",52,338,195,22,12,Palette.Muted,true);
            packageTitle=LabelAt("",283,338,198,22,12,Palette.Muted,true);
            previousTitle=LabelAt("",512,338,205,22,12,Palette.Muted,true);
            installed=LabelAt("—",52,360,195,32,19,Palette.Bright,true);
            LabelAt(package.Meta.version,283,360,197,32,19,Palette.Bright,true);
            previous=LabelAt("—",512,360,202,32,19,Palette.Bright,true);
            notice=LabelAt("",33,420,712,43,14,Palette.Muted,false,ContentAlignment.TopLeft);
            notice.AutoEllipsis=true;
            details=ButtonAt("",30,488,96,46,()=>ShowDocument(T("Detalhes da instalação","Installation details"),DetailsText));
            guide=ButtonAt("",131,488,66,46,()=>Present(()=>ShowDocument(T("Guia e créditos","Guide and credits"),GuideText)));
            backup=ButtonAt("Backup",202,488,86,46,OpenBackup);
            remove=ButtonAt("",294,488,99,46,async ()=>await Apply(ActionName.Remove));
            remove.Danger=true;
            undo=ButtonAt("",399,488,147,46,async ()=>await Apply(ActionName.Rollback));
            primary=ButtonAt("",552,488,194,46,async ()=>await Apply(inventory.Running?ActionName.Check:inventory.Suggested));
            primary.Primary=true;
            portuguese.CheckedChanged+=SwitchLanguage;
            english.CheckedChanged+=SwitchLanguage;
            Shown+=async (s,e)=>await RefreshState();
            FormClosing+=(s,e)=>{ if (busy) e.Cancel=true; };
            Disposed+=(s,e)=>hint.Dispose();
            SetBusy(true);
            Localize();
        }

        private RadioButton LanguageAt(string text,int x,int width,bool selected)
        {
            var button=new RadioButton { Text=text,Bounds=Rect(x,35,width,36),Font=Face(14,true),
                UseVisualStyleBackColor=false,Checked=selected,Appearance=Appearance.Button,FlatStyle=FlatStyle.Flat,
                TextAlign=ContentAlignment.MiddleCenter,Cursor=Cursors.Hand,AutoSize=false,UseMnemonic=false };
            button.FlatAppearance.BorderColor=Palette.Edge;
            page.Controls.Add(button);
            return button;
        }

        private void SwitchLanguage(object sender,EventArgs args)
        {
            var button=(RadioButton)sender;
            if (!button.Checked) return;
            pt=button==portuguese;
            Localize();
        }

        // A language switch only renders the retained snapshot. Inspection,
        // selection, confirmation and writing stay on their original action paths.
        private void Localize()
        {
            page.SuspendLayout();
            foreach (var button in new[]{portuguese,english}) {
                button.BackColor=button.Checked ? Palette.Pink : Palette.Panel;
                button.ForeColor=button.Checked ? Palette.Background : Palette.Bright;
                button.FlatAppearance.CheckedBackColor=Palette.Pink;
                button.FlatAppearance.MouseOverBackColor=ControlPaint.Light(button.BackColor,.12f);
                button.FlatAppearance.MouseDownBackColor=button.BackColor;
            }
            Text="Work Issues "+release.Meta.version+"  •  "+T("Gerenciador para LARP e VODKA","Setup for LARP and VODKA");
            subtitle.Text=T("Gerenciador de instalação","Installation manager");
            language.Text=T("IDIOMA DO INSTALADOR","INSTALLER LANGUAGE");
            source.Text=T("Código-fonte","Source code");
            hint.SetToolTip(source,T("Salvar o código desta versão e os cabeçalhos públicos usados na compilação.",
                "Save the source for this version and the public headers used to build it."));
            folder.Text=T("PASTA DO LARP  /  MORE BETTER  /  VODKA","LARP  /  MORE BETTER  /  VODKA FOLDER");
            browse.Text=T("Escolher…","Browse…");
            usual.Text=T("Padrão do LMB","LMB default");
            installedTitle.Text=T("INSTALADA","INSTALLED");
            packageTitle.Text=T("NESTE PACOTE","IN THIS PACKAGE");
            previousTitle.Text=T("VERSÃO ANTERIOR","PREVIOUS VERSION");
            details.Text=T("Detalhes","Details");
            guide.Text=T("Guia","Guide");
            remove.Text=T("Remover","Remove");
            undo.Text=T("Voltar à anterior","Roll back");
            ShowPath();
            if (inventory!=null) Render(inventory);
            if (busy) RenderBusy();
            page.ResumeLayout();
            page.Invalidate(true);
        }

        private static string Resource(string key) => Codec.Utf8.GetString(Codec.Resource(key));
        internal string GuideText => String.Join("\r\n\r\n",new[]{
            Resource(T("wi.guide","wi.guide.en")),Resource(T("wi.notice.pt","wi.notice")),
            T("Licenças originais em inglês","Original licenses in English"),
            Resource("wi.license"),Resource("wi.license.vise"),Resource("wi.license.kerosene")
        });
        private Label LabelAt(string text,int x,int y,int w,int h,float font,Color ink,bool bold=false,
                              ContentAlignment align=ContentAlignment.MiddleLeft)
        {
            var label=new Label{ Text=text,Bounds=Rect(x,y,w,h),Font=Face(font,bold),
                ForeColor=ink,BackColor=Color.Transparent,TextAlign=align,UseMnemonic=false };
            page.Controls.Add(label);
            return label;
        }
        private SetupButton ButtonAt(string text,int x,int y,int w,int h,Action pressed)
        {
            var button=new SetupButton {Text=text,Bounds=Rect(x,y,w,h),Font=Face(15,true)};
            button.Click+=(s,e)=>pressed();
            page.Controls.Add(button);
            return button;
        }
        private void Background(object sender, PaintEventArgs e)
        {
            var g=e.Graphics;
            g.SmoothingMode=SmoothingMode.AntiAlias;
            var saved=g.Save();
            g.TranslateTransform(D(32),D(22));
            Palette.Mark(g,D(56));
            g.Restore(saved);
            Palette.PaintBox(g,Rect(31,136,442,43),D(8),Palette.Panel,Palette.Edge);
            Palette.PaintBox(g,Rect(31,209,714,195),D(14),Palette.Panel,Palette.Edge);
            using (var brush=new SolidBrush(dot)) g.FillEllipse(brush,Rect(52,228,11,11));
            using (var line=new Pen(Palette.Edge))
            {
                g.DrawLine(line,D(31),D(93),D(745),D(93));
                g.DrawLine(line,D(52),D(326),D(722),D(326));
                g.DrawLine(line,D(263),D(347),D(263),D(384));
                g.DrawLine(line,D(492),D(347),D(492),D(384));
                g.DrawLine(line,D(31),D(469),D(745),D(469));
            }
        }
        private void ShowPath()
        {
            location.Text=root ?? T("Nenhuma pasta selecionada","No folder selected");
            hint.SetToolTip(location,root);
        }
        private void Present(Action action)
        {
            try { action(); }
            catch (Exception error) { SetupDialogs.Warn(this,M(SetupText.Failure(error)),pt); }
        }
        private async Task Choose()
        {
            string selected=null;
            Present(()=>{
                using (var dialog=new FolderBrowserDialog {
                    Description=T("Selecione a raiz do VODKA ou a pasta do LARP (raiz ou bin).",
                        "Select the VODKA root or the LARP folder (root or bin)."),
                    SelectedPath=Directory.Exists(root)?root:"",ShowNewFolderButton=false})
                    if (dialog.ShowDialog(this)==DialogResult.OK) selected=dialog.SelectedPath;
            });
            if (selected!=null) await SelectPath(selected);
        }
        private async Task SelectPath(string path)
        {
            root=path;
            lastResult="";
            ShowPath();
            await RefreshState();
        }
        private void SaveSource()
        {
            try {
                using (var dialog=new SaveFileDialog {
                    Title=T("Salvar o código-fonte desta versão","Save the source code for this version"), FileName=release.SourceName,
                    Filter=T("Arquivo ZIP (*.zip)|*.zip","ZIP archive (*.zip)|*.zip"), DefaultExt="zip", AddExtension=true,
                    OverwritePrompt=false, RestoreDirectory=true, CheckPathExists=true })
                {
                    if (dialog.ShowDialog(this)!=DialogResult.OK) return;
                    release.ExportSource(dialog.FileName);
                    ShowDocument(T("Código-fonte salvo","Source code saved"),"Work Issues "+release.Meta.version+
                        "  •  GPL-3.0-only\r\n\r\n"+dialog.FileName+
                        "\r\n\r\nSHA-256\r\n"+release.Meta.source_sha256+
                        "\r\n\r\n"+T("Consulte README.md dentro do ZIP para compilar. Para jogar, basta usar o instalador.",
                            "See README.md in the ZIP for build instructions. To play, just use the installer."));
                }
            }
            catch (Exception e) { ShowDocument(T("Código-fonte","Source code"),M(SetupText.Failure(e))); }
        }
        private void OpenBackup()
        {
            try
            {
                string path=new Runner(root).Resolve(Paths.History);
                if (Directory.Exists(path)) Process.Start(new ProcessStartInfo(path){UseShellExecute=true});
                else ShowDocument("Backup",T("O backup será criado durante a instalação.","Setup will create the backup during installation."));
            }
            catch (Exception e) { ShowDocument("Backup",M(SetupText.Failure(e))); }
        }
        private void ShowDocument(string title,string document)
        {
            using (var dialog=new Form {Text="Work Issues  •  "+title,StartPosition=FormStartPosition.CenterParent,
                ShowInTaskbar=false, BackColor=Palette.Panel, ForeColor=Palette.Bright, Icon=Icon,
                Padding=new Padding(D(18)),ClientSize=new Size(Math.Min(D(720),ClientSize.Width),
                    Math.Min(D(465),ClientSize.Height))})
            using (var box=new TextBox {ReadOnly=true,Multiline=true,ScrollBars=ScrollBars.Vertical,Dock=DockStyle.Fill,
                BackColor=Palette.Panel,ForeColor=Palette.Bright,BorderStyle=BorderStyle.None,Font=Face(16),
                Text=document.Replace("\r\n","\n").Replace("\n","\r\n")})
            {
                dialog.Controls.Add(box);
                dialog.Shown+=(s,e)=>{box.Select(0,0);box.ScrollToCaret();};
                dialog.KeyPreview=true;
                dialog.KeyDown+=(s,e)=>{if (e.KeyCode==Keys.Escape) dialog.Close();};
                dialog.ShowDialog(this);
            }
        }
        private void SetBusy(bool value)
        {
            busy=value;
            foreach (var button in page.Controls.OfType<SetupButton>()) button.Enabled=!value;
            if (value) RenderBusy();
        }
        private void RenderBusy()
        {
            dot=Palette.Muted;
            headline.Text=applying ? T("Conferindo e aplicando arquivos…","Checking and applying files…")
                : T("Conferindo arquivos…","Checking files…");
            copy.Text=applying ? T("Aguarde a conclusão antes de abrir o jogo.","Wait until setup finishes before starting the game.") : "";
            primary.Text=T("Aguarde…","Please wait…");
            hint.SetToolTip(copy,copy.Text);
            page.Invalidate();
        }
        private async Task RefreshState(string result=null)
        {
            SetBusy(true);
            if (String.IsNullOrEmpty(root))
            {
                Display(new Inventory());
                return;
            }
            Inventory scan;
            try { scan=await Task.Run(()=>new Manager(new Runner(root),release).Inspect()); }
            catch (Exception ex) { scan=new Inventory { Problem=SetupText.Failure(ex) }; }
            Display(scan,result);
        }

        internal void Display(Inventory view,string result=null)
        {
            inventory=view;
            this.result=result;
            applying=false;
            SetBusy(false);
            Render(view);
        }

        private void Render(Inventory view)
        {
            detected.Text=view.Family==null ? "WI "+release.Meta.version :
                "VISE "+(view.HostVersion ?? T("• versão não informada","• version not reported"));
            hint.SetToolTip(detected,detected.Text);
            destination.Text=view.Destination==null ? "" : T("Destino   ","Destination   ")+view.Destination;
            hint.SetToolTip(destination,destination.Text);
            report=T("Pasta selecionada  ","Selected folder  ")+root+T("\r\nPacote  ","\r\nPackage  ")+
                release.Meta.version+"\r\n\r\n"+M(view.Summary());
            dot=Palette.Good;
            installed.Text=view.Version ?? T("Nenhuma","None");
            previous.Text=view.Previous ?? "—";
            primary.Text=T("Conferir arquivos","Check files");
            undo.Visible=view.CanRollBack;
            remove.Visible=view.CanRemove;
            backup.Visible=view.HasHistory;
            string alert=view.Notes.FirstOrDefault(n=>n.Contains("VISF") || n.Contains("LARP_MODS_DIR"));
            notice.Text=M(HostRead.Advice)+(alert==null ? "" : "\r\n"+M(alert));
            notice.ForeColor=alert==null ? Palette.Muted : Palette.Alert;
            if (String.IsNullOrEmpty(root))
            {
                headline.Text=T("Escolha onde instalar","Choose where to install");
                copy.Text=T("Selecione a pasta que contém vodka.exe ou a pasta do LARP. No More Better, também pode escolher a subpasta bin.",
                    "Select the folder containing vodka.exe or the LARP folder. For More Better, you can also select the bin subfolder.");
                primary.Text=T("Escolher pasta","Choose folder");
                dot=Palette.Muted;
            }
            else if (view.Problem!=null)
            {
                dot=Palette.Alert;
                headline.Text=T("Confira a instalação","Check your installation");
                copy.Text=M(view.Problem);
                primary.Text=T("Verificar de novo","Check again");
            }
            else if (view.Earlier)
            {
                bool restore=view.Suggested==ActionName.RestoreSettings;
                headline.Text=restore ? T("Ajustes da "+view.Version+" disponíveis","Settings from "+view.Version+" available")
                    : "Work Issues "+view.Version;
                string kit=SetupText.Kit(view.EarlierKit ?? view.Version,pt);
                copy.Text=restore ?
                    T("Os ajustes atuais são os de fábrica. Você pode recuperar os três INIs da última remoção desta versão.",
                      "The current settings are the defaults. You can restore the three INI files saved when you last removed this version.") :
                    T("Use o gerenciador "+kit+" para verificar ou retirar esta versão. Consulte Detalhes para ver os ajustes.",
                      "Use the "+kit+" installer to check or remove this version. See Details for the settings.");
                primary.Text=restore ? T("Restaurar ajustes","Restore settings") : T("Verificar de novo","Check again");
            }
            else switch (view.Suggested)
            {
                case ActionName.Recover:
                    dot=Palette.Alert;
                    headline.Text=T("Uma operação foi interrompida","An operation was interrupted");
                    copy.Text=T("Use Recuperar para voltar à situação anterior. Mantenha a pasta de backup no lugar até a conclusão.",
                        "Select Recover to return to the previous state. Keep the backup folder in place until recovery finishes.");
                    primary.Text=T("Recuperar","Recover");
                    break;
                case ActionName.Install:
                    headline.Text=T("Tudo pronto para instalar","Ready to install");
                    copy.Text=view.SettingsToken!=null ?
                        T("Encontramos ajustes da instalação anterior. Ao instalar, você poderá escolher se quer mantê-los.",
                          "We found settings from a previous installation. You can choose whether to keep them when you install.") :
                        T("O Adult Enterprise foi conferido. Este instalador altera apenas os arquivos do Work Issues e mantém um histórico das alterações.",
                          "Adult Enterprise verified. Setup changes only Work Issues files and keeps a history of the changes.");
                    primary.Text=T("Instalar Work Issues","Install Work Issues");
                    break;
                case ActionName.Update:
                    headline.Text=T("Atualização disponível","Update available");
                    copy.Text=T("Seus ajustes e traduções personalizados serão preservados. Você poderá voltar à versão atual usando o backup desta atualização.",
                        "Setup will keep your custom settings and translations. You can use the backup from this update to go back to the current version.");
                    primary.Text=T("Atualizar para ","Update to ")+release.Meta.version;
                    break;
                case ActionName.Repair:
                    dot=Palette.Alert;
                    headline.Text=T("A instalação precisa de reparo","Your installation needs repair");
                    copy.Text=T("O reparo recompõe arquivos ausentes e atualiza o registro de instalação. Os ajustes existentes serão preservados.",
                        "Repair restores missing files and updates the installation record. Your existing settings will be kept.");
                    primary.Text=T("Reparar instalação","Repair installation");
                    break;
                default:
                    headline.Text=T("Work Issues está atualizado","Work Issues is up to date");
                    copy.Text=T("Arquivos do Work Issues e do Adult Enterprise conferidos. Confira a biblioteca de animações no gerenciador do AE antes de jogar.",
                        "Work Issues and Adult Enterprise files verified. Check the animation library in the AE manager before playing.");
                    break;
            }
            if (view.Running)
            {
                dot=Palette.Alert;
                headline.Text=T("O jogo está em execução","The game is running");
                copy.Text=T("Feche o jogo e o launcher. Depois, clique em Verificar de novo.",
                    "Close the game and the launcher, then select Check again.");
                primary.Text=T("Verificar de novo","Check again");
                remove.Visible=undo.Visible=false;
            }
            if (result!=null)
            {
                notice.Text=M(result)+"\r\n"+M(HostRead.Advice);
                notice.ForeColor=Palette.Good;
            }
            copy.AutoEllipsis=true;
            hint.SetToolTip(copy,copy.Text);
            hint.SetToolTip(notice,notice.Text);
            page.Invalidate(true);
        }

        internal string Question(ActionName action)
        {
            string ask;
            switch (action)
            {
                case ActionName.Install:
                    ask=T("Importar os ajustes e textos personalizados do último backup?\n\n"+
                        "Escolha Sim para manter suas alterações ou Não para usar os padrões desta versão. "+
                        "Os arquivos originais continuarão no backup.",
                        "Import your custom settings and text from the last backup?\n\n"+
                        "Choose Yes to keep your changes or No to use this version’s defaults. "+
                        "The original files will stay in the backup.");
                    break;
                case ActionName.RestoreSettings:
                    ask=T("Recuperar a configuração e os textos da versão "+inventory.Version+
                        " na pasta abaixo?\n\nSomente os três INIs de fábrica serão substituídos. "+
                        "Os módulos e o registro da instalação serão mantidos.",
                        "Restore settings and text from version "+inventory.Version+
                        " in the folder below?\n\nOnly the three default INI files will be replaced. "+
                        "The modules and the installation record will stay in place.");
                    break;
                case ActionName.Remove:
                    ask=T("Remover o Work Issues e manter o Adult Enterprise?\n\nOs ajustes ficarão arquivados no backup.",
                        "Remove Work Issues and keep Adult Enterprise?\n\nYour settings will be saved in the backup.");
                    break;
                case ActionName.Rollback:
                    ask=T("Voltar à versão "+inventory.Previous+" e aos ajustes anteriores?\n\nOs ajustes de agora serão arquivados no backup.",
                        "Roll back to version "+inventory.Previous+" and its settings?\n\nYour current settings will be saved in the backup.");
                    break;
                default: throw new ArgumentOutOfRangeException(nameof(action));
            }
            return ask+"\n\n"+root;
        }

        private async Task Apply(ActionName action)
        {
            if (busy) return;
            if (String.IsNullOrEmpty(root)) { await Choose(); return; }
            if (action==ActionName.Check) { await RefreshState(inventory.Earlier ? null:"Verificação concluída. Veja os resultados em Detalhes."); return; }
            string settings=null;
            if (action==ActionName.Install && inventory.SettingsToken!=null)
            {
                var answer=SetupDialogs.Ask(this,Question(action),pt,true);
                if (answer!=DialogResult.Yes && answer!=DialogResult.No) return;
                if (answer==DialogResult.Yes) settings=inventory.SettingsToken;
            }
            if (action==ActionName.RestoreSettings)
            {
                if (SetupDialogs.Ask(this,Question(action),pt)!=DialogResult.Yes) return;
                settings=inventory.SettingsToken;
            }
            if (action==ActionName.Remove || action==ActionName.Rollback)
            {
                if (SetupDialogs.Ask(this,Question(action),pt)!=DialogResult.Yes) return;
            }
            applying=true;
            SetBusy(true);
            try
            {
                string outcome=await Task.Run(()=>{
                    var selected=new Runner(root);
                    return new Manager(selected,release).Execute(action,settings,inventory);
                });
                lastResult=outcome+"\r\n\r\n";
                string[] words=outcome.Split(new[]{" Histórico de alterações"," Histórico"," Configurações"," Cópia da versão"},
                    StringSplitOptions.None);
                await RefreshState(words[0]);
            }
            catch (Exception e)
            {
                var failure=SetupText.Failure(e);
                lastResult=failure+"\r\n\r\n";
                await RefreshState();
                SetupDialogs.Warn(this,M(failure),pt);
            }
        }
    }
}
