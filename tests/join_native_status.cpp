#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <z64.h>
#include <filesystem>
#include <iostream>
#include <thread>
#include <chrono>
int main(int argc,char**argv){
 if(argc!=4)return 2;DWORD pid=std::stoul(argv[1]);
 HANDLE process=OpenProcess(PROCESS_VM_READ|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
 wchar_t path[32768];DWORD size=32768;
 if(!process||!QueryFullProcessImageNameW(process,0,path,&size)||std::filesystem::path(path)!=std::filesystem::absolute(argv[3]))return 3;
 HANDLE modules=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,pid);MODULEENTRY32W module{};module.dwSize=sizeof(module);
 if(!Module32FirstW(modules,&module))return 4;
 uintptr_t global=std::stoull(argv[2],nullptr,16)-0x140000000ull+reinterpret_cast<uintptr_t>(module.modBaseAddr);
 auto read=[&](uintptr_t addr,void* data,size_t bytes){SIZE_T got=0;return ReadProcessMemory(process,reinterpret_cast<void*>(addr),data,bytes,&got)&&got==bytes;};
 static PlayState p{};
 for(int i=0;i<5;i++){
  uintptr_t at=0;if(read(global,&at,8)&&at&&read(at,&p,sizeof(p))){
   std::cout<<"scene="<<p.sceneNum<<" frames="<<p.gameplayFrames<<" stateframes="<<p.state.frames<<" transition="<<int(p.transitionTrigger)<<" mode="<<int(p.transitionMode)<<" type="<<int(p.transitionType)<<" cs="<<int(p.csCtx.state)<<" csframe="<<p.csCtx.frames<<" pause="<<p.pauseCtx.state<<" text="<<std::hex<<p.msgCtx.textId<<std::dec<<" msgmode="<<int(p.msgCtx.msgMode)<<" next="<<p.nextEntranceIndex<<" input="<<p.state.input[0].press.button<<std::endl;
  }
  std::this_thread::sleep_for(std::chrono::milliseconds(500));
 }
}
