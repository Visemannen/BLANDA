// Copyright 2026 Wiseman. SPDX-License-Identifier: AGPL-3.0-only
// Build-time tool only. Never load a plug-in to read its version.
using System;
using System.Diagnostics;
using System.IO;
using System.Security.Cryptography;

class Prepare
{
    static int Main(string[] args)
    {
        var info = FileVersionInfo.GetVersionInfo(Path.GetFullPath("BLANDA.vst3"));
        Version version;
        if (info.CompanyName != "Wiseman" || info.ProductName != "BLANDA" ||
            !Version.TryParse(info.ProductVersion, out version) || version.Major < 2 ||
            info.ProductVersion != version.ToString()) return 1;
        string numeric = new Version(version.Major, version.Minor, Math.Max(0, version.Build),
                                     Math.Max(0, version.Revision)).ToString();
        File.WriteAllText(@"..\SetupVersion.cs",
            "[assembly: System.Reflection.AssemblyVersion(\"" + numeric + "\")]\n" +
            "[assembly: System.Reflection.AssemblyInformationalVersion(\"" + version + "\")]\n" +
            "internal static class Package { internal const string Number = \"" + version + "\"; }\n");
        File.WriteAllText(@"..\setup.generated.manifest", File.ReadAllText(args[0])
            .Replace("@NUMERIC@", numeric).Replace("@VERSION@", version.ToString()));
        using (var stream = File.OpenRead("BLANDA.vst3"))
        using (var sha = SHA256.Create())
            File.WriteAllText(@"..\plugin.sha256", BitConverter.ToString(sha.ComputeHash(stream)).Replace("-", ""));
        Console.WriteLine("BLANDA " + version + "  " + File.ReadAllText(@"..\plugin.sha256"));
        return 0;
    }
}
