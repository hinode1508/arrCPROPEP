#include "sweep_window.hpp"
#include <commctrl.h>
#include <commdlg.h>
#include <algorithm>
#include <cmath>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <locale>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
constexpr int Linear=201, Custom=202, Check=203, Import=204, Export=205,
    Plot=206, Close=207, Run=208, Cancel=209;
constexpr wchar_t ClassName[]=L"arrCPROPEPSweepPreview";
HWND window{};
struct State {
    HWND linear{}, custom{}, start{}, end{}, step{}, values{}, table{}, x{}, y{},
        status{}, progress{}, run{}, cancel{}, exportButton{}, plotButton{};
    std::vector<std::vector<std::wstring>> data;
    std::vector<std::pair<double,double>> points;
};
std::wstring read(HWND h) {
    std::wstring s(static_cast<size_t>(GetWindowTextLengthW(h))+1,L'\0');
    s.resize(static_cast<size_t>(GetWindowTextW(h,s.data(),static_cast<int>(s.size()))));
    return s;
}
HWND ctl(HWND p,const wchar_t* cls,const wchar_t* text,int x,int y,int w,int h,DWORD flags=0,int id=0) {
    HWND z=CreateWindowExW(lstrcmpW(cls,L"EDIT")==0?WS_EX_CLIENTEDGE:0,cls,text,
      WS_CHILD|WS_VISIBLE|flags,x,y,w,h,p,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
    if(z) SendMessageW(z,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);
    return z;
}
void label(HWND p,const wchar_t* t,int x,int y,int w) {ctl(p,L"STATIC",t,x,y,w,24);}
HWND edit(HWND p,int x,int y,int w,int h=26,DWORD style=ES_AUTOHSCROLL) {
    return ctl(p,L"EDIT",L"",x,y,w,h,WS_TABSTOP|style);
}
HWND button(HWND p,const wchar_t* t,int x,int y,int w,int id,bool enabled=true) {
    HWND b=ctl(p,L"BUTTON",t,x,y,w,28,WS_TABSTOP,id);
    EnableWindow(b,enabled);return b;
}
void status(State& s,const wchar_t* msg) { SetWindowTextW(s.status,msg); }
bool number(const std::wstring& v,double& out) {
    std::wistringstream in(v);in.imbue(std::locale::classic());
    if(!(in>>out)||!std::isfinite(out)) return false;
    in>>std::ws;return in.eof();
}
void update_mode(State& s) {
    bool linear=SendMessageW(s.linear,BM_GETCHECK,0,0)==BST_CHECKED;
    for(HWND z:{s.start,s.end,s.step})EnableWindow(z,linear);
    EnableWindow(s.values,!linear);
}
void validate(State& s) {
    if(SendMessageW(s.linear,BM_GETCHECK,0,0)==BST_CHECKED) {
        double a,b,c;
        if(!number(read(s.start),a)||!number(read(s.end),b)||!number(read(s.step),c)||a<=0||b<a||c<=0) {
            status(s,L"Enter positive finite numbers; End must be at least Start.");
            return;
        }
    } else {
        auto text=read(s.values);
        for(auto& c:text)if(c==L','||c==L';')c=L' ';
        std::wistringstream in(text);
        std::wstring token;size_t n=0;double v;
        while(in>>token) {if(!number(token,v)||v<=0){status(s,L"Custom values must be positive finite numbers.");return;}++n;}
        if(!n){status(s,L"Enter at least one custom value.");return;}
    }
    status(s,L"Input format valid. No solver is connected; no cases were executed.");
}
std::wstring decode(std::string bytes) {
    if(bytes.compare(0,3,"\xef\xbb\xbf")==0)bytes.erase(0,3);
    if(bytes.empty())return {};
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),static_cast<int>(bytes.size()),nullptr,0);
    if(n<=0)throw std::runtime_error("Invalid UTF-8");
    std::wstring out(n,L'\0');
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),static_cast<int>(bytes.size()),out.data(),n);
    return out;
}
std::string encode(const std::wstring& value) {
    if(value.empty())return {};
    int n=WideCharToMultiByte(CP_UTF8,0,value.data(),static_cast<int>(value.size()),nullptr,0,nullptr,nullptr);
    if(n<=0)throw std::runtime_error("Encoding failed");
    std::string out(n,'\0');
    WideCharToMultiByte(CP_UTF8,0,value.data(),static_cast<int>(value.size()),out.data(),n,nullptr,nullptr);
    return out;
}
using Rows=std::vector<std::vector<std::wstring>>;
Rows parse_csv(const std::wstring& input) {
    Rows rows;std::vector<std::wstring> row;std::wstring cell;
    bool quoted=false,afterQuote=false;
    auto finish_cell=[&]{row.push_back(cell);cell.clear();afterQuote=false;};
    auto finish_row=[&]{finish_cell();if(row.size()!=1||!row.front().empty())rows.push_back(row);row.clear();};
    for(size_t i=0;i<input.size();++i) {
        wchar_t c=input[i];
        if(quoted) {
            if(c==L'"') {
                if(i+1<input.size()&&input[i+1]==L'"'){cell+=L'"';++i;}
                else {quoted=false;afterQuote=true;}
            } else cell+=c;
        } else if(c==L',')finish_cell();
        else if(c==L'\r'||c==L'\n'){if(c==L'\r'&&i+1<input.size()&&input[i+1]==L'\n')++i;finish_row();}
        else if(c==L'"'&&cell.empty()&&!afterQuote)quoted=true;
        else {if(afterQuote||c==L'"')throw std::runtime_error("Malformed CSV");cell+=c;}
    }
    if(quoted)throw std::runtime_error("Unclosed CSV quote");
    if(!cell.empty()||!row.empty()||afterQuote)finish_row();
    if(rows.empty()||rows.front().empty()||rows.front().size()>64||rows.size()>10001)
        throw std::runtime_error("CSV size limit");
    for(const auto& r:rows)if(r.size()!=rows.front().size())throw std::runtime_error("Inconsistent columns");
    return rows;
}
std::wstring csv_cell(const std::wstring& value) {
    std::wstring out=L"\"";for(wchar_t c:value){if(c==L'"')out+=L'"';out+=c;}return out+L"\"";
}
std::filesystem::path choose_file(HWND w,bool save) {
    wchar_t file[32768]{};
    OPENFILENAMEW f{};f.lStructSize=sizeof(f);f.hwndOwner=w;
    f.lpstrFilter=L"CSV files (*.csv)\0*.csv\0All files (*.*)\0*.*\0";
    f.lpstrFile=file;f.nMaxFile=32768;f.lpstrDefExt=L"csv";
    f.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(save?GetSaveFileNameW(&f):GetOpenFileNameW(&f))return file;
    return {};
}
void table_columns(State& s,const std::vector<std::wstring>& names) {
    ListView_DeleteAllItems(s.table);
    while(ListView_DeleteColumn(s.table,0)){}
    SendMessageW(s.x,CB_RESETCONTENT,0,0);SendMessageW(s.y,CB_RESETCONTENT,0,0);
    for(size_t i=0;i<names.size();++i) {
        LVCOLUMNW c{};c.mask=LVCF_TEXT|LVCF_WIDTH;c.cx=120;
        c.pszText=const_cast<wchar_t*>(names[i].c_str());
        ListView_InsertColumn(s.table,static_cast<int>(i),&c);
        SendMessageW(s.x,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(names[i].c_str()));
        SendMessageW(s.y,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(names[i].c_str()));
    }
    SendMessageW(s.x,CB_SETCURSEL,0,0);
    SendMessageW(s.y,CB_SETCURSEL,names.size()>1?1:0,0);
}
void load_csv(HWND w,State& s) {
    auto path=choose_file(w,false);if(path.empty())return;
    try {
        if(std::filesystem::file_size(path)>16*1024*1024)throw std::runtime_error("File too large");
        std::ifstream f(path,std::ios::binary);
        if(!f)throw std::runtime_error("Cannot open");
        std::string bytes((std::istreambuf_iterator<char>(f)),{});
        auto data=parse_csv(decode(std::move(bytes)));
        s.data=std::move(data);s.points.clear();
        table_columns(s,s.data.front());
        SendMessageW(s.table,WM_SETREDRAW,FALSE,0);
        for(size_t i=1;i<s.data.size();++i) {
            LVITEMW item{};item.mask=LVIF_TEXT;item.iItem=static_cast<int>(i-1);
            item.pszText=s.data[i][0].data();
            int row=ListView_InsertItem(s.table,&item);
            if(row>=0)for(size_t j=1;j<s.data[i].size();++j)
                ListView_SetItemText(s.table,row,static_cast<int>(j),s.data[i][j].data());
        }
        SendMessageW(s.table,WM_SETREDRAW,TRUE,0);InvalidateRect(s.table,nullptr,TRUE);
        EnableWindow(s.exportButton,TRUE);EnableWindow(s.plotButton,s.data.size()>1&&s.data.front().size()>1);
        InvalidateRect(w,nullptr,TRUE);
        status(s,L"External CSV loaded. These are imported data, not solver results from this application.");
    }catch(const std::exception&){status(s,L"Cannot read CSV: require UTF-8, consistent columns, at most 10,000 rows and 64 columns.");}
}
void save_csv(HWND w,State& s) {
    if(s.data.empty())return;
    auto path=choose_file(w,true);if(path.empty())return;
    try {
        std::ofstream out(path,std::ios::binary|std::ios::trunc);
        if(!out)throw std::runtime_error("Cannot open");
        for(const auto& row:s.data) {
            for(size_t j=0;j<row.size();++j){if(j)out<<',';out<<encode(csv_cell(row[j]));}
            out<<"\r\n";
        }
        out.close();if(!out)throw std::runtime_error("Write failed");
        status(s,L"Imported table exported as UTF-8 CSV.");
    }catch(const std::exception&){status(s,L"CSV export failed.");}
}
void plot(HWND w,State& s) {
    s.points.clear();
    auto x=SendMessageW(s.x,CB_GETCURSEL,0,0),y=SendMessageW(s.y,CB_GETCURSEL,0,0);
    if(x!=CB_ERR&&y!=CB_ERR)for(size_t i=1;i<s.data.size();++i) {
        double a,b;if(number(s.data[i][x],a)&&number(s.data[i][y],b))s.points.emplace_back(a,b);
    }
    std::sort(s.points.begin(),s.points.end());
    InvalidateRect(w,nullptr,TRUE);
    status(s,s.points.empty()?L"No numeric pairs in the selected columns.":L"Plot shows numeric pairs from the imported CSV only.");
}
void paint(HWND w,State& s) {
    PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);
    RECT area{18,442,742,614};FillRect(dc,&area,reinterpret_cast<HBRUSH>(COLOR_WINDOW+1));
    Rectangle(dc,area.left,area.top,area.right,area.bottom);
    if(s.points.empty()) {
        const wchar_t* t=L"Import a CSV and choose X / Y columns to display a plot.";
        SetBkMode(dc,TRANSPARENT);TextOutW(dc,30,455,t,lstrlenW(t));
    } else {
        constexpr int left=64,right=716,top=458,bottom=582;
        double xmin=s.points.front().first,xmax=s.points.back().first;
        double ymin=s.points.front().second,ymax=ymin;
        for(auto p:s.points){ymin=std::min(ymin,p.second);ymax=std::max(ymax,p.second);}
        auto scale=[](double v,double lo,double hi) {
            if(lo==hi)return .5;
            const double denom=hi/2-lo/2;
            if(denom==0||!std::isfinite(denom))return .5;
            return std::clamp((v/2-lo/2)/denom,0.,1.);
        };
        MoveToEx(dc,left,top,nullptr);LineTo(dc,left,bottom);LineTo(dc,right,bottom);
        HPEN pen=CreatePen(PS_SOLID,2,RGB(40,90,160));auto old=SelectObject(dc,pen);
        for(size_t i=0;i<s.points.size();++i) {
            int x=left+static_cast<int>(scale(s.points[i].first,xmin,xmax)*(right-left));
            int y=bottom-static_cast<int>(scale(s.points[i].second,ymin,ymax)*(bottom-top));
            if(i==0)MoveToEx(dc,x,y,nullptr);else LineTo(dc,x,y);
            Ellipse(dc,x-2,y-2,x+3,y+3);
            MoveToEx(dc,x,y,nullptr);
        }
        SelectObject(dc,old);DeleteObject(pen);
        SetBkMode(dc,TRANSPARENT);
        const auto title=read(s.x)+L" / "+read(s.y);
        TextOutW(dc,70,590,title.c_str(),static_cast<int>(title.size()));
    }
    EndPaint(w,&ps);
}
void init(HWND w,State& s) {
    ctl(w,L"BUTTON",L"Sweep settings (input only)",12,10,736,150,BS_GROUPBOX);
    s.linear=ctl(w,L"BUTTON",L"Linear Sweep",24,32,145,24,BS_AUTORADIOBUTTON|WS_GROUP|WS_TABSTOP,Linear);
    s.custom=ctl(w,L"BUTTON",L"Custom Values",180,32,145,24,BS_AUTORADIOBUTTON|WS_TABSTOP,Custom);
    SendMessageW(s.linear,BM_SETCHECK,BST_CHECKED,0);
    label(w,L"O/F Start",24,64,76);s.start=edit(w,105,60,105);
    label(w,L"O/F End",230,64,76);s.end=edit(w,311,60,105);
    label(w,L"O/F Step",435,64,76);s.step=edit(w,516,60,105);
    label(w,L"Custom list",24,100,76);s.values=edit(w,105,96,516,45,ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL);
    button(w,L"Check",632,96,102,Check);
    update_mode(s);
    label(w,L"Results / external CSV",18,171,240);
    button(w,L"Import CSV",380,166,108,Import);
    s.exportButton=button(w,L"Export CSV",498,166,108,Export,false);
    s.plotButton=button(w,L"Plot Results",616,166,126,Plot,false);
    s.table=ctl(w,WC_LISTVIEWW,L"",18,201,724,184,LVS_REPORT|LVS_SINGLESEL|WS_TABSTOP|WS_BORDER);
    ListView_SetExtendedListViewStyle(s.table,LVS_EX_FULLROWSELECT|LVS_EX_GRIDLINES);
    label(w,L"X",18,403,18);s.x=ctl(w,L"COMBOBOX",L"",40,399,310,160,CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL);
    label(w,L"Y",370,403,18);s.y=ctl(w,L"COMBOBOX",L"",392,399,350,160,CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL);
    table_columns(s,{L"Case",L"O/F",L"Isp",L"C*",L"Status"});
    s.run=button(w,L"Run Sweep",18,630,115,Run,false);
    s.cancel=button(w,L"Cancel",143,630,95,Cancel,false);
    s.progress=ctl(w,PROGRESS_CLASSW,L"",248,634,260,20,0);
    SendMessageW(s.progress,PBM_SETPOS,0,0);
    button(w,L"Close",634,630,108,Close);
    s.status=ctl(w,L"STATIC",L"Solver not connected. Sweep execution is unavailable.",18,669,724,42);
}
LRESULT CALLBACK proc(HWND w,UINT m,WPARAM wp,LPARAM lp) {
    auto s=reinterpret_cast<State*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if(m==WM_CREATE) {
        s=new State;SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(s));init(w,*s);return 0;
    }
    if(s) switch(m) {
        case WM_COMMAND:
            switch(LOWORD(wp)) {
                case Linear:case Custom:update_mode(*s);return 0;
                case Check:validate(*s);return 0;
                case Import:load_csv(w,*s);return 0;
                case Export:save_csv(w,*s);return 0;
                case Plot:plot(w,*s);return 0;
                case Close:DestroyWindow(w);return 0;
            }break;
        case WM_PAINT:paint(w,*s);return 0;
        case WM_NCDESTROY:delete s;SetWindowLongPtrW(w,GWLP_USERDATA,0);window=nullptr;break;
    }
    return DefWindowProcW(w,m,wp,lp);
}
}
void open_sweep_window(HWND owner) {
    if(window&&IsWindow(window)){ShowWindow(window,SW_RESTORE);SetForegroundWindow(window);return;}
    INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_LISTVIEW_CLASSES|ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&ic);
    HINSTANCE h=GetModuleHandleW(nullptr);WNDCLASSW wc{};
    wc.lpfnWndProc=proc;wc.hInstance=h;wc.lpszClassName=ClassName;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
    constexpr DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU;
    RECT r{0,0,760,720};AdjustWindowRect(&r,style,FALSE);
    window=CreateWindowExW(WS_EX_CONTROLPARENT,ClassName,L"arrCPROPEP - O/F Ratio Sweep",
      style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,owner,nullptr,h,nullptr);
    if(window){ShowWindow(window,SW_SHOW);UpdateWindow(window);}
}
