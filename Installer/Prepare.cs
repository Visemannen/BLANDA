// Copyright 2026 Wiseman. SPDX-License-Identifier: AGPL-3.0-only
// Build-time tool only. Never load a plug-in to read its version.
using System;
using System.Diagnostics;
using System.IO;
using System.Drawing;
using System.Security.Cryptography;

class Prepare
{
    // Keep the full credit specific to setup. The instrument has its own notices.
    const string SetupCopyright = "Copyright \u00A9 2026 Shaun Wiseman";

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
            "[assembly: System.Reflection.AssemblyCopyright(\"" + SetupCopyright + "\")]\n" +
            "[assembly: System.Reflection.AssemblyVersion(\"" + numeric + "\")]\n" +
            "[assembly: System.Reflection.AssemblyInformationalVersion(\"" + version + "\")]\n" +
            "internal static class Package { internal const string Number = \"" + version + "\"; }\n", System.Text.Encoding.UTF8);
        File.WriteAllText(@"..\setup.generated.manifest", File.ReadAllText(args[0])
            .Replace("@NUMERIC@", numeric).Replace("@VERSION@", version.ToString()));
        using (var stream = File.OpenRead("BLANDA.vst3"))
        using (var sha = SHA256.Create())
            File.WriteAllText(@"..\plugin.sha256", BitConverter.ToString(sha.ComputeHash(stream)).Replace("-", ""));
        File.WriteAllText(@"..\Version.iss",
            "#define SetupCopyright \"" + SetupCopyright + "\"\r\n" +
            "#define BlandaVersion \"" + version + "\"\r\n#define FileVersion \"" + numeric +
            "\"\r\n#define ModuleHash \"" + File.ReadAllText(@"..\plugin.sha256") + "\"\r\n", System.Text.Encoding.UTF8);
        string notices = File.ReadAllText(@"..\BLANDAnotices.txt");
        string title = "BLANDA " + version + "   |   ";
        string credit = title + "Copyright 2026 Wiseman";
        int pos = notices.IndexOf(credit, StringComparison.Ordinal);
        if (pos < 0 || pos != notices.LastIndexOf(credit, StringComparison.Ordinal))
            throw new InvalidDataException("Expected one BLANDA copyright line in the notices.");
        notices = notices.Remove(pos, credit.Length).Insert(pos, title + SetupCopyright);
        File.WriteAllText(@"..\Notices.txt", notices, System.Text.Encoding.UTF8);
        using (var logo = new Bitmap(220, 220))
        using (var g = Graphics.FromImage(logo))
        using (var font = new Font("Georgia", 145, FontStyle.Bold, GraphicsUnit.Pixel))
        using (var ink = new SolidBrush(Color.FromArgb(255, 201, 133)))
        using (var centre = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center })
        {
            g.Clear(Color.FromArgb(32, 30, 27));
            g.TextRenderingHint = System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
            g.DrawString("B", font, ink, new RectangleF(0, 0, 220, 215), centre);
            logo.Save(@"..\Blanda.png", System.Drawing.Imaging.ImageFormat.Png);
        }
        Console.WriteLine("BLANDA " + version + "  " + File.ReadAllText(@"..\plugin.sha256"));
        return 0;
    }
}
