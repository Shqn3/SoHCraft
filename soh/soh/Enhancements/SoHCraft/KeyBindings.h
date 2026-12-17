#pragma once
#include "Protocol.h"
#include <cstdint>

// SoHCraft's own controls are Minecraft key mappings (Options > Controls > Key Binds >
// SoHCraft), so players rebind them where they rebind everything else. Minecraft sends
// each binding as (type << 16) | code: type 0 is an SDL scancode, type 1 a mouse button.
// SoH polls the matching Win32 virtual key, because these keys also work while Zelda has
// control and Minecraft receives no input at all.
namespace sohcraft {
namespace vk {
// Win32 virtual-key codes, spelled out so this header compiles without <windows.h>.
inline constexpr int LButton=0x01,RButton=0x02,MButton=0x04,XButton1=0x05,XButton2=0x06;
inline constexpr int Back=0x08,Tab=0x09,Return=0x0D,Pause=0x13,Capital=0x14,Escape=0x1B,Space=0x20;
inline constexpr int Prior=0x21,Next=0x22,End=0x23,Home=0x24,Left=0x25,Up=0x26,Right=0x27,Down=0x28;
inline constexpr int Snapshot=0x2C,Insert=0x2D,Delete=0x2E,Numpad0=0x60,Multiply=0x6A,Add=0x6B;
inline constexpr int Subtract=0x6D,Decimal=0x6E,Divide=0x6F,F1=0x70,F8=0x77,F10=0x79,F13=0x7C;
inline constexpr int NumLock=0x90,Scroll=0x91,LShift=0xA0,RShift=0xA1,LControl=0xA2,RControl=0xA3;
inline constexpr int LMenu=0xA4,RMenu=0xA5,Oem1=0xBA,OemPlus=0xBB,OemComma=0xBC,OemMinus=0xBD;
inline constexpr int OemPeriod=0xBE,Oem2=0xBF,Oem3=0xC0,Oem4=0xDB,Oem5=0xDC,Oem6=0xDD,Oem7=0xDE;
}

// SDL (USB HID) scancode -> Win32 virtual key; 0 when SoH cannot poll it.
constexpr int SdlScancodeToVk(int sc) {
    if(sc>=4 && sc<=29) return 'A'+(sc-4);
    if(sc>=30 && sc<=38) return '1'+(sc-30);
    if(sc==39) return '0';
    if(sc>=58 && sc<=69) return vk::F1+(sc-58);
    if(sc>=104 && sc<=115) return vk::F13+(sc-104);
    if(sc>=89 && sc<=97) return vk::Numpad0+1+(sc-89);
    switch(sc) {
        case 40: case 88: return vk::Return;
        case 41: return vk::Escape;
        case 42: return vk::Back;
        case 43: return vk::Tab;
        case 44: return vk::Space;
        case 45: return vk::OemMinus;
        case 46: return vk::OemPlus;
        case 47: return vk::Oem4;
        case 48: return vk::Oem6;
        case 49: return vk::Oem5;
        case 51: return vk::Oem1;
        case 52: return vk::Oem7;
        case 53: return vk::Oem3;
        case 54: return vk::OemComma;
        case 55: return vk::OemPeriod;
        case 56: return vk::Oem2;
        case 57: return vk::Capital;
        case 70: return vk::Snapshot;
        case 71: return vk::Scroll;
        case 72: return vk::Pause;
        case 73: return vk::Insert;
        case 74: return vk::Home;
        case 75: return vk::Prior;
        case 76: return vk::Delete;
        case 77: return vk::End;
        case 78: return vk::Next;
        case 79: return vk::Right;
        case 80: return vk::Left;
        case 81: return vk::Down;
        case 82: return vk::Up;
        case 83: return vk::NumLock;
        case 84: return vk::Divide;
        case 85: return vk::Multiply;
        case 86: return vk::Subtract;
        case 87: return vk::Add;
        case 98: return vk::Numpad0;
        case 99: return vk::Decimal;
        case 224: return vk::LControl;
        case 225: return vk::LShift;
        case 226: return vk::LMenu;
        case 228: return vk::RControl;
        case 229: return vk::RShift;
        case 230: return vk::RMenu;
        default: return 0;
    }
}

// Minecraft mouse button (SDL numbering) -> Win32 virtual key.
constexpr int MouseButtonToVk(int button) {
    switch(button) {
        case 1: return vk::LButton;
        case 2: return vk::MButton;
        case 3: return vk::RButton;
        case 4: return vk::XButton1;
        case 5: return vk::XButton2;
        default: return 0;
    }
}

constexpr int BindingToVk(std::uint32_t binding) {
    if(binding==proto::kKeyUnbound) return 0;
    unsigned type=binding>>16,code=binding&0xFFFFu;
    return type==0 ? SdlScancodeToVk(int(code)) : type==1 ? MouseButtonToVk(int(code)) : 0;
}

struct NativeKeyBindings {
    // Defaults match the controls SoHCraft always had, until Minecraft reports its own.
    int keys[proto::kKeyActionCount]={'G','J',vk::F8,vk::F10};
    // Returns whether the binding changed. Unknown actions and keys SoH cannot read are
    // ignored except an explicit unbind, so a bad message never strands a control.
    bool Apply(std::uint32_t action,std::uint32_t binding) {
        if(action>=proto::kKeyActionCount) return false;
        int next=BindingToVk(binding);
        if(!next && binding!=proto::kKeyUnbound) return false;
        if(keys[action]==next) return false;
        keys[action]=next;
        return true;
    }
    int Get(std::uint32_t action) const { return action<proto::kKeyActionCount ? keys[action] : 0; }
};
}
