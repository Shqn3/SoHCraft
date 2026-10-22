// Test helper: stands in for prismlauncher.exe and records its argv as UTF-8 JSON beside itself.
#include <windows.h>
#include <shellapi.h>
#include <fstream>
#include <filesystem>
#include <string>
#include <nlohmann/json.hpp>
int main() {
    int argc = 0; wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    auto utf8 = [](const wchar_t* w) { int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
        std::string s(n - 1, '\0'); WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr); return s; };
    nlohmann::json out = nlohmann::json::array();
    for (int i = 0; i < argc; ++i) out.push_back(utf8(argv[i]));
    wchar_t self[MAX_PATH]; GetModuleFileNameW(nullptr, self, MAX_PATH);
    std::wstring dir(self); dir = dir.substr(0, dir.find_last_of(L'\\'));
    std::ofstream(std::filesystem::path(dir + L"\\captured-args.json")) << out.dump();
}
