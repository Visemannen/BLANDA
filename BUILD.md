# Build BLANDA 2.0 for Windows x64

The instrument is built with CMake 3.22 or later, a Windows SDK and a C++20 compiler. The tested toolchain is Visual Studio 2026 Build Tools with Desktop development with C++. The manifest helper uses C++17 for Windows UTF-8 paths.

## Quick build

Install the tools above and the Microsoft WebView2 SDK first. Run the following in a PowerShell terminal in the repository root. The example uses the NuGet CLI to put the SDK in a local build directory.

~~~powershell
nuget install Microsoft.Web.WebView2 -Version 1.0.3485.44 -OutputDirectory build/packages -Source https://api.nuget.org/v3/index.json
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 "-DJUCE_WEBVIEW2_PACKAGE_LOCATION:PATH=$PWD/build/packages"
cmake --build build --config Release --parallel 1
ctest --test-dir build -C Release --output-on-failure
~~~

If you already have this SDK installed, point JUCE_WEBVIEW2_PACKAGE_LOCATION to the parent directory of the extracted Microsoft.Web.WebView2.1.0.3485.44 package. The SDK and the WebView2 Runtime are separate. See [the user guide](README.md) for runtime requirements.

Look under build/BLANDA_artefacts/Release for Standalone/BLANDA.exe and VST3/BLANDA.vst3. Keep the entire bundle including its Resources directory. The two CTest cases run without a sound device or a DAW. Do not register older development builds alongside this one.

## Interface

The generated interface is included in ui/dist. To change it, edit ui/index.html, ui/src/console.js and ui/src/console.css. Run npm ci and npm run build from ui with a Node version supported by Vite 8, then repeat the CMake steps above. Reconfiguration updates the hashed asset filenames. No hosted application is needed.

## External sources and reproducibility

- [JUCE 8.0.0 source](https://codeload.github.com/juce-framework/JUCE/zip/refs/tags/8.0.0) under the AGPLv3 option. To build offline use FETCHCONTENT_SOURCE_DIR_JUCE pointing to its extracted root. The build applies the seed precision and Windows CRT compatibility changes in ExactSeeds.cmake to generated translation units. No shared JUCE checkout is edited.
- [Steinberg VST® 3.8.0 SDK source as included in JUCE 8.0.11](https://codeload.github.com/juce-framework/JUCE/zip/refs/tags/8.0.11). Only modules/juce_audio_processors_headless/format_types/VST3_SDK is used from this archive. Point BLANDA_VST3_SDK there to build offline. The older SDK bundled with JUCE 8.0.0 is excluded. Both ZIP hashes are pinned in CMakeLists.txt. Tests/manifest.cpp reads the plug-in factory to generate metadata. VST is a registered trademark of Steinberg Media Technologies GmbH.
- [Microsoft.Web.WebView2 1.0.3485.44](https://www.nuget.org/packages/Microsoft.Web.WebView2/1.0.3485.44) includes the Windows SDK headers and WebView2LoaderStatic.lib. The NuGet package used for the test build has SHA-256 bc09150b179246ac90189649b13be8e6b11b3ac200e817e18df106e1f3cf489e. Microsoft distributes its Runtime separately. Before redistributing compiled builds, review the availability of corresponding source for all linked components, including the Microsoft loader.
- The [Notices folder](Notices/) collects third-party texts. It does not replace the licence of BLANDA. Keep a copy of the exact source revision and build inputs for each release.
