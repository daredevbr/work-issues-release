using System.Drawing;
using System.Drawing.Imaging;
using System.IO;

// Build helper. The end user only receives the compiled icon in the EXE.
namespace WorkIssues.Setup
{
    internal static class IconCompiler
    {
        private static void Main(string[] args)
        {
            int[] sizes={16,24,32,48,64,128,256};
            using (var writer=new BinaryWriter(File.Create(args[0])))
            using (var buffer=new MemoryStream())
            {
                writer.Write((ushort)0);
                writer.Write((ushort)1);
                writer.Write((ushort)sizes.Length);
                int start=6+16*sizes.Length;
                foreach (int size in sizes)
                {
                    using (var image=new Bitmap(size,size))
                    using (var graphics=Graphics.FromImage(image))
                    using (var png=new MemoryStream())
                    {
                        Palette.Mark(graphics,size);
                        image.Save(png,ImageFormat.Png);
                        writer.Write((byte)size);
                        writer.Write((byte)size);
                        writer.Write((ushort)0);
                        writer.Write((ushort)1);
                        writer.Write((ushort)32);
                        writer.Write((int)png.Length);
                        writer.Write(start+(int)buffer.Length);
                        png.WriteTo(buffer);
                    }
                }
                writer.Write(buffer.ToArray());
            }
        }
    }
}
