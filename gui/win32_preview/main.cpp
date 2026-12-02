#define UNICODE
#define _UNICODE
#include <windows.h>
#include <algorithm>
#include <cwctype>
#include <string>
#include <vector>
#include <filesystem>
#include "material_catalog.hpp"

namespace {
constexpr int SearchId=100, ChoiceId=101, AddId=102, ClearId=103, ReloadId=104;
HWND searchBox{}, choiceBox{}, amountBox{}, selectedBox{}, statusBox{}, databaseBox{};
std::vector<std::wstring> items;
std::wstring read(HWND h) {
    std::wstring s(static_cast<size_t>(GetWindowTextLengthW(h))+1,L'\0');
    const int n=GetWindowTextW(h,s.data(),static_cast<int>(s.size()));
    s.resize(static_cast<size_t>(n)); return s;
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
void label(HWND p,const wchar_t* t,int x,int y,int w) {control(p,L"STATIC",t,x,y,w,24);}
HWND edit(HWND p,const wchar_t* t,int x,int y,int w,int h=26,DWORD style=ES_AUTOHSCROLL,int id=0) {
    return control(p,L"EDIT",t,x,y,w,h,WS_TABSTOP|style,id);
}
HWND button(HWND p,const wchar_t* t,int x,int y,int w,int id=0,bool enabled=false) {
    HWND h=control(p,L"BUTTON",t,x,y,w,28,WS_TABSTOP,id); EnableWindow(h,enabled); return h;
}
void refresh() {
    const auto old=read(choiceBox), query=fold(read(searchBox));
    SendMessageW(choiceBox,CB_RESETCONTENT,0,0);
    int preserve=-1;
    for(const auto& item:items) if(fold(item).find(query)!=std::wstring::npos) {
        auto i=SendMessageW(choiceBox,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(item.c_str()));
        if(i>=0 && item==old) preserve=static_cast<int>(i);
    }
    const auto count=SendMessageW(choiceBox,CB_GETCOUNT,0,0);
    if(count>0) SendMessageW(choiceBox,CB_SETCURSEL,preserve<0?0:preserve,0);
    const auto msg=std::to_wstring(count)+L" / "+std::to_wstring(items.size())+L" matching catalog entries";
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
        items.swap(next);
        SetWindowTextW(selectedBox,L"");
        refresh();
    } catch(const std::exception&) {
        items.clear();
        SetWindowTextW(selectedBox,L"");
        refresh();
        SetWindowTextW(statusBox,L"Database could not be loaded. Check the path or file format.");
    }
}
void add() {
    if(SendMessageW(choiceBox,CB_GETCURSEL,0,0)==CB_ERR) return;
    auto name=read(choiceBox), amount=read(amountBox);
    if(name.empty()) return;
    auto current=read(selectedBox);
    if(!current.empty()) current+=L"\r\n";
    current+=name+L"\t"+amount;
    SetWindowTextW(selectedBox,current.c_str());
}
void init(HWND w) {
    label(w,L"Executable",12,12,174); edit(w,L"",190,10,530); button(w,L"Browse",730,10,100);
    label(w,L"Material database",12,45,174); databaseBox=edit(w,default_database().c_str(),190,43,530); button(w,L"Reload",730,43,100,ReloadId,true);
    label(w,L"New output directory",12,78,174); edit(w,L"",190,76,640);
    label(w,L"Manifest base directory",12,111,174); edit(w,L"",190,109,640);
    label(w,L"Timeout (s)",12,144,174); edit(w,L"",190,142,80);
    button(w,L"Import CSV / TSV",280,142,142); button(w,L"Paste Excel",432,142,120);
    button(w,L"Preview",562,142,100); button(w,L"Run batch",672,142,158);
    label(w,L"Template file",12,179,110); edit(w,L"",125,177,595); button(w,L"Browse",730,177,100);
    label(w,L"ID",12,212,45); edit(w,L"",50,209,90); label(w,L"Parameter",150,212,80); edit(w,L"",230,209,125);
    label(w,L"Start",365,212,42); edit(w,L"",405,209,65); label(w,L"Stop",480,212,40); edit(w,L"",520,209,65);
    label(w,L"Step",595,212,38); edit(w,L"",633,209,65); button(w,L"Add sweep",708,209,122);
    label(w,L"Editable manifest (interface preview)",12,247,810);
    edit(w,L"",12,272,818,166,ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL);
    label(w,L"Preview / run status",12,448,470);
    edit(w,L"GUI-only preview. No calculation backend is connected.",12,473,818,155,ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_VSCROLL);
    button(w,L"Cancel",12,638,100); button(w,L"Open last run",122,638,140);
    statusBox=control(w,L"STATIC",L"",280,643,550,24);
    label(w,L"Equilibrium",12,678,94); edit(w,L"",12,706,70);
    label(w,L"First state",96,678,140); edit(w,L"",96,706,148); edit(w,L"",250,706,69);
    label(w,L"Second state",329,678,140); edit(w,L"",329,706,148); edit(w,L"",483,706,69);
    label(w,L"Species search",565,678,265);
    searchBox=edit(w,L"",565,706,265,26,ES_AUTOHSCROLL,SearchId);
    choiceBox=control(w,L"COMBOBOX",L"",565,738,265,180,CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,ChoiceId);
    label(w,L"Amount (display only)",565,771,150); amountBox=edit(w,L"",720,768,110);
    button(w,L"Add selection",565,800,150,AddId,true); button(w,L"Clear",725,800,105,ClearId,true);
    selectedBox=edit(w,L"",565,835,265,100,ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_VSCROLL);
    button(w,L"Save equilibrium deck",12,743,175); button(w,L"O/F Ratio Sweep",198,743,132);
    button(w,L"View output",341,743,140);
    reload_catalog();
}
LRESULT CALLBACK wndproc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    switch(msg) {
    case WM_CREATE: init(w); return 0;
    case WM_COMMAND:
        if(LOWORD(wp)==ReloadId&&HIWORD(wp)==BN_CLICKED){reload_catalog();return 0;}
        if(LOWORD(wp)==SearchId&&HIWORD(wp)==EN_CHANGE){refresh();return 0;}
        if(LOWORD(wp)==AddId&&HIWORD(wp)==BN_CLICKED){add();return 0;}
        if(LOWORD(wp)==ClearId&&HIWORD(wp)==BN_CLICKED){SetWindowTextW(selectedBox,L"");return 0;}
        break;
    case WM_DESTROY: PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,LPWSTR,int show) {
    WNDCLASSW wc{}; wc.lpfnWndProc=wndproc; wc.hInstance=h;
    wc.lpszClassName=L"arrCPROPEPFrontendPreview";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);
    if(!RegisterClassW(&wc))return 1;
    RECT r{0,0,850,950}; AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
    HWND w=CreateWindowExW(0,wc.lpszClassName,L"arrCPROPEP - Win32 GUI Preview",
        WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,h,nullptr);
    if(!w)return 1;ShowWindow(w,show);UpdateWindow(w);
    MSG msg{}; int ret; while((ret=GetMessageW(&msg,nullptr,0,0))>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    return ret<0?1:static_cast<int>(msg.wParam);
}
