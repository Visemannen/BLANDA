# Build BLANDA for Windows x64

<img src="docs/vst-compatible.png" width="94" alt="VST Compatible">

The VST® 3 instrument is built with CMake 3.22 or later, a Windows SDK and a C++20 compiler. The tested toolchain is Visual Studio 2026 Build Tools with Desktop development with C++. The manifest helper uses C++17 for Windows UTF-8 paths.

## Quick build

Install the tools above. Only two C++ headers from the Microsoft WebView2 SDK are needed. Run the following in a PowerShell terminal in the repository root. The example uses the NuGet CLI to put the SDK in a local build directory.

~~~powershell
nuget install Microsoft.Web.WebView2 -Version 1.0.3485.44 -OutputDirectory build/packages -Source https://api.nuget.org/v3/index.json
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 "-DJUCE_WEBVIEW2_PACKAGE_LOCATION:PATH=$PWD/build/packages"
cmake --build build --config Release --parallel 1
ctest --test-dir build -C Release --output-on-failure
~~~

For an existing installation, point JUCE_WEBVIEW2_PACKAGE_LOCATION to the parent directory of the extracted Microsoft.Web.WebView2.1.0.3485.44 package. The SDK and the WebView2 Runtime are separate. See [the user guide](README.md) for runtime requirements.

Look under build/BLANDA_artefacts/Release for Standalone/BLANDA.exe and VST3/BLANDA.vst3. The default build creates a standard bundle with its Resources directory. The two CTest cases run without a sound device or a DAW. Do not register older development builds alongside this one.

## Offline build

Extract BLANDA-2.0-Direct-source.zip and BLANDA-2.0-build-sources.zip side by side. From the extracted BLANDA directory, with the compiler and Windows SDK installed, run the following commands. No NuGet, Node or network access is required for this build.

~~~powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 "-DFETCHCONTENT_SOURCE_DIR_JUCE:PATH=$PWD/../BuildSources/JUCE" "-DBLANDA_VST3_SDK:PATH=$PWD/../BuildSources/VST3_SDK" "-DBLANDA_WEBVIEW_HEADERS:PATH=$PWD/../BuildSources/WebView2"
cmake --build build --config Release --parallel 1
ctest --test-dir build -C Release --output-on-failure
~~~

## Two Windows downloads

To package the installer, use Inno Setup 7 (tested with 7.1.1 x64) and the .NET Framework 4 x64 C# compiler. Set the `ISCC` environment variable to the full path of `ISCC.exe` if it is outside the default Program Files location. From the source root, run `Installer\Build-Installer.cmd build` after a successful Release build. Use a fresh Downloads directory.

`build\Downloads` contains **Install BLANDA.exe** and the identical **BLANDA.vst3** for manual installation. The release download uses the name **Install-BLANDA.exe** for the same installer. The unsigned Inno Setup wizard embeds the notices and a temporary x64 helper containing the instrument and its SHA-256 digest. The helper verifies the existing file without loading it. A digest checks the bytes and cannot identify the publisher. Windows stores the uninstaller and notices under Program Files in `Wiseman\BLANDA`.

The installer reads the version from the built module at build time. Keep the product name BLANDA, plug-in code Bl11 and filename BLANDA.vst3. Retain the SHA-256 and version of each shipped module in the Identify method in Installer/Setup.cs before building the next release. Verify those values against the release checksum list. Keep the corresponding notices hash in Installer/Checks.iss when updating the notices. Approve an older bundle only after verifying its exact module and metadata together. Setup blocks unknown rebuilds.

The setup and uninstaller share the folder checks in Installer/Checks.iss. A check of the signed-in desktop account may be incomplete if Windows cannot identify the session. Test unrelated folder links (including broken links and loops), nested copies, a linked destination and a changed backup choice after going back. Check that the installer contains the same module as the manual download.

Test the wizard on a disposable Windows system. Include fresh installation, both backup choices, cancellation, rollback, an unwritable backup folder, a locked module, conflicting copies and refusal to downgrade. Verify that changing the detected file blocks installation. Uninstall through Windows Settings, check that presets and previous backups remain and test manual restoration. Repeat with a standard account and separate administrator credentials.

Run `build\Release\CheckVST3.exe build\Downloads\BLANDA.vst3` and test plug-in discovery in the target host before distribution. Keep the matching application source, installer code, build scripts, dependency sources and checksums available alongside the downloads.

## Interface

The interface embeds the original [VST Compatible logo](https://steinbergmedia.github.io/vst3_dev_portal/resources/licensing_6.png) from Steinberg. Keep `docs/vst-compatible.png` available when rebuilding the interface. See the [usage guidelines](https://steinbergmedia.github.io/vst3_dev_portal/pages/VST%2B3%2BLicensing/Usage%2Bguidelines.html).

The generated interface is included in ui/dist. To change it, edit ui/index.html and the files in ui/src. After editing ui/src/guide.json, run node ui/sync-guide.mjs from the repository root to regenerate the README and web guide. Run node ui/sync-guide.mjs --check to verify them. Run npm ci and npm run build from ui with a Node version supported by Vite 8, then repeat the CMake steps above. The UI build also renders 129 wheel positions into ui/dist/wheel.png using render-wheel.mjs. Reconfiguration updates the hashed asset filenames. No hosted application is needed. To profile MIDI wheel playback, run build\Release\CheckVST3.exe with the absolute path to the VST3 binary followed by --wheels. This processes 4096 stereo blocks at 48 kHz without opening the editor.

## External sources and reproducibility

- [JUCE 8.0.0 source](https://codeload.github.com/juce-framework/JUCE/zip/refs/tags/8.0.0) under the AGPLv3 option. To build offline use FETCHCONTENT_SOURCE_DIR_JUCE pointing to its extracted root. The build applies the seed precision and Windows CRT compatibility changes in ExactSeeds.cmake to generated translation units. No shared JUCE checkout is edited.
- [Steinberg VST® 3.8.0 SDK source as included in JUCE 8.0.11](https://codeload.github.com/juce-framework/JUCE/zip/refs/tags/8.0.11). Only modules/juce_audio_processors_headless/format_types/VST3_SDK is used from this archive. Point BLANDA_VST3_SDK there to build offline. The older SDK bundled with JUCE 8.0.0 is excluded. Both ZIP hashes are pinned in CMakeLists.txt. Tests/manifest.cpp reads the plug-in factory to generate metadata. VST is a registered trademark of Steinberg Media Technologies GmbH.
- [Microsoft.Web.WebView2 1.0.3485.44](https://www.nuget.org/packages/Microsoft.Web.WebView2/1.0.3485.44) supplies WebView2.h and WebView2EnvironmentOptions.h. The NuGet package used for the test build has SHA-256 bc09150b179246ac90189649b13be8e6b11b3ac200e817e18df106e1f3cf489e. The Windows build uses these headers only.
- [WebView loader](Source/WebViewLoader.cpp) adapted from [webview](https://github.com/webview/webview/blob/master/core/include/webview/detail/platform/windows/webview2/loader.hh) under the [MIT licence](Notices/WebViewLoader.txt). JUCE calls this source-built factory directly. No WebView2LoaderStatic.lib, WebView2Loader.dll or Runtime is distributed. The adapter uses the internal CreateWebViewEnvironmentWithOptionsInternal entry point of the installed Evergreen Runtime. This interface can change. Test editor creation and reopening after runtime updates. Fixed-version and preview browser installations are unsupported.
- The [Notices folder](Notices/) collects third-party texts. It does not replace the licence of BLANDA. Keep the corresponding source and build inputs available alongside each binary release.

## Changes to dependencies

On 2026-12-29 Wiseman adapted the webview loader for x64 Evergreen discovery, constrained library loading, error reporting and JUCE integration. ExactSeeds.cmake applies local changes to JUCE 8.0.0 seed comparisons and Windows CRT compatibility at build time. The SDK selection and manifest helper are defined in CMakeLists.txt. Upstream files remain unchanged.
