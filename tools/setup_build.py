"""Build the offline Windows UI using Roslyn and the system Framework assemblies."""
import os
import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CODE = ROOT / "tools/setup"
OUT = ROOT / "out/setup"
FRAMEWORK = Path(os.environ["SystemRoot"]) / "Microsoft.NET/Framework64/v4.0.30319"
REFERENCES = ["mscorlib", "System", "System.Core", "System.Drawing", "System.Windows.Forms",
              "System.Runtime.Serialization", "System.Xml"]
SOURCES = sorted(p for p in CODE.glob("*.cs") if p.stem != "IconCompiler")


def compiler():
    sdks = subprocess.check_output(["dotnet", "--list-sdks"], text=True)
    candidates = []
    for line in sdks.splitlines():
        match = re.fullmatch(r"(\d+\.\d+\.\d+)\s+\[(.+)\]", line)
        if match:
            version, directory = match.groups()
            csc = Path(directory)/version/"Roslyn/bincore/csc.dll"
            if csc.is_file():
                candidates.append((tuple(int(i) for i in version.split(".")), csc))
    if not candidates:
        raise RuntimeError("Building the installer requires a .NET SDK with Roslyn.")
    return max(candidates)[1]


def compile_cs(output, sources, extra=()):
    flags = ["/noconfig", "/nostdlib+", "/platform:x64", "/utf8output", "/nologo", "/langversion:7.3",
             "/optimize+", "/deterministic+", "/warn:4", "/warnaserror+", "/codepage:65001",
             "/pathmap:"+str(ROOT)+"=/work-issues", "/out:"+str(output)]
    libraries = ["/reference:" + str(FRAMEWORK / (lib+".dll")) for lib in REFERENCES]
    subprocess.run(["dotnet", str(compiler()), *flags, *libraries, *extra, *map(str, sources)], check=True)


def assemble(files, meta, source):
    OUT.mkdir(parents=True, exist_ok=True)
    version=meta["version"]
    if not re.fullmatch(r"\d+\.\d+\.\d+",version):
        raise ValueError("Invalid version")
    ico=OUT/"WorkIssues.ico"
    maker=OUT/"make-icon.exe"
    compile_cs(maker,[CODE/"Appearance.cs", CODE/"IconCompiler.cs"],["/target:exe","/nowarn:0649"])
    subprocess.run([str(maker),str(ico)],check=True)
    info=OUT/"Version.g.cs"
    info.write_text(
        'using System.Reflection;\n'
        '[assembly: AssemblyTitle("Work Issues")]\n'
        '[assembly: AssemblyProduct("Work Issues")]\n'
        '[assembly: AssemblyDescription("Work Issues setup for VODKA")]\n'
        f'[assembly: AssemblyVersion("{version}.0")]\n'
        f'[assembly: AssemblyFileVersion("{version}.0")]\n',encoding="utf-8")
    resources={
        "wi.manifest": files["manifest.json"],
        "wi.source": source,
        "wi.guide":files["GUIDE.md"],
        "wi.notice": files["NOTICE.md"],
        "wi.license": files["LICENSE"],
        "wi.license.vise": files["licenses/VISE-MIT.txt"] + b"\n\n" + files["licenses/ViceHook-MIT.txt"],
        "wi.license.kerosene": files["licenses/Kerosene-MIT.txt"],
    }
    for i,row in enumerate(meta["files"]):
        resources["wi.payload."+str(i)]=files["payload/"+row["path"]]
    embed=[]
    for key,content in resources.items():
        tmp=OUT/(key+".resbin")
        tmp.write_bytes(content)
        embed.append(f"/resource:{tmp},{key},private")
    exe=OUT/"WorkIssues-Setup.exe"
    compile_cs(exe,[*SOURCES,info],[
        "/target:winexe", "/win32manifest:"+str(CODE/"WorkIssues.manifest"),
        "/win32icon:"+str(ico), *embed])
    return exe.read_bytes()
