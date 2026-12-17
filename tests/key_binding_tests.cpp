#include "KeyBindings.h"
#include <cassert>
#include <iostream>
using namespace sohcraft;
int main() {
    // Minecraft's default SoHCraft keys (SDL scancodes) match SoH's original Win32 keys.
    assert(SdlScancodeToVk(10)=='G' && SdlScancodeToVk(13)=='J');
    assert(SdlScancodeToVk(65)==vk::F8 && SdlScancodeToVk(67)==vk::F10);
    assert(SdlScancodeToVk(4)=='A' && SdlScancodeToVk(29)=='Z');
    assert(SdlScancodeToVk(30)=='1' && SdlScancodeToVk(38)=='9' && SdlScancodeToVk(39)=='0');
    assert(SdlScancodeToVk(44)==vk::Space && SdlScancodeToVk(40)==vk::Return && SdlScancodeToVk(88)==vk::Return);
    assert(SdlScancodeToVk(225)==vk::LShift && SdlScancodeToVk(230)==vk::RMenu);
    assert(SdlScancodeToVk(98)==vk::Numpad0 && SdlScancodeToVk(89)==vk::Numpad0+1 && SdlScancodeToVk(97)==vk::Numpad0+9);
    assert(SdlScancodeToVk(0)==0 && SdlScancodeToVk(-1)==0 && SdlScancodeToVk(500)==0);
    assert(BindingToVk((1u<<16)|4)==vk::XButton1 && BindingToVk((1u<<16)|3)==vk::RButton);
    assert(BindingToVk(proto::kKeyUnbound)==0 && BindingToVk((7u<<16)|10)==0);

    NativeKeyBindings keys;
    assert(keys.Get(proto::kKeyInteract)=='G' && keys.Get(proto::kKeyInventory)=='J');
    assert(keys.Get(proto::kKeyToggleControl)==vk::F8 && keys.Get(proto::kKeyMinecraftMenu)==vk::F10);
    assert(!keys.Apply(proto::kKeyInteract,10));          // unchanged
    assert(keys.Apply(proto::kKeyInteract,9) && keys.Get(proto::kKeyInteract)=='F');
    assert(keys.Apply(proto::kKeyInventory,(1u<<16)|5) && keys.Get(proto::kKeyInventory)==vk::XButton2);
    assert(!keys.Apply(proto::kKeyToggleControl,0x1FF) && keys.Get(proto::kKeyToggleControl)==vk::F8); // unknown key ignored
    assert(keys.Apply(proto::kKeyMinecraftMenu,proto::kKeyUnbound) && keys.Get(proto::kKeyMinecraftMenu)==0);
    assert(!keys.Apply(proto::kKeyActionCount,10) && keys.Get(proto::kKeyActionCount)==0);
    std::cout<<"PASS: Minecraft key mappings (keyboard and mouse) translate to SoH's polled keys; defaults match the original controls; unknown keys never strand a control\n";
}
