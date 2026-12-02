#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <algorithm>
#include <array>
#include <cwctype>
#include <filesystem>
#include <string>
#include <vector>
#include "material_catalog.hpp"
#include "sweep_window.hpp"

namespace {
constexpr int FirstPicker=100, PickerCount=10, ReloadId=120, ClearId=121, SweepId=122;
std::array<HWND,PickerCount> pickers{};
std::array<HWND,PickerCount> massFields{};
HWND databaseBox{}, statusBox{};
std::vector<std::wstring> items;
std::vector<std::wstring> foldedItems;
bool refreshing=false;

std::wstring read(HWND h) {
    std::wstring s(static_cast<size_t>(GetWindowTextLengthW(h))+1,L'\0');
    const int n=GetWindowTextW(h,s.data(),static_cast<int>(s.size()));
    s.resize(static_cast<size_t>(n));
    return s;
}
std::wstring fold(std::wstring s) {
    std::transform(s.begin(),s.end(),s.begin(),[](wchar_t c){return static_cast<wchar_t>(std::towlower(c));});
    return s;
}
HWND control(HWND parent,const wchar_t* cls,const wchar_t* title,int x,int y,int w,int h,DWORD style=0,int id=0) {
    HWND z=CreateWindowExW(lstrcmpW(cls,L"EDIT")==0?WS_EX_CLIENTEDGE:0,cls,title,
      WS_CHILD|WS_VISIBLE|style,x,y,w,h,parent,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
    if(z) SendMessageW(z,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);
    return z;
}
void label(HWND p,const wchar_t* t,int x,int y,int w) {
    control(p,L"STATIC",t,x,y,w,24);
}
void group(HWND p,const wchar_t* t,int x,int y,int w,int h) {
    control(p,L"BUTTON",t,x,y,w,h,BS_GROUPBOX);
}
HWND edit(HWND p,const wchar_t* t,int x,int y,int w,int h=26,DWORD style=ES_AUTOHSCROLL) {
    return control(p,L"EDIT",t,x,y,w,h,WS_TABSTOP|style);
}
HWND button(HWND p,const wchar_t* t,int x,int y,int w,int id=0,bool enabled=false,int h=28) {
    HWND z=control(p,L"BUTTON",t,x,y,w,h,WS_TABSTOP,id);
    EnableWindow(z,enabled);
    return z;
}
HWND picker_edit(HWND combo) {
    COMBOBOXINFO info{};
    info.cbSize=sizeof(info);
    return GetComboBoxInfo(combo,&info)?info.hwndItem:nullptr;
}
void filter_picker(HWND combo,const std::wstring& query,bool open) {
    if(!combo || refreshing) return;
    refreshing=true;
    const auto key=fold(query);
    HWND field=picker_edit(combo);
    DWORD start=static_cast<DWORD>(query.size()), end=start;
    if(field) SendMessageW(field,EM_GETSEL,reinterpret_cast<WPARAM>(&start),reinterpret_cast<LPARAM>(&end));
    SendMessageW(combo,WM_SETREDRAW,FALSE,0);
    SendMessageW(combo,CB_RESETCONTENT,0,0);
    size_t count=0;
    for(size_t i=0;i<items.size();++i) {
        if(foldedItems[i].find(key)!=std::wstring::npos) {
            const auto index=SendMessageW(combo,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(items[i].c_str()));
            if(index>=0) ++count;
        }
    }
    // Keep the user's query and caret, rather than automatically committing
    // the first matching item. Each combo is filtered independently.
    SendMessageW(combo,CB_SETCURSEL,static_cast<WPARAM>(-1),0);
    SetWindowTextW(combo,query.c_str());
    SendMessageW(combo,WM_SETREDRAW,TRUE,0);
    if(open) SendMessageW(combo,CB_SHOWDROPDOWN,count>0?TRUE:FALSE,0);
    // Opening a native dropdown may modify its edit text or selection.
    SetWindowTextW(combo,query.c_str());
    if(field) SendMessageW(field,EM_SETSEL,start,end);
    InvalidateRect(combo,nullptr,TRUE);
    const auto status=std::to_wstring(count)+L" / "+std::to_wstring(items.size())+L" matching material names";
    SetWindowTextW(statusBox,status.c_str());
    refreshing=false;
}
void clear_pickers() {
    for(HWND combo:pickers) filter_picker(combo,L"",false);
    for(HWND field:massFields) if(field) SetWindowTextW(field,L"");
    const auto msg=std::to_wstring(items.size())+L" material names loaded";
    SetWindowTextW(statusBox,msg.c_str());
}
std::filesystem::path default_database() {
    namespace fs=std::filesystem;
    std::error_code ec;
    std::vector<fs::path> roots;
    const auto cwd=fs::current_path(ec);
    if(!ec) roots.push_back(cwd);
    std::wstring exe(32768,L'\0');
    const auto n=GetModuleFileNameW(nullptr,exe.data(),static_cast<DWORD>(exe.size()));
    if(n>0 && n<exe.size()) {
        exe.resize(n);
        roots.push_back(fs::path(exe).parent_path());
    }
    for(auto root:roots) {
        for(;;) {
            const auto candidate=root/L"data"/L"propellant.dat";
            if(fs::is_regular_file(candidate,ec)) return candidate;
            const auto parent=root.parent_path();
            if(parent==root || parent.empty()) break;
            root=parent;
        }
    }
    return fs::path(L"data")/L"propellant.dat";
}
void reload_catalog() {
    try {
        auto next=material_catalog::read_file(std::filesystem::path(read(databaseBox)));
        std::vector<std::wstring> nextFolded;
        nextFolded.reserve(next.size());
        for(const auto& value:next) nextFolded.push_back(fold(value));
        items.swap(next);
        foldedItems.swap(nextFolded);
        clear_pickers();
    } catch(const std::exception&) {
        items.clear(); foldedItems.clear();
        clear_pickers();
        SetWindowTextW(statusBox,L"Database could not be loaded. Check the path or file format.");
    }
}
void init(HWND w) {
    label(w,L"arrCPROPEP  |  Formulation workspace",16,12,500);
    label(w,L"Material database",16,47,120);
    databaseBox=edit(w,default_database().c_str(),140,43,752);
    button(w,L"Reload",902,43,130,ReloadId,true);

    group(w,L"Ingredients - material and mass (g)",16,84,1016,224);
    constexpr int x0=100, stride=184, width=174;
    for(int col=0;col<5;++col) {
        const auto heading=L"Component "+std::to_wstring(col+1);
        label(w,heading.c_str(),x0+col*stride,110,width);
    }
    label(w,L"Fuel",30,144,68);
    label(w,L"Oxidizer",30,220,68);
    for(int i=0;i<PickerCount;++i) {
        const int row=i/5, col=i%5;
        pickers[i]=control(w,L"COMBOBOX",L"",x0+col*stride,139+row*76,width,240,
            CBS_DROPDOWN|CBS_AUTOHSCROLL|WS_TABSTOP|WS_VSCROLL,FirstPicker+i);
        SendMessageW(pickers[i],CB_SETDROPPEDWIDTH,350,0);
        SendMessageW(pickers[i],CB_LIMITTEXT,512,0);
        const int x=x0+col*stride, y=169+row*76;
        massFields[i]=edit(w,L"",x,y,width-27,24,ES_AUTOHSCROLL|ES_RIGHT);
        SendMessageW(massFields[i],EM_SETLIMITTEXT,32,0);
        label(w,L"g",x+width-21,y+2,20);
    }
    group(w,L"Operating Conditions",16,324,480,196);
    label(w,L"Temperature (K)",32,356,225);
    EnableWindow(edit(w,L"",270,352,206),FALSE);
    label(w,L"Chamber Pressure",32,393,225);
    EnableWindow(edit(w,L"",270,389,206),FALSE);
    label(w,L"Exhaust Pressure",32,430,225);
    EnableWindow(edit(w,L"",270,426,206),FALSE);
    button(w,L"Calculate",32,471,138);

    group(w,L"Results",510,324,522,196);
    const wchar_t* resultLabels[]={L"Isp",L"C*",L"Density",L"Molecular Wt.",L"Chamber CP/CV",L"Chamber Temp."};
    for(int i=0;i<6;++i) {
        const int x=530+(i/3)*245, y=355+(i%3)*35;
        label(w,resultLabels[i],x,y,170);
        label(w,L"-",x+180,y,40);
    }
    button(w,L"Display Results",530,471,160);
    button(w,L"Display Graphs",710,471,170);
    button(w,L"O/F Ratio Sweep",16,538,160,SweepId,true);
    button(w,L"Clear selections",186,538,160,ClearId,true);
    label(w,L"Interface preview only - solver not connected",370,541,662);
    statusBox=control(w,L"STATIC",L"",16,584,1016,26);
    reload_catalog();
}
LRESULT CALLBACK wndproc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    switch(msg) {
    case WM_CREATE: init(w); return 0;
    case WM_COMMAND: {
        const int id=LOWORD(wp), event=HIWORD(wp);
        if(id==SweepId&&event==BN_CLICKED){open_sweep_window(w);return 0;}
        if(id==ReloadId&&event==BN_CLICKED){reload_catalog();return 0;}
        if(id==ClearId&&event==BN_CLICKED){clear_pickers();return 0;}
        if(id>=FirstPicker&&id<FirstPicker+PickerCount&&!refreshing) {
            HWND combo=pickers[id-FirstPicker];
            if(event==CBN_EDITCHANGE) {
                HWND field=picker_edit(combo);
                filter_picker(combo,read(field?field:combo),true);
                return 0;
            }
        }
        break;
    }
    case WM_DESTROY: PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,LPWSTR,int show) {
    WNDCLASSW wc{};
    wc.lpfnWndProc=wndproc; wc.hInstance=h;
    wc.lpszClassName=L"arrCPROPEPFrontendPreview";
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);
    if(!RegisterClassW(&wc))return 1;
    constexpr DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
    RECT r{0,0,1048,622};
    AdjustWindowRect(&r,style,FALSE);
    HWND w=CreateWindowExW(0,wc.lpszClassName,L"arrCPROPEP - Formulation Preview",
        style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,h,nullptr);
    if(!w)return 1;
    ShowWindow(w,show);UpdateWindow(w);
    MSG msg{}; int ret;
    while((ret=GetMessageW(&msg,nullptr,0,0))>0){
        if(!IsDialogMessageW(w,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    return ret<0?1:static_cast<int>(msg.wParam);
}
