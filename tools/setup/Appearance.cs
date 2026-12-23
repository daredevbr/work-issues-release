using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;

namespace WorkIssues.Setup
{
    internal static class Palette
    {
        internal static readonly Color Background = Color.FromArgb(20,22,31);
        internal static readonly Color Panel = Color.FromArgb(31,34,47);
        internal static readonly Color Edge = Color.FromArgb(58,62,79);
        internal static readonly Color Bright = Color.FromArgb(249,248,253);
        internal static readonly Color Muted = Color.FromArgb(190,193,211);
        internal static readonly Color Pink = Color.FromArgb(255,135,165);
        internal static readonly Color Good = Color.FromArgb(115,224,188);
        internal static readonly Color Alert = Color.FromArgb(255,207,126);

        internal static GraphicsPath Rounded(Rectangle rect, int radius)
        {
            var path = new GraphicsPath();
            int d=2*radius;
            path.AddArc(rect.X,rect.Y,d,d,180,90);
            path.AddArc(rect.Right-d,rect.Y,d,d,270,90);
            path.AddArc(rect.Right-d,rect.Bottom-d,d,d,0,90);
            path.AddArc(rect.X,rect.Bottom-d,d,d,90,90);
            path.CloseFigure();
            return path;
        }
        internal static void PaintBox(Graphics g,Rectangle bounds,int radius,Color fill,Color border)
        {
            using (var path=Rounded(bounds,radius))
            using (var brush=new SolidBrush(fill))
            using (var pen=new Pen(border))
            {
                g.FillPath(brush,path);
                g.DrawPath(pen,path);
            }
        }

        // Original briefcase mark, drawn at the requested DPI. Shared by the
        // window and the icon compiler. Does not depend on the game or fonts.
        internal static void Mark(Graphics g,int size)
        {
            var old=g.Save();
            g.SmoothingMode=SmoothingMode.AntiAlias;
            g.ScaleTransform(size/96f,size/96f);
            using (var shape=Rounded(new Rectangle(1,1,94,94),23))
            using (var gradient=new LinearGradientBrush(new Rectangle(0,0,96,96),
                Color.FromArgb(255,173,139),Color.FromArgb(251,85,144),57f))
            using (var caseShape=Rounded(new Rectangle(16,32,64,43),8))
            using (var dark=new SolidBrush(Background))
            using (var pen=new Pen(Background,6))
            using (var grip=Rounded(new Rectangle(36,22,24,20),5))
            using (var seam=new Pen(Color.FromArgb(255,149,160),3))
            using (var heart=new GraphicsPath())
            {
                g.FillPath(gradient,shape);
                g.DrawPath(pen,grip);
                g.FillPath(dark,caseShape);
                g.DrawLine(seam,16,48,37,54);
                g.DrawLine(seam,80,48,59,54);
                heart.AddBezier(48,63,25,49,42,39,48,47);
                heart.AddBezier(48,47,54,39,71,49,48,63);
                g.FillPath(Brushes.White,heart);
            }
            g.Restore(old);
        }
    }

    internal sealed class SetupButton : Button
    {
        private bool over;
        internal bool Primary, Danger;
        internal SetupButton()
        {
            FlatStyle=FlatStyle.Flat;
            FlatAppearance.BorderSize=0;
            Cursor=Cursors.Hand;
            SetStyle(ControlStyles.UserPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.AllPaintingInWmPaint,true);
        }
        protected override void OnMouseEnter(EventArgs e) { base.OnMouseEnter(e); over=true; Invalidate(); }
        protected override void OnMouseLeave(EventArgs e) { base.OnMouseLeave(e); over=false; Invalidate(); }
        protected override void OnPaint(PaintEventArgs e)
        {
            var g=e.Graphics;
            g.Clear(Parent.BackColor);
            g.SmoothingMode=SmoothingMode.AntiAlias;
            Color fill=Primary ? Palette.Pink : Palette.Panel;
            Color ink=Primary ? Palette.Background : Danger ? Palette.Pink : Palette.Bright;
            if (over && Enabled) fill=ControlPaint.Light(fill,.13f);
            if (!Enabled) {fill=Palette.Panel;ink=Color.FromArgb(143,148,166);}
            var bounds=new Rectangle(1,1,Width-3,Height-3);
            Palette.PaintBox(g,bounds,Math.Max(5,Height/5),fill,
                Focused ? Palette.Bright : Primary && Enabled ? fill : Palette.Edge);
            TextRenderer.DrawText(g,Text,Font,ClientRectangle,ink,
                TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|
                TextFormatFlags.EndEllipsis|TextFormatFlags.NoPrefix);
            if (Focused && ShowFocusCues)
                ControlPaint.DrawFocusRectangle(g,Rectangle.Inflate(ClientRectangle,-5,-5),ink,fill);
        }
    }
}
