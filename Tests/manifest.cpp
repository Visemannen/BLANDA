// Local Windows build tool. Create the manifest from the actual VST 3.8 factory.
#include <public.sdk/source/vst/moduleinfo/moduleinfocreator.h>
#include <filesystem>
#include <fstream>
#include <string>
int wmain(int argc, wchar_t** argv)
{
    if (argc != 8 || std::wstring_view(argv[1]) != L"-create" ||
        std::wstring_view(argv[2]) != L"-version" || std::wstring_view(argv[4]) != L"-path" ||
        std::wstring_view(argv[6]) != L"-output") return 1;
    const auto path = std::filesystem::path(argv[5]).u8string();
    std::string error;
    auto module = VST3::Hosting::Module::create(std::string(path.begin(), path.end()), error);
    if (!module) { std::cerr << error << std::endl; return 2; }
    auto info = Steinberg::ModuleInfoLib::createModuleInfo(*module, false);
    info.name = "BLANDA";
    info.version = std::filesystem::path(argv[3]).string();
    if (info.classes.empty()) return 3;
    for (const auto& c : info.classes)
        if (c.name != info.name || c.version != info.version || c.sdkVersion != "VST 3.8.0") return 4;
    std::ofstream out(std::filesystem::path(argv[7]), std::ios::binary);
    Steinberg::ModuleInfoLib::outputJson(info, out);
    out.close();
    return out.fail() ? 5 : 0;
}
