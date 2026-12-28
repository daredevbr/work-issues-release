using System;
using System.Collections.Generic;
using System.Globalization;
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
                    throw new InvalidDataException("Falta um argumento.");
                string value=args[n+1];
                ActionName parsed;
                if (args[n]=="--runner" && root==null) root=value;
                else if (args[n]=="--settings-from" && preferences==null) preferences=value;
                else if (args[n]=="--action" && !action.HasValue &&
                         Enum.TryParse(value,true,out parsed) && Enum.IsDefined(typeof(ActionName),parsed) &&
                         String.Equals(parsed.ToString(),value,StringComparison.OrdinalIgnoreCase))
                    action=parsed;
                else throw new InvalidDataException("Argumento inválido ou repetido. Use --action Status, Check, Install, Update, Repair, Rollback, Remove, Recover ou RestoreSettings. Use --runner para indicar a raiz do VODKA ou a pasta do LARP (raiz ou bin).");
            }
            if (preferences!=null && action!=ActionName.Install && action!=ActionName.RestoreSettings)
                throw new InvalidDataException("Use --settings-from com --action Install ou RestoreSettings.");
            if (root==null && action.HasValue)
            {
                if (action!=ActionName.Status && action!=ActionName.Check)
                    throw new InvalidDataException("Informe --runner com a pasta do LARP ou VODKA antes de alterar arquivos.");
                root=Layout.DefaultRunner;
            }
            return action;
        }

        // Only even positions name options. In particular "--lang" is a valid
        // literal file or directory name when it is the value of another option.
        internal static string[] LanguageArgs(string[] args, ref bool? portuguese)
        {
            var rest=new List<string>();
            for (int n=0;n<args.Length;n+=2)
            {
                if (args[n]!="--lang")
                {
                    rest.Add(args[n]);
                    if (n+1<args.Length) rest.Add(args[n+1]);
                    continue;
                }
                string value=n+1<args.Length ? args[n+1] : "";
                if (portuguese==null && String.Equals(value,"en",StringComparison.OrdinalIgnoreCase))
                    portuguese=false;
                else if (portuguese==null && String.Equals(value,"pt-BR",StringComparison.OrdinalIgnoreCase))
                    portuguese=true;
                else throw new InvalidDataException("Use --lang en ou --lang pt-BR uma única vez.");
            }
            return rest.ToArray();
        }

        [STAThread]
        private static int Main(string[] args)
        {
            bool? portuguese=null;
            bool gui=args.Length==0;
            try
            {
                args=LanguageArgs(args,ref portuguese);
                if (args.Length==2 && args[0]=="--export-source")
                {
                    var source=Release.Embedded();
                    source.ExportSource(args[1]);
                    Print(Console.OpenStandardOutput(),source.SourceName+"  "+source.Meta.source_sha256);
                    return 0;
                }
                string root,preferences;
                var action=Parse(args,out root,out preferences);
                gui=!action.HasValue;
                var release=Release.Embedded();
                if (action.HasValue)
                {
                    var manager=new Manager(new Runner(root),release);
                    string result=manager.Execute(action.Value,preferences);
                    Print(Console.OpenStandardOutput(),portuguese.HasValue ? SetupText.Message(result,portuguese.Value) : result);
                    return 0;
                }
                Application.EnableVisualStyles();
                Application.SetCompatibleTextRenderingDefault(false);
                Application.Run(new Window(root,release,0,portuguese));
                return 0;
            }
            catch (Exception error)
            {
                if (gui)
                {
                    bool pt=portuguese ?? SetupText.ForSystem(CultureInfo.CurrentUICulture);
                    SetupDialogs.Warn(null,SetupText.Message(SetupText.Failure(error),pt),pt);
                }
                else
                {
                    // Old invocations, including file-system errors, keep the original text.
                    string message=portuguese.HasValue ? SetupText.Message(SetupText.Failure(error),portuguese.Value) : error.Message;
                    if (portuguese==null && error.Message.StartsWith("Use --lang ",StringComparison.Ordinal))
                        message+="\r\n"+SetupText.Message(error.Message,false);
                    Print(Console.OpenStandardError(),message);
                }
                return 1;
            }
        }
        private static void Print(Stream handle,string text)
        {
            using (var writer=new StreamWriter(handle,Codec.Utf8)) writer.WriteLine(text);
        }
    }
}
