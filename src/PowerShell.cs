// The binary cmdlet supplies shell arguments and returns one string to the pipeline.
// The x64 assembly library collects and formats the entire report.
using System;
using System.Diagnostics;
using System.Management.Automation;
using System.Reflection;
using System.Runtime.InteropServices;

[assembly: AssemblyVersion("1.2.0.0")]

namespace AsmFetch
{
    public static class Report
    {
        const int Capacity = 8192;
        [ThreadStatic] static char[] storage;

        [DefaultDllImportSearchPaths(DllImportSearchPath.AssemblyDirectory | DllImportSearchPath.System32)]
        [DllImport("AsmFetchCore.dll", ExactSpelling = true)]
        static extern unsafe uint AsmFetchW(uint flags, char* output, uint capacity, uint columns);

        internal static unsafe string Read(uint flags, uint width)
        {
            if (storage == null) storage = new char[Capacity];
            fixed (char* buffer = storage)
            {
                uint length = AsmFetchW(flags, buffer, Capacity, width);
                if (length < 2 || length >= Capacity)
                    throw new InvalidOperationException("Invalid asmfetch report length.");
                // PowerShell supplies its own final newline.
                return new string(buffer, 0, (int)length - 2);
            }
        }

        // Direct, plain-text calls for scripts and custom prompts.
        public static string Full()  { return Read(2, 0); }
        public static string Fast()  { return Read(3, 0); }
        public static string Fresh() { return Read(258, 0); }
    }

    [Cmdlet(VerbsCommon.Get, "AsmFetch")]
    [Alias("asmfetch")]
    [OutputType(typeof(string))]
    public sealed class GetAsmFetch : PSCmdlet
    {
        [Parameter, Alias("f")] public SwitchParameter Fast { get; set; }
        [Parameter, Alias("p")] public SwitchParameter Plain { get; set; }
        [Parameter] public SwitchParameter Color { get; set; }
        [Parameter, Alias("no-color")] public SwitchParameter NoColor { get; set; }
        [Parameter, Alias("no-logo")] public SwitchParameter NoLogo { get; set; }
        [Parameter] public SwitchParameter Refresh { get; set; }
        [Parameter, Alias("v")] public SwitchParameter Version { get; set; }
        [Parameter] public SwitchParameter Bench { get; set; }
        [Parameter, Alias("h")] public SwitchParameter Help { get; set; }
        [Parameter(ValueFromRemainingArguments = true)]
        public string[] Options { get; set; }

        // PowerShell tokenizes the executable's long switches as strings.
        void ParseLongOptions()
        {
            foreach (string option in Options)
                switch (option)
                {
                    case "--fast": Fast = true; break;
                    case "--plain": Plain = true; break;
                    case "--no-logo": NoLogo = true; break;
                    case "--no-color": NoColor = true; break;
                    case "--color": Color = true; break;
                    case "--refresh": Refresh = true; break;
                    case "--version": Version = true; break;
                    case "--bench": Bench = true; break;
                    case "--help": case "/?": Help = true; break;
                    default: throw new ArgumentException("Invalid option. Try asmfetch -Help.");
                }
        }

        protected override void EndProcessing()
        {
            if (Options != null) ParseLongOptions();
            if (Help)
            {
                WriteObject("asmfetch [-Fast] [-Plain] [-Refresh] [-Color] [-NoLogo] [-NoColor]\r\n" +
                            "         [-Bench] [-Version] [-Help]\r\n" +
                            "Use -Refresh to reread hardware details. Live usage is always updated.");
                return;
            }
            if (Version) { WriteObject(Report.Read(128, 0)); return; }
            uint flags = Fast ? 1u : 0u;
            uint width = 100;
            if (Refresh) flags |= 256;
            if (Plain || (!Color && (Console.IsOutputRedirected || MyInvocation.PipelineLength > 1)))
                flags |= 2;
            else
            {
                if (NoLogo) flags |= 4;
                if (!NoColor && (Color || (String.IsNullOrEmpty(Environment.GetEnvironmentVariable("NO_COLOR"))
                                          && Host.UI.SupportsVirtualTerminal)))
                    flags |= 16;
                if (!Console.IsOutputRedirected)
                {
                    try { width = (uint)Console.WindowWidth; }
                    catch (System.IO.IOException) { }
                }
            }
            if (!Bench)
            {
                WriteObject(Report.Read(flags, width));
                return;
            }
            const int count = 512;
            Report.Read(flags, width);
            long start = Stopwatch.GetTimestamp();
            for (int i = 0; i < count; i++) Report.Read(flags, width);
            double ns = (Stopwatch.GetTimestamp() - start) * (1e9 / count) / Stopwatch.Frequency;
            WriteObject(String.Format("asmfetch  {0}  {1:F0} ns/report  (mean of 512 in-process calls, excludes cmdlet and output)",
                Fast ? "fast" : "full", ns));
        }
    }
}
