"""Optional portability fixes for building the ocarina-coop/ShipwrightOnline base with LLVM-MinGW."""
from pathlib import Path
import argparse

p = argparse.ArgumentParser()
p.add_argument('checkout', type=Path)
a = p.parse_args()
root = a.checkout.resolve()

def replace(relative, before, after):
    path = root / relative
    text = path.read_text(encoding='utf-8')
    if after in text:
        return
    if text.count(before) != 1:
        raise SystemExit('Unexpected upstream source: ' + relative)
    path.write_text(text.replace(before, after), encoding='utf-8')

# The upstream configure step rewrites stb even when its pinned contents have not
# changed, forcing almost every C++ file to compile again on each reconfigure.
replace('libultraship/cmake/dependencies/common.cmake',
    'file(DOWNLOAD "https://github.com/nothings/stb/raw/0bc88af4de5fb022db643c2d8e549a0927749354/stb_image.h" "${STB_DIR}/stb_image.h")\nfile(WRITE "${STB_DIR}/stb_impl.c" "#define STB_IMAGE_IMPLEMENTATION\\n#include \\"stb_image.h\\"")',
    'if(NOT EXISTS "${STB_DIR}/stb_image.h")\n    file(DOWNLOAD "https://github.com/nothings/stb/raw/0bc88af4de5fb022db643c2d8e549a0927749354/stb_image.h" "${STB_DIR}/stb_image.h")\nendif()\nif(NOT EXISTS "${STB_DIR}/stb_impl.c")\n    file(WRITE "${STB_DIR}/stb_impl.c" "#define STB_IMAGE_IMPLEMENTATION\\n#include \\"stb_image.h\\"")\nendif()')

# The ShipwrightOnline base detects ARM64 before vcpkg; guard only the vcpkg part.
replace('CMakeLists.txt', '    include(CMake/automate-vcpkg.cmake)\n',
        '    if(NOT SOHCRAFT_PREINSTALLED_VCPKG)\n    include(CMake/automate-vcpkg.cmake)\n')
replace('CMakeLists.txt', '        set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT Embedded)\n    endif()\nendif()',
        '        set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT Embedded)\n    endif()\n    endif()\nendif()')
replace('soh/CMakeLists.txt', 'INSTALL(FILES $<TARGET_PDB_FILE:soh> DESTINATION ./debug COMPONENT ship)',
        'if(MSVC)\nINSTALL(FILES $<TARGET_PDB_FILE:soh> DESTINATION ./debug COMPONENT ship)\nendif()')
for relative, header in {
    'libultraship/src/fast/resource/type/DisplayList.cpp': '<cstdlib>',
    'libultraship/src/ship/utils/StringHelper.cpp': '<cstdlib>',
    'OTRExporter/OTRExporter/BlobExporter.cpp': '<chrono>',
    'OTRExporter/OTRExporter/PlayerAnimationExporter.cpp': '<chrono>',
    'OTRExporter/OTRExporter/TextureExporter.cpp': '<chrono>',
    'ZAPDTR/ZAPD/ZFile.cpp': '<chrono>',
    'ZAPDTR/ZAPD/Utils/StringHelper.cpp': '<cstdlib>',
    'soh/soh/Enhancements/speechsynthesizer/SAPISpeechSynthesizer.cpp': '<windows.h>',
    'soh/soh/Extractor/portable-file-dialogs.h': '<functional>',
    'soh/soh/OTRAudio.h': '<atomic>',
    'soh/soh/ShipUtils.cpp': '<bit>',
}.items():
    path = root / relative
    text = path.read_text(encoding='utf-8')
    if '#include ' + header not in text:
        path.write_text('#include ' + header + '\n' + text, encoding='utf-8')
replace('ZAPDTR/ZAPD/CrashHandler.cpp', '#if __has_include(<unistd.h>)', '#if !defined(_WIN32) && __has_include(<unistd.h>)')
replace('soh/soh/Extractor/Extract.cpp', '#include <Windows.h>', '#include <Windows.h>\n#include <tchar.h>')
replace('soh/Resource.rc', '#include <ship/resource/Resource.h>', '#include "resource.h"')
replace('soh/CMakeLists.txt', '            -Wl,-export-dynamic', '            $<$<NOT:$<BOOL:${MINGW}>>:-Wl,-export-dynamic>')
replace('ZAPDTR/ZAPD/CMakeLists.txt', '            -Wl,-export-dynamic', '            $<$<NOT:$<PLATFORM_ID:Windows>>:-Wl,-export-dynamic>')
replace('ZAPDTR/ZAPD/CMakeLists.txt', '"-WHOLEARCHIVE:$<TARGET_LINKER_FILE_DIR:OTRExporter>/$<TARGET_LINKER_FILE_NAME:OTRExporter>"',
        '"-Wl,--whole-archive" "$<TARGET_LINKER_FILE:OTRExporter>" "-Wl,--no-whole-archive"')
path = root / 'soh/CMakeLists.txt'
text = path.read_text(encoding='utf-8')
if 'PRIVATE dbghelp dwmapi d3dcompiler ksuser sapi shlwapi' not in text:
    path.write_text(text + '\nif(MINGW)\n    target_link_libraries(${PROJECT_NAME} PRIVATE dbghelp dwmapi d3dcompiler ksuser sapi shlwapi)\nendif()\n', encoding='utf-8')
path = root / 'soh/src/code/z_room.c'
path.write_text(path.read_text(encoding='utf-8').replace('#include <vcruntime_string.h>', '#include <string.h>'), encoding='utf-8')
path = root / 'libultraship/src/fast/backends/gfx_sdl2.cpp'
text = path.read_text(encoding='utf-8')
if '#define WM_GETDPISCALEDSIZE 0x02E4' not in text:
    path.write_text('#ifndef WM_GETDPISCALEDSIZE\n#define WM_GETDPISCALEDSIZE 0x02E4\n#endif\n' + text, encoding='utf-8')
# The DirectX 11 backend crashes in LLVM-MinGW builds (seen in 0.2.x and again on this base). Offer only OpenGL,
# so any saved backend id (this libultraship renumbered them: DX11 1, OpenGL 2) falls back to OpenGL.
replace('libultraship/src/fast/Fast3dWindow.cpp', '#ifdef _WIN32\n    AddAvailableWindowBackend(WindowBackend::FAST3D_DXGI_DX11);',
        '#if defined(_WIN32) && !defined(__MINGW32__)\n    AddAvailableWindowBackend(WindowBackend::FAST3D_DXGI_DX11);')
# MinGW links SDL2main through libultraship; give ZAPD the SDL_main its Windows entry point calls.
path = root / 'ZAPDTR/ZAPD/ExecutableMain.cpp'
text = path.read_text(encoding='utf-8')
if 'int SDL_main(' not in text:
    path.write_text(text + '\n#ifdef __MINGW32__\nextern "C" int SDL_main(int argc, char* argv[]) {\n    return zapd_report(argc, argv, nullptr, nullptr);\n}\n#endif\n', encoding='utf-8')
print('Applied optional LLVM-MinGW portability fixes')
path = root / 'soh/src/buffers/heaps.c'
text = path.read_text(encoding='utf-8')
text = text.replace('#ifdef _MSC_VER', '#ifdef _WIN32').replace('#ifndef _MSC_VER', '#ifndef _WIN32')
path.write_text(text, encoding='utf-8')
