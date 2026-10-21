#include "AutoLauncher.h"
#include <cassert>
#include <iostream>
#include <chrono>
#include <thread>
using namespace sohcraft::launch;
int main(int argc,char** argv) {
    assert(Quote(L"")==L"\"\"");assert(Quote(L"two words")==L"\"two words\"");
    assert(Quote(L"a\"b")==L"\"a\\\"b\"");assert(Quote(L"C:\\folder\\")==L"\"C:\\folder\\\\\"");
    assert(argc==2);fs::path dir=fs::absolute(fs::u8path(argv[1]));
    fs::create_directories(dir/L"instances/SoHCraft");
    std::ofstream(dir/L"instances/SoHCraft/instance.cfg")<<"[General]\nInstanceType=OneSix\n";
    std::ofstream(dir/L"prismlauncher.cfg")<<"[General]\nInstanceDir=instances\n";
    nlohmann::json config={{"enabled",true},{"launcher","Prism fake.exe"},{"dataDirectory","."},{"instance","SoHCraft"},{"profile","A name with \"quotes\" & symbols"}};
    std::ofstream(dir/L"sohcraft-launch.json")<<config.dump();
    auto s=Read(dir);assert(s.enabled && s.launcher==dir/L"Prism fake.exe");
    assert(File(InstancePath(s)/L"instance.cfg"));
    auto args=Arguments(s);assert(args.size()==6 && args[0]==L"--dir" && args[3]==L"SoHCraft");
    // Real CreateProcessW round trip through the same Windows parsing used by Prism/Qt.
    auto pid=Start(s.launcher,args);HANDLE process=::OpenProcess(SYNCHRONIZE,FALSE,pid);
    if(process) {::WaitForSingleObject(process,5000);::CloseHandle(process);}
    for(unsigned i=0;i<50 && !File(dir/L"captured-args.json");++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    std::ifstream report(dir/L"captured-args.json");auto got=nlohmann::json::parse(report);
    for(size_t i=0;i<args.size();++i) assert(got[i+1].get<std::string>()==Utf8(fs::path(args[i])));
    s.instance="../wrong";bool rejected=false;try {InstancePath(s);}catch(...) {rejected=true;}assert(rejected);
    config["enabled"]=false;std::ofstream(dir/L"sohcraft-launch.json")<<config.dump();assert(!Read(dir).enabled);
    std::cout<<"PASS: Windows quoting, executable/root paths, instance validation, profile arguments, disabled config, real process argument round trip\n";
}
