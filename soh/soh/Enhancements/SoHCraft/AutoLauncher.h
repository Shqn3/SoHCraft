#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <algorithm>

namespace sohcraft {
namespace launch {
namespace fs=std::filesystem;

inline std::wstring Quote(const std::wstring& value) {
    // Windows CRT argument quoting; never send launch arguments through a shell.
    std::wstring result=L"\"";unsigned slashes=0;
    for(auto c:value) {
        if(c==L'\\') { ++slashes;continue; }
        result.append(slashes*(c==L'"'?2:1),L'\\');slashes=0;
        if(c==L'"') result+=L'\\';
        result+=c;
    }
    result.append(slashes*2,L'\\');result+=L'"';return result;
}
inline std::wstring Command(const fs::path& executable,const std::vector<std::wstring>& args) {
    std::wstring result=Quote(executable.wstring());
    for(auto& arg:args) result+=L" "+Quote(arg);
    return result;
}
inline std::wstring Wide(const std::string& value) { return fs::u8path(value).wstring(); }
inline std::string Utf8(const fs::path& path) {
    auto s=path.u8string();return {reinterpret_cast<const char*>(s.data()),s.size()};
}
inline fs::path Environment(const wchar_t* name) {
    DWORD n=::GetEnvironmentVariableW(name,nullptr,0);if(!n) return {};
    std::wstring value(n,L'\0');::GetEnvironmentVariableW(name,value.data(),n);value.resize(n-1);return fs::path(value);
}
inline fs::path GameDirectory() {
    std::wstring exe(32768,L'\0');DWORD n=::GetModuleFileNameW(nullptr,exe.data(),DWORD(exe.size()));
    if(!n || n==exe.size()) return fs::current_path();exe.resize(n);return fs::path(exe).parent_path();
}
inline std::string IniValue(const fs::path& file,const std::string& key,const std::string& fallback) {
    std::ifstream stream(file);std::string line;bool general=false;
    while(std::getline(stream,line)) {
        if(!line.empty() && line.back()=='\r') line.pop_back();
        if(line.starts_with('[')) { general=line=="[General]";continue; }
        if(general && line.starts_with(key+"=")) return line.substr(key.size()+1);
    }
    return fallback;
}
inline bool File(const fs::path& path) { std::error_code ec;return !path.empty() && fs::is_regular_file(path,ec); }
inline fs::path FindPrism() {
    auto local=Environment(L"LOCALAPPDATA"),program=Environment(L"ProgramFiles");
    for(auto path:{local/L"Programs/PrismLauncher/prismlauncher.exe",program/L"PrismLauncher/prismlauncher.exe",
                  program/L"Prism Launcher/prismlauncher.exe",GameDirectory()/L"Prism/prismlauncher.exe"})
        if(File(path)) return path;
    std::wstring path(32768,L'\0');DWORD n=::SearchPathW(nullptr,L"prismlauncher.exe",nullptr,DWORD(path.size()),path.data(),nullptr);
    if(n && n<path.size()) {path.resize(n);return fs::path(path);}return {};
}
struct Settings {
    bool enabled=true;
    fs::path launcher,dataDirectory;
    std::string instance="SoHCraft",profile;
};
inline Settings Read(const fs::path& directory) {
    Settings s;auto file=directory/L"sohcraft-launch.json";
    if(File(file)) {
        std::ifstream stream(file);auto j=nlohmann::json::parse(stream);
        s.enabled=j.value("enabled",true);s.launcher=fs::u8path(j.value("launcher",std::string{}));
        s.dataDirectory=fs::u8path(j.value("dataDirectory",std::string{}));
        s.instance=j.value("instance",std::string("SoHCraft"));s.profile=j.value("profile",std::string{});
    }
    if(s.launcher.empty()) s.launcher=FindPrism();
    else if(s.launcher.is_relative()) s.launcher=directory/s.launcher;
    if(s.dataDirectory.empty()) {
        auto portable=s.launcher.parent_path();
        s.dataDirectory=File(portable/L"portable.txt") || File(portable/L"prismlauncher.cfg") ? portable : Environment(L"APPDATA")/L"PrismLauncher";
    } else if(s.dataDirectory.is_relative()) s.dataDirectory=directory/s.dataDirectory;
    return s;
}
inline fs::path InstancePath(const Settings& s) {
    if(s.instance.empty() || s.instance=="." || s.instance==".." || s.instance.find_first_of("/\\\r\n")!=std::string::npos)
        throw std::runtime_error("Set instance to the Prism instance folder name");
    auto base=fs::u8path(IniValue(s.dataDirectory/L"prismlauncher.cfg","InstanceDir","instances"));
    if(base.is_relative()) base=s.dataDirectory/base;
    return base/fs::u8path(s.instance);
}
inline std::vector<std::wstring> Arguments(const Settings& s) {
    std::vector<std::wstring> args={L"--dir",s.dataDirectory.wstring(),L"--launch",Wide(s.instance)};
    if(!s.profile.empty()) {args.push_back(L"--profile");args.push_back(Wide(s.profile));}return args;
}
inline DWORD Start(const fs::path& executable,const std::vector<std::wstring>& args) {
    auto command=Command(executable,args);STARTUPINFOW startup{};startup.cb=sizeof(startup);PROCESS_INFORMATION child{};
    // Prism is a GUI program. No terminal, inherited handles, password or token arguments.
    if(!::CreateProcessW(executable.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,
                         executable.parent_path().c_str(),&startup,&child))
        throw std::runtime_error("Windows could not start Prism (error "+std::to_string(::GetLastError())+")");
    ::CloseHandle(child.hThread);::CloseHandle(child.hProcess);return child.dwProcessId;
}
}

class AutoLauncher {
public:
    void Begin() { directory=launch::GameDirectory();started=::GetTickCount64(); }
    // Scripted test runs (ocarina-coop --coop-test) must never start the player's own Prism.
    void Disable(const char* reason) { attempted=true;state=reason; }
    void Tick(bool connected) {
        if(connected) {
            if(state!="Minecraft connected") {state="Minecraft connected";Log(state);}
            attempted=true;return;
        }
        if(attempted || ::GetTickCount64()-started<2000) return;
        attempted=true;
        try {
            auto settings=launch::Read(directory);
            if(!settings.enabled) {state="Automatic Minecraft launch disabled";Log(state);return;}
            if(!launch::File(settings.launcher)) throw std::runtime_error("Prism not found; run tools/configure-prism.ps1");
            auto instance=launch::InstancePath(settings);
            if(!launch::File(instance/L"instance.cfg")) throw std::runtime_error("SoHCraft Prism instance missing; run tools/configure-prism.ps1");
            DWORD pid=launch::Start(settings.launcher,launch::Arguments(settings));
            state="Starting Minecraft in Prism; sign in there if requested";
            Log(state+" (launcher PID "+std::to_string(pid)+")");
        } catch(const std::exception& e) {state=e.what();Log(state);}
    }
    const char* Status() const {return state.c_str();}
private:
    std::filesystem::path directory;
    ULONGLONG started=0;bool attempted=false;
    std::string state="Preparing automatic Minecraft launch...";
    void Log(const std::string& text) {
        std::ofstream file(directory/L"sohcraft-launch.log",std::ios::app);file<<text<<'\n';
    }
};
}
#endif
