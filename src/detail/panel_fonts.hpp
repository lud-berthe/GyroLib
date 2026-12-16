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
#include <initializer_list>
#include <string>
#endif
namespace gyrolib_panel_detail {
#ifdef _WIN32
struct FontFile {void* data{};int size{};};
// First of these files in the Windows font folder, mapped read-only until the
// process ends: Chinese fonts are ~20 MB and only the pages in use are read.
inline FontFile map_system_font(std::initializer_list<const wchar_t*> names){
    wchar_t windows[MAX_PATH];const auto length=GetWindowsDirectoryW(windows,MAX_PATH);
    if(!length||length>=MAX_PATH)return {};
    for(const auto* name:names){
        const auto path=std::wstring(windows)+L"\\Fonts\\"+name;
        const auto file=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
        if(file==INVALID_HANDLE_VALUE)continue;
        LARGE_INTEGER size{};void* view=nullptr;
        if(GetFileSizeEx(file,&size)&&size.QuadPart>100&&size.QuadPart<=0x7fffffff)
            if(const auto mapping=CreateFileMappingW(file,nullptr,PAGE_READONLY,0,0,nullptr)){
                view=MapViewOfFile(mapping,FILE_MAP_READ,0,0,0);CloseHandle(mapping);
            }
        CloseHandle(file);
        if(view)return {view,static_cast<int>(size.QuadPart)};
    }
    return {};
}
// scale: matches the glyph size of the embedded font.
inline void merge_font(const FontFile& file,float scale){
    if(!file.data)return;
    ImFontConfig config;config.MergeMode=true;config.FontDataOwnedByAtlas=false;config.ExtraSizeScale=scale;
    ImGui::GetIO().Fonts->AddFontFromMemoryTTF(file.data,file.size,0,&config);
}
#endif
// The embedded font covers Latin only. Windows' own fonts supply the rest, so
// Cyrillic and Chinese glyphs are neither shipped nor licensed here.
inline void add_fonts(){
    ImGui::GetIO().Fonts->AddFontDefaultVector();
#ifdef _WIN32
    static const FontFile cyrillic=map_system_font({L"consola.ttf",L"cour.ttf",L"arial.ttf"});
    static const FontFile chinese=map_system_font({L"msyh.ttc",L"msyh.ttf",L"simhei.ttf",L"simsun.ttc"});
    merge_font(cyrillic,1.06f);merge_font(chinese,1.18f);
#endif
}
}
