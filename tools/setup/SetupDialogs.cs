using System;
using System.Drawing;
using System.Windows.Forms;

namespace WorkIssues.Setup
{
    // Windows message boxes localize the answers using the desktop language.
    // Keep both the question and its possible answers in the selected language.
    internal sealed class SetupDialogs : Form
    {
        private readonly float scale;
        private int D(int value) => (int)Math.Round(value*scale);
        private Font Face(float size,bool bold=false) => new Font(bold?"Segoe UI Semibold":"Segoe UI",
            size*scale,FontStyle.Regular,GraphicsUnit.Pixel);

        internal SetupDialogs(Form owner,string text,bool pt,bool question,bool allowCancel,float scaleForTest=0)
        {
            using (var g=CreateGraphics()) scale=scaleForTest>0 ? scaleForTest : g.DpiX/96f;
            Text="Work Issues  •  "+(question ? (pt?"Confirmação":"Confirmation") : (pt?"Aviso":"Notice"));
            if (owner!=null) Icon=owner.Icon;
            AutoScaleMode=AutoScaleMode.None;
            StartPosition=owner==null ? FormStartPosition.CenterScreen : FormStartPosition.CenterParent;
            FormBorderStyle=FormBorderStyle.FixedDialog;
            ShowInTaskbar=owner==null;
            MinimizeBox=MaximizeBox=false;
            BackColor=Palette.Background;
            ForeColor=Palette.Bright;
            var area=Screen.FromControl(owner ?? this).WorkingArea;
            int width=scaleForTest>0 ? D(556) : Math.Min(D(556),area.Width-40);
            int height=scaleForTest>0 ? D(300) : Math.Min(D(300),area.Height-70);
            ClientSize=new Size(width,height);
            var body=new TextBox {
                ReadOnly=true,Multiline=true,TabStop=false,WordWrap=true,
                BackColor=Palette.Background,BorderStyle=BorderStyle.None,ForeColor=Palette.Bright,Font=Face(16),
                Bounds=new Rectangle(D(24),D(22),width-D(42),height-D(108)),
                Text=text.Replace("\r\n","\n").Replace("\n","\r\n")
            };
            var textSize=TextRenderer.MeasureText(body.Text,body.Font,new Size(body.Width-8,Int32.MaxValue),
                TextFormatFlags.NoPrefix|TextFormatFlags.WordBreak|TextFormatFlags.TextBoxControl);
            if (textSize.Height>body.Height-4) body.ScrollBars=ScrollBars.Vertical;
            Controls.Add(body);
            int count=question ? (allowCancel?3:2) : 1;
            int size=Math.Min(D(122),(width-D(48)-(count-1)*D(10))/count);
            int x=width-D(24)-count*size-(count-1)*D(10);
            if (question)
            {
                var yes=Choice(pt?"Sim":"Yes",DialogResult.Yes,x,size);
                var no=Choice(pt?"Não":"No",DialogResult.No,x+size+D(10),size);
                // Import defaults to Yes. Destructive operations default to No.
                AcceptButton=allowCancel?yes:no;
                CancelButton=allowCancel
                    ? Choice(pt?"Cancelar":"Cancel",DialogResult.Cancel,x+2*(size+D(10)),size) : no;
            }
            else
            {
                var close=Choice(pt?"Fechar":"Close",DialogResult.OK,x,size);
                AcceptButton=CancelButton=close;
            }
            var initial=(SetupButton)AcceptButton;
            initial.Primary=true;
            ActiveControl=initial;
        }

        private SetupButton Choice(string caption,DialogResult result,int x,int width)
        {
            var button=new SetupButton { Text=caption,DialogResult=result,Font=Face(15,true),
                Bounds=new Rectangle(x,ClientSize.Height-D(65),width,D(42)) };
            Controls.Add(button);
            return button;
        }

        internal static DialogResult Ask(Form owner,string text,bool pt,bool allowCancel=false)
        {
            using (var prompt=new SetupDialogs(owner,text,pt,true,allowCancel))
                return prompt.ShowDialog(owner);
        }
        internal static void Warn(Form owner,string text,bool pt)
        {
            using (var prompt=new SetupDialogs(owner,text,pt,false,false))
                prompt.ShowDialog(owner);
        }
    }
}
