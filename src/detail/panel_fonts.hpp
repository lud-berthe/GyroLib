#pragma once
#include <imgui.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <functional>
#include <cstring>
#include <mutex>
#include <string>
#endif
namespace gyrolib_panel_detail {
#ifdef _WIN32
struct SystemFont {const wchar_t* name;std::once_flag once{};void* data{};int size{};};
// Maps a file of the Windows font folder read-only until the process ends:
// Chinese fonts are ~20 MB and only the pages in use are read.
inline void map_system_font(SystemFont& font){
    wchar_t windows[MAX_PATH];const auto length=GetWindowsDirectoryW(windows,MAX_PATH);
    if(!length||length>=MAX_PATH)return;
    const auto path=std::wstring(windows)+L"\\Fonts\\"+font.name;
    const auto file=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
    if(file==INVALID_HANDLE_VALUE)return;
    LARGE_INTEGER size{};
    if(GetFileSizeEx(file,&size)&&size.QuadPart>100&&size.QuadPart<=0x7fffffff)
        if(const auto mapping=CreateFileMappingW(file,nullptr,PAGE_READONLY,0,0,nullptr)){
            font.data=MapViewOfFile(mapping,FILE_MAP_READ,0,0,0);font.size=static_cast<int>(size.QuadPart);CloseHandle(mapping);
            // ImGui asserts on data that is not a TrueType font or collection.
            if(font.data&&std::memcmp(font.data,"\0\1\0\0",4)&&std::memcmp(font.data,"ttcf",4)){UnmapViewOfFile(font.data);font.data=nullptr;}
        }
    CloseHandle(file);
}
// Merges fonts into the last added one until it has the glyph `probe`, skipping
// missing or invalid files. scale: matches the glyph size of the embedded font.
template<size_t N> void merge_script(SystemFont(&fonts)[N],ImWchar probe,float scale){
    auto* atlas=ImGui::GetIO().Fonts;
    for(auto& font:fonts){
        std::call_once(font.once,map_system_font,std::ref(font));
        if(!font.data)continue;
        ImFontConfig config;config.MergeMode=true;config.FontDataOwnedByAtlas=false;config.ExtraSizeScale=scale;
        const auto* merged=atlas->AddFontFromMemoryTTF(font.data,font.size,0,&config);
        if(merged&&atlas->Fonts.back()->IsGlyphInFont(probe))return;
    }
}
#endif
// The embedded font covers Latin only. Windows' own fonts supply the rest, so
// Cyrillic and Chinese glyphs are neither shipped nor licensed here.
inline void add_fonts(){
    ImGui::GetIO().Fonts->AddFontDefaultVector();
#ifdef _WIN32
    static SystemFont cyrillic[]={{L"consola.ttf"},{L"cour.ttf"},{L"arial.ttf"}};
    static SystemFont chinese[]={{L"msyh.ttc"},{L"msyh.ttf"},{L"simhei.ttf"},{L"simsun.ttc"}};
    merge_script(cyrillic,0x0420,1.06f);merge_script(chinese,0x4e2d,1.18f);
#endif
}
}
