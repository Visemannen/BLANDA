// Windows x64 Evergreen adapter, adapted by Wiseman, 2026-12-29.
// Based on webview's MIT-licensed built-in loader. See Notices/WebViewLoader.txt.
// Use only the registered stable runtime in a Windows known folder.
#include <windows.h>
#include <shlobj.h>
#include <WebView2.h>
#include <string>

namespace
{
    using CreateEnvironment = HRESULT (STDMETHODCALLTYPE*) (
        bool, int, PCWSTR, IUnknown*, ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*);

    bool elevated()
    {
        HANDLE token = nullptr;
        if (! OpenProcessToken (GetCurrentProcess(), TOKEN_QUERY, &token))
            return true;
        TOKEN_ELEVATION elevation {};
        DWORD bytes = 0;
        const auto ok = GetTokenInformation (token, TokenElevation, &elevation, sizeof elevation, &bytes);
        CloseHandle (token);
        return ! ok || elevation.TokenIsElevated != 0;
    }

    CreateEnvironment lookup (bool machine)
    {
        if (! machine && elevated())
            return nullptr;

        constexpr auto key = L"SOFTWARE\\Microsoft\\EdgeUpdate\\Clients\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}";
        wchar_t version[64] {};
        DWORD bytes = sizeof version;
        const auto flags = RRF_RT_REG_SZ | (machine ? RRF_SUBKEY_WOW6432KEY : 0);
        if (RegGetValueW (machine ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER, key, L"pv",
                          flags, nullptr, version, &bytes) != ERROR_SUCCESS)
            return nullptr;

        // Only a dotted four-part version may enter the path.
        int dots = 0, digits = 0;
        for (auto c : version)
        {
            if (c == 0) break;
            if (c >= L'0' && c <= L'9') { ++digits; continue; }
            if (c != L'.' || digits == 0) return nullptr;
            ++dots;
            digits = 0;
        }
        if (dots != 3 || digits == 0 || ! wcscmp (version, L"0.0.0.0"))
            return nullptr;

        PWSTR base = nullptr;
        if (FAILED (SHGetKnownFolderPath (machine ? FOLDERID_ProgramFilesX86 : FOLDERID_LocalAppData,
                                          0, nullptr, &base)))
            return nullptr;
        std::wstring path (base);
        CoTaskMemFree (base);
        path += L"\\Microsoft\\EdgeWebView\\Application\\";
        path += version;
        path += L"\\EBWebView\\x64\\EmbeddedBrowserWebView.dll";
        const auto module = LoadLibraryExW (path.c_str(), nullptr,
                                            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (! module) return nullptr;

        const auto entry = GetProcAddress (module, "CreateWebViewEnvironmentWithOptionsInternal");
        // COM callbacks can outlive a plug-in instance. A process pin survives
        // repeated scans and editor reopens without retaining one handle per call.
        HMODULE pinned = nullptr;
        const bool ok = entry && GetModuleHandleExW (GET_MODULE_HANDLE_EX_FLAG_PIN,
                                                       path.c_str(), &pinned);
        FreeLibrary (module);
        return ok ? reinterpret_cast<CreateEnvironment> (entry) : nullptr;
    }

    thread_local bool started = false;
}

// JUCE constructs the browser on the editor thread before its parent is shown.
bool blandaWebViewStarted() noexcept { return started; }

STDAPI CreateCoreWebView2EnvironmentWithOptions (
    PCWSTR browserFolder, PCWSTR userData, ICoreWebView2EnvironmentOptions* options,
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* handler)
{
    started = false;
    if (browserFolder || ! handler) return E_INVALIDARG;
    try
    {
        static const auto create = []
        {
            if (const auto system = lookup (true)) return system;
            return lookup (false);
        }();
        if (! create) return HRESULT_FROM_WIN32 (ERROR_MOD_NOT_FOUND);
        constexpr int installedRuntime = 0;
        const HRESULT result = create (true, installedRuntime, userData, options, handler);
        started = SUCCEEDED (result);
        return result;
    }
    catch (...) { return E_FAIL; }
}
