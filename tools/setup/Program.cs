using System;
using System.IO;
using System.Windows.Forms;

// Roslyn is invoked directly, without an SDK project to emit this attribute.
// Keep .NET's path handling on the declared framework for both the GUI and CLI.
[assembly: System.Runtime.Versioning.TargetFramework(".NETFramework,Version=v4.8")]

namespace WorkIssues.Setup
{
    internal static class Program
    {
        // Parse once, before selecting a runner. Enum.TryParse also accepts
        // arbitrary numbers. Each action must be one of the public names.
        internal static ActionName? Parse(string[] args,out string root,out string preferences)
        {
            root=null;
            preferences=null;
            ActionName? action=null;
            for (int n=0;n<args.Length;n+=2)
            {
                if (n+1==args.Length || String.IsNullOrWhiteSpace(args[n+1]))
                    throw new InvalidDataException("Missing argument.");
                string value=args[n+1];
                ActionName parsed;
                if (args[n]=="--runner" && root==null) root=value;
                else if (args[n]=="--settings-from" && preferences==null) preferences=value;
                else if (args[n]=="--action" && !action.HasValue &&
                         Enum.TryParse(value,true,out parsed) && Enum.IsDefined(typeof(ActionName),parsed) &&
                         String.Equals(parsed.ToString(),value,StringComparison.OrdinalIgnoreCase))
                    action=parsed;
                else throw new InvalidDataException("Invalid or repeated option. Use --action Status, Check, Install, Update, Repair, Rollback, Remove, Recover or RestoreSettings. Use --runner to select the LARP folder or its bin folder.");
            }
            if (preferences!=null && action!=ActionName.Install && action!=ActionName.RestoreSettings)
                throw new InvalidDataException("Use --settings-from with --action Install or RestoreSettings.");
            if (root==null) root=Layout.DefaultRunner;
            return action;
        }

        [STAThread]
        private static int Main(string[] args)
        {
            try
            {
                if (args.Length==2 && args[0]=="--export-source")
                {
                    var source=Release.Embedded();
                    source.ExportSource(args[1]);
                    Print(Console.OpenStandardOutput(),source.SourceName+"  "+source.Meta.source_sha256);
                    return 0;
                }
                string root,preferences;
                var action=Parse(args,out root,out preferences);
                var release=Release.Embedded();
                if (action.HasValue)
                {
                    var manager=new Manager(new Runner(root),release);
                    Print(Console.OpenStandardOutput(),manager.Execute(action.Value,preferences));
                    return 0;
                }
                Application.EnableVisualStyles();
                Application.SetCompatibleTextRenderingDefault(false);
                Application.Run(new Window(root,release));
                return 0;
            }
            catch (Exception error)
            {
                if (args.Length==0)
                    MessageBox.Show(error.Message,"Work Issues",MessageBoxButtons.OK,MessageBoxIcon.Error);
                else Print(Console.OpenStandardError(),error.Message);
                return 1;
            }
        }
        private static void Print(Stream handle,string text)
        {
            using (var writer=new StreamWriter(handle,Codec.Utf8)) writer.WriteLine(text);
        }
    }
}
