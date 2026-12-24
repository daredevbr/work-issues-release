using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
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
        private readonly Label destination,location,headline,copy,installed,previous,notice;
        private readonly SetupButton primary,undo,remove,backup;
        private readonly ToolTip hint = new ToolTip { AutoPopDelay=15000, InitialDelay=350 };
        private string root,report="",lastResult="";
        private bool busy;
        private Inventory inventory;
        private Color dot=Palette.Muted;

        private int D(int value) => (int)Math.Round(value*scale);
        private Rectangle Rect(int x,int y,int w,int h) => new Rectangle(D(x),D(y),D(w),D(h));
        private Font Face(float size, bool bold=false) => new Font(bold?"Segoe UI Semibold":"Segoe UI",
            size*scale,FontStyle.Regular,GraphicsUnit.Pixel);

        internal Window(string path,Release package, float scaleForTest=0)
        {
            root=path; release=package;
            using (var g=CreateGraphics()) scale=scaleForTest>0 ? scaleForTest : g.DpiX/96f;
            Text="Work Issues  •  Setup";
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

            LabelAt("Work Issues",99,17,286,41,29,Palette.Bright,true);
            LabelAt("Setup & maintenance",101,55,285,23,15,Palette.Muted);
            var source=ButtonAt("Source code",410,27,145,42,SaveSource);
            hint.SetToolTip(source,"Save the source code and SDK headers used for this build.");
            LabelAt("VERSION   " + release.Meta.version,565,27,178,40,14,Palette.Pink,true,ContentAlignment.MiddleRight);
            LabelAt("LARP FOLDER  /  MORE BETTER",32,104,400,23,13,Palette.Muted,true);
            location=LabelAt("",45,139,472,38,15,Palette.Bright);
            location.AutoEllipsis=true;
            destination=LabelAt("",33,186,712,23,13,Palette.Muted);
            destination.AutoEllipsis=true;
            ButtonAt("Browse…",540,135,112,46,Choose);
            ButtonAt("Default",658,135,88,46,async ()=>await SelectPath(Paths.DefaultRunner));

            headline=LabelAt("Checking your files…",71,216,650,34,22,Palette.Bright,true);
            copy=LabelAt("",52,258,672,61,16,Palette.Muted,false,ContentAlignment.TopLeft);
            LabelAt("INSTALLED",52,338,195,22,12,Palette.Muted,true);
            LabelAt("THIS PACKAGE",283,338,198,22,12,Palette.Muted,true);
            LabelAt("PREVIOUS VERSION",512,338,205,22,12,Palette.Muted,true);
            installed=LabelAt("—",52,360,195,32,19,Palette.Bright,true);
            LabelAt(package.Meta.version,283,360,197,32,19,Palette.Bright,true);
            previous=LabelAt("—",512,360,202,32,19,Palette.Bright,true);
            notice=LabelAt("",33,420,712,43,14,Palette.Muted,false,ContentAlignment.TopLeft);
            notice.AutoEllipsis=true;
            ButtonAt("Details",30,488,96,46,()=>ShowDocument("Installation details",lastResult+report));
            ButtonAt("Guide",131,488,66,46,()=>ShowDocument("Guide and credits",
                Codec.Utf8.GetString(Codec.Resource("wi.guide"))+"\r\n\r\n"+
                Codec.Utf8.GetString(Codec.Resource("wi.notice"))+"\r\n\r\n"+
                Codec.Utf8.GetString(Codec.Resource("wi.license"))+"\r\n\r\n"+
                Codec.Utf8.GetString(Codec.Resource("wi.license.vise"))+"\r\n\r\n"+
                Codec.Utf8.GetString(Codec.Resource("wi.license.kerosene"))));
            backup=ButtonAt("Backup",202,488,86,46,OpenBackup);
            remove=ButtonAt("Remove",294,488,99,46,async ()=>await Apply(ActionName.Remove));
            remove.Danger=true;
            undo=ButtonAt("Roll back",399,488,147,46,async ()=>await Apply(ActionName.Rollback));
            primary=ButtonAt("Check",552,488,194,46,async ()=>await Apply(inventory.Suggested));
            primary.Primary=true;
            Shown+=async (s,e)=>await RefreshState();
            FormClosing+=(s,e)=>{ if (busy) e.Cancel=true; };
            FormClosed+=(s,e)=>hint.Dispose();
            ShowPath();
            SetBusy(true);
        }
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
            Palette.PaintBox(g,Rect(31,136,502,43),D(8),Palette.Panel,Palette.Edge);
            Palette.PaintBox(g,Rect(31,199,714,205),D(14),Palette.Panel,Palette.Edge);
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
            location.Text=root;
            hint.SetToolTip(location,root);
        }
        private async void Choose()
        {
            using (var dialog=new FolderBrowserDialog {Description="Choose the folder that contains larp.exe or bin/larp.exe.",
                SelectedPath=Directory.Exists(root)?root:"",ShowNewFolderButton=false})
            {
                if (dialog.ShowDialog(this)==DialogResult.OK) await SelectPath(dialog.SelectedPath);
            }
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
            using (var dialog=new SaveFileDialog {
                Title="Save the source code for this version", FileName=release.SourceName,
                Filter="ZIP archive (*.zip)|*.zip", DefaultExt="zip", AddExtension=true,
                OverwritePrompt=false, RestoreDirectory=true, CheckPathExists=true })
            {
                if (dialog.ShowDialog(this)!=DialogResult.OK) return;
                try
                {
                    release.ExportSource(dialog.FileName);
                    ShowDocument("Source code saved","Work Issues "+release.Meta.version+
                        "  •  GPL-3.0-only\r\n\r\n"+dialog.FileName+
                        "\r\n\r\nSHA-256\r\n"+release.Meta.source_sha256+
                        "\r\n\r\nSee BUILD.md in the ZIP to compile the mod. Players only need the installer.");
                }
                catch (Exception e) { ShowDocument("Source code",e.Message); }
            }
        }
        private void OpenBackup()
        {
            try
            {
                string path=new Runner(root).Resolve(Paths.History);
                if (Directory.Exists(path)) Process.Start(new ProcessStartInfo(path){UseShellExecute=true});
                else ShowDocument("Backup","Your backup will be created during setup.");
            }
            catch (Exception e) { ShowDocument("Backup",e.Message); }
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
            page.Enabled=!value;
            UseWaitCursor=value;
            if (value) { dot=Palette.Muted; page.Invalidate(); }
        }
        private async Task RefreshState(string result=null)
        {
            SetBusy(true);
            Inventory scan;
            try { scan=await Task.Run(()=>new Manager(new Runner(root),release).Inspect()); }
            catch (Exception ex) { scan=new Inventory { Problem=ex.Message }; }
            Display(scan,result);
        }

        internal void Display(Inventory view,string result=null)
        {
            inventory=view;
            destination.Text=view.Destination==null ? "" : "Install folder   "+view.Destination;
            hint.SetToolTip(destination,destination.Text);
            report="LARP folder  " + root + "\r\nPackage  " + release.Meta.version + "\r\n\r\n" + view.Summary();
            dot=Palette.Good;
            installed.Text=view.Version ?? "None";
            previous.Text=view.Previous ?? "—";
            primary.Text="Check files";
            undo.Visible=view.CanRollBack;
            remove.Visible=view.CanRemove;
            backup.Visible=view.HasHistory;
            string alert=view.Notes.FirstOrDefault(n=>n.Contains("VISF") || n.Contains("LARP_MODS_DIR"));
            notice.Text=alert ?? "Setup follows plugins_dir in vise.ini. It leaves saves and animation packs alone.";
            notice.ForeColor=alert==null ? Palette.Muted : Palette.Alert;
            if (view.Problem!=null)
            {
                dot=Palette.Alert;
                headline.Text="Let's check your setup";
                copy.Text=view.Problem;
                primary.Text="Check again";
            }
            else if (view.Earlier)
            {
                bool restore=view.Suggested==ActionName.RestoreSettings;
                headline.Text=restore ? "Settings for "+view.Version+" available" : "Work Issues "+view.Version;
                copy.Text=restore ?
                    "You're using the default settings. You can restore all three INI files from the last time you removed this version." :
                    "Use the "+view.Version+" installer to check or remove this version first. Open Details for information about your settings.";
                primary.Text=restore ? "Restore settings" : "Check again";
            }
            else switch (view.Suggested)
            {
                case ActionName.Recover:
                    dot=Palette.Alert;
                    headline.Text="Setup was interrupted";
                    copy.Text="Choose Recover to go back to the previous state. Leave the backup folder in place until recovery finishes.";
                    primary.Text="Recover";
                    break;
                case ActionName.Install:
                    headline.Text="Ready to clock in?";
                    copy.Text=view.SettingsToken!=null ?
                        "We found saved settings from your last install. You'll get to choose whether to bring them back." :
                        "Adult Enterprise found. Before playing, choose Verify in AE Animation Manager. Keep legacy copies out of mods.";
                    primary.Text="Install Work Issues";
                    break;
                case ActionName.Update:
                    headline.Text="Update available";
                    copy.Text="We'll keep your settings and custom translations. The backup lets you roll back to your current version.";
                    primary.Text="Update to "+release.Meta.version;
                    break;
                case ActionName.Repair:
                    dot=Palette.Alert;
                    headline.Text="A few files need attention";
                    copy.Text="Repair restores missing files and updates the installation record. It keeps your existing settings.";
                    primary.Text="Repair install";
                    break;
                default:
                    headline.Text="Work Issues is installed";
                    copy.Text="The mod files check out. Use Verify in AE Animation Manager before playing. Then check Onlygram in free roam.";
                    break;
            }
            if (view.Running)
            {
                dot=Palette.Alert;
                headline.Text="The game is running";
                copy.Text="Close the game and LARP, then choose Check again.";
                primary.Text="Check again";
                inventory.Suggested=ActionName.Check;
                remove.Visible=undo.Visible=false;
            }
            if (result!=null)
            {
                notice.Text=result;
                notice.ForeColor=Palette.Good;
            }
            copy.AutoEllipsis=true;
            hint.SetToolTip(copy,copy.Text);
            hint.SetToolTip(notice,notice.Text);
            SetBusy(false);
            page.Invalidate(true);
        }
        private async Task Apply(ActionName action)
        {
            if (busy) return;
            if (action==ActionName.Check) { await RefreshState(inventory.Earlier ? null:"Check complete. Open Details for the results."); return; }
            string settings=null;
            if (action==ActionName.Install && inventory.SettingsToken!=null)
            {
                var answer=MessageBox.Show(this,
                    "Keep your settings and custom text from the latest backup?\n\n"+
                    "Choose Yes to bring them back or No to start with this version's defaults. "+
                    "Your original files will stay in the backup.\n\n"+root,
                    "Work Issues",MessageBoxButtons.YesNoCancel,MessageBoxIcon.Question);
                if (answer==DialogResult.Cancel) return;
                if (answer==DialogResult.Yes) settings=inventory.SettingsToken;
            }
            if (action==ActionName.RestoreSettings)
            {
                if (MessageBox.Show(this,
                    "Restore settings and translations from version "+inventory.Version+
                    " in the folder below?\n\nThis replaces only the three default INI files. "+
                    "The installed modules and the installation record will stay intact.\n\n"+root,
                    "Work Issues",MessageBoxButtons.YesNo,MessageBoxIcon.Question,
                    MessageBoxDefaultButton.Button2)!=DialogResult.Yes) return;
                settings=inventory.SettingsToken;
            }
            if (action==ActionName.Remove || action==ActionName.Rollback)
            {
                string ask=action==ActionName.Remove ?
                    "Remove Work Issues and keep Adult Enterprise?\n\nYour settings will stay in the backup." :
                    "Roll back to version "+inventory.Previous+" and its settings?\n\nYour current settings will stay in the backup.";
                if (MessageBox.Show(this,ask+"\n\n"+root,"Work Issues",MessageBoxButtons.YesNo,
                    MessageBoxIcon.Question,MessageBoxDefaultButton.Button2)!=DialogResult.Yes) return;
            }
            SetBusy(true);
            headline.Text="Checking and applying files…";
            copy.Text="Wait until setup finishes before opening LARP.";
            try
            {
                string outcome=await Task.Run(()=>{
                    var selected=new Runner(root);
                    if (!String.Equals(selected.Destination,inventory.Destination,StringComparison.OrdinalIgnoreCase))
                        throw new IOException("The plugin folder changed. Check the new destination before continuing.");
                    return new Manager(selected,release).Execute(action,settings);
                });
                lastResult=outcome+"\r\n\r\n";
                string[] words=outcome.Split(new[]{" Change history"," History"," Settings"," Previous build"},
                    StringSplitOptions.None);
                await RefreshState(words[0]);
            }
            catch (Exception e)
            {
                lastResult=e.Message+"\r\n\r\n";
                await RefreshState();
                MessageBox.Show(this,e.Message,"Work Issues",MessageBoxButtons.OK,MessageBoxIcon.Warning);
            }
        }
    }
}
