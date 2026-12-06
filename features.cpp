#include "features.hpp"
#include "locale.hpp"
#include <shlobj.h>
#include <wbemidl.h>
#include <sstream>
#include <iomanip>
#include <memory>

namespace {
Text pick(const wchar_t* en, const wchar_t* ru) { return uiLanguage() == Language::Russian ? ru : en; }
Text regText(HKEY root, const Text& path, const wchar_t* name) {
    DWORD bytes = 0;
    if (RegGetValueW(root, path.c_str(), name, RRF_RT_REG_SZ, nullptr, nullptr, &bytes) || bytes < sizeof(wchar_t) || bytes > 65536 || bytes % sizeof(wchar_t)) return {};
    Text value(bytes / 2, L'\0');
    if (RegGetValueW(root, path.c_str(), name, RRF_RT_REG_SZ, nullptr, value.data(), &bytes)) return {};
    if (bytes < sizeof(wchar_t) || bytes % sizeof(wchar_t) || bytes / sizeof(wchar_t) > value.size()) return {};
    value.resize(bytes / sizeof(wchar_t));
    if (value.empty() || value.back() != L'\0') return {};
    value.pop_back(); return value;
}
template<class T> struct Release { void operator()(T* p) const { if (p) p->Release(); } };
Text query(const wchar_t* statement, std::initializer_list<const wchar_t*> fields) {
    HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    struct Com { HRESULT code; ~Com() { if (SUCCEEDED(code)) CoUninitialize(); } } com{init};
    if (FAILED(init) && init != RPC_E_CHANGED_MODE) return pick(L"Unavailable\r\n", L"Недоступно\r\n");
    IWbemLocator* raw = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&raw)))) return L"WMI unavailable\r\n";
    std::unique_ptr<IWbemLocator, Release<IWbemLocator>> locator(raw);
    IWbemServices* service = nullptr;
    BSTR ns = SysAllocString(L"ROOT\\CIMV2");
    auto hr = locator->ConnectServer(ns, nullptr, nullptr, nullptr, WBEM_FLAG_CONNECT_USE_MAX_WAIT, nullptr, nullptr, &service);
    SysFreeString(ns); if (FAILED(hr)) return L"WMI connection failed\r\n";
    std::unique_ptr<IWbemServices, Release<IWbemServices>> services(service);
    if (FAILED(CoSetProxyBlanket(service, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr, RPC_C_AUTHN_LEVEL_CALL,
        RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE))) return L"WMI access denied\r\n";
    BSTR language = SysAllocString(L"WQL"), sql = SysAllocString(statement);
    IEnumWbemClassObject* enumeration = nullptr;
    hr = service->ExecQuery(language, sql, WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, nullptr, &enumeration);
    SysFreeString(language); SysFreeString(sql); if (FAILED(hr)) return L"WMI query failed\r\n";
    std::unique_ptr<IEnumWbemClassObject, Release<IEnumWbemClassObject>> rows(enumeration);
    Text result;
    for (size_t i = 0; i < 128; ++i) {
        IWbemClassObject* object = nullptr; ULONG count = 0;
        hr = rows->Next(2000, 1, &object, &count);
        std::unique_ptr<IWbemClassObject, Release<IWbemClassObject>> item(object);
        if (FAILED(hr)) { result += pick(L"WMI enumeration failed\r\n", L"Ошибка получения данных WMI\r\n"); break; }
        if (hr == WBEM_S_TIMEDOUT) { result += pick(L"WMI query timed out; report may be incomplete\r\n", L"Время ожидания WMI истекло; отчёт может быть неполным\r\n"); break; }
        if (!count) break;
        for (auto field : fields) {
            VARIANT value, text; VariantInit(&value); VariantInit(&text);
            if (SUCCEEDED(item->Get(field, 0, &value, nullptr, nullptr)) && value.vt != VT_NULL &&
                SUCCEEDED(VariantChangeType(&text, &value, 0, VT_BSTR)) && text.bstrVal)
                result += Text(field) + L": " + text.bstrVal + L"\r\n";
            VariantClear(&value); VariantClear(&text);
        }
        result += L"\r\n";
    }
    return result.empty() ? pick(L"No data returned\r\n", L"Данные не получены\r\n") : result;
}
Text encodeState(const Snapshot& state) {
    std::wostringstream out; out << L"TWEAKGRID STATE 2\n";
    for (const auto& [id, value] : state) out << std::quoted(id) << L" " << std::quoted(value) << L"\n";
    return out.str();
}
std::optional<Snapshot> decodeState(const Text& data) {
    if (data.size() > 8 * 1024 * 1024 || data.find(L'\0') != Text::npos) return {};
    std::wistringstream in(data); Text header; std::getline(in, header);
    if (header != L"TWEAKGRID STATE 2") return {};
    Snapshot result; Text id, value;
    while (in >> std::ws && !in.eof()) {
        if (!(in >> std::quoted(id) >> std::quoted(value)) || id.empty() || id.size() > 128 ||
            result.size() >= 512 || !result.emplace(id, value).second) return {};
    }
    return result;
}
struct MetadataDialog { HWND name{}, description{}, window{}; Text initialName, initialDescription; bool done=false, accepted=false; };
LRESULT CALLBACK metadataProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    auto* data = reinterpret_cast<MetadataDialog*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        data = static_cast<MetadataDialog*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(data)); data->window=hwnd;
    }
    if (!data) return DefWindowProcW(hwnd,msg,w,l);
    if (msg == WM_CREATE) {
        const auto add=[&](const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int width,int height,int id) {
            auto c=CreateWindowExW(0,cls,text,WS_CHILD|WS_VISIBLE|style,x,y,width,height,hwnd,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
            SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);return c;
        };
        add(L"STATIC",pick(L"Profile name",L"Название профиля").c_str(),0,16,12,470,22,0);
        data->name=add(L"EDIT",data->initialName.c_str(),WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL,16,38,470,26,10);
        add(L"STATIC",pick(L"Description",L"Описание").c_str(),0,16,76,470,22,0);
        data->description=add(L"EDIT",data->initialDescription.c_str(),WS_BORDER|WS_TABSTOP|ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL,16,102,470,100,11);
        SendMessageW(data->name,EM_SETLIMITTEXT,128,0); SendMessageW(data->description,EM_SETLIMITTEXT,2048,0);
        add(L"BUTTON",pick(L"Save",L"Сохранить").c_str(),WS_TABSTOP|BS_DEFPUSHBUTTON,270,218,100,30,IDOK);
        add(L"BUTTON",pick(L"Cancel",L"Отмена").c_str(),WS_TABSTOP,382,218,104,30,IDCANCEL);
        SetFocus(data->name); return 0;
    }
    if (msg==WM_COMMAND && (LOWORD(w)==IDOK || LOWORD(w)==IDCANCEL)) {
        data->accepted=LOWORD(w)==IDOK;data->done=true;return 0;
    }
    if (msg==WM_CLOSE) {data->done=true;return 0;}
    return DefWindowProcW(hwnd,msg,w,l);
}
Text controlText(HWND hwnd) { Text text(GetWindowTextLengthW(hwnd)+1,L'\0');GetWindowTextW(hwnd,text.data(),static_cast<int>(text.size()));text.pop_back();return text; }
}

Text featureDataDirectory() {
    PWSTR raw=nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&raw))) return {};
    const Text path=Text(raw)+L"\\TweakGrid"; CoTaskMemFree(raw);
    if (!CreateDirectoryW(path.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) return {};
    return path;
}
Text pcReport() {
    Text out=pick(L"PC REPORT\r\n\r\n",L"ОТЧЁТ О ПК\r\n\r\n");
    out+=query(L"SELECT Caption,Version,BuildNumber FROM Win32_OperatingSystem",{L"Caption",L"Version",L"BuildNumber"});
    out+=L"CPU: "+regText(HKEY_LOCAL_MACHINE,LR"(HARDWARE\DESCRIPTION\System\CentralProcessor\0)",L"ProcessorNameString")+L"\r\n";
    out+=pick(L"Logical processors: ",L"Логических процессоров: ")+std::to_wstring(GetActiveProcessorCount(ALL_PROCESSOR_GROUPS))+L"\r\n";
    MEMORYSTATUSEX mem{sizeof(mem)};
    if (GlobalMemoryStatusEx(&mem)) out+=L"RAM: "+std::to_wstring(mem.ullTotalPhys/(1024*1024))+L" MiB / "+pick(L"available: ",L"доступно: ")+std::to_wstring(mem.ullAvailPhys/(1024*1024))+L" MiB\r\n\r\n";
    out+=L"GPU / DRIVERS\r\n"+query(L"SELECT Name,DriverVersion FROM Win32_VideoController",{L"Name",L"DriverVersion"});
    out+=L"NETWORK / DRIVERS\r\n"+query(L"SELECT DeviceName,DriverVersion FROM Win32_PnPSignedDriver WHERE DeviceClass='NET'",{L"DeviceName",L"DriverVersion"});
    return out;
}
Text impactLabel(const Tweak& t) {
    if (t.id==L"power-plan") return pick(L"Power",L"Питание");
    if (t.id==L"dark-theme" || t.id==L"visual-effects" || t.id==L"explorer-folders" || t.id==L"taskbar-start" ||
        t.id==L"context-menu" || t.id==L"oem-info" || t.id==L"pow-menu" || t.id==L"pack-volume-label") return pick(L"Appearance",L"Оформление");
    if (t.id.starts_with(L"privacy-") || t.id.starts_with(L"pack-service-") || t.id.starts_with(L"pack-task-") ||
        t.id==L"mmcss-off" || t.id==L"game-dvr" || t.id==L"pack-disk-index-feature" ||
        t.id==L"uwp-background" || t.id==L"guide-background" || t.id==L"remote-help") return pick(L"Function change",L"Изменение функций");
    if (t.category==L"Input" && t.id!=L"raw-mouse") return pick(L"Input",L"Ввод");
    return pick(L"Experimental",L"Экспериментальный");
}
Text impactExplanation(const Tweak& t) {
    Text out=pick(L"Type: ",L"Тип: ")+impactLabel(t)+L"\r\n";
    for (const auto& target:t.targets) if (target.service) {
        const auto name=target.path.substr(target.path.find_last_of(L'\\')+1);
        const std::map<Text,Text> effects={
            {L"Spooler",pick(L"Printing and print queues",L"Печать и очереди печати")},
            {L"Themes",pick(L"Windows themes",L"Темы оформления Windows")},
            {L"WSearch",pick(L"Indexing and indexed file search",L"Индексация и поиск файлов по индексу")},
            {L"DPS",pick(L"Windows diagnostic troubleshooting",L"Диагностика неполадок Windows")},
            {L"RmSvc",pick(L"Radio and wireless device management",L"Управление радиомодулями")},
            {L"SessionEnv",pick(L"Remote Desktop configuration",L"Настройка удалённого рабочего стола")},
            {L"GameInputSvc",pick(L"Games and input devices using GameInput",L"Игры и устройства с GameInput")}};
        const auto effect=effects.find(name);
        out+=pick(L"Changing this service affects: ",L"Изменение службы затрагивает: ")+(effect==effects.end()?name:effect->second)+L".\r\n";
    }
    if (t.id==L"game-dvr") out+=pick(L"Disables Windows game recording and clips.\r\n",L"Отключает запись игр и клипов средствами Windows.\r\n");
    if (t.id==L"mmcss-off") out+=pick(L"Disables multimedia task scheduling; audio/video behavior can change.\r\n",L"Отключает планирование мультимедийных задач; может измениться работа звука и видео.\r\n");
    if (t.binding!=Binding::None || t.id==L"power-plan" || t.category==L"System" || t.category==L"Network")
        out+=pick(L"Registry verification does not measure performance or driver behavior.\r\n",L"Проверка значений не измеряет быстродействие и поведение драйвера.\r\n");
    return out;
}
Text compatibility(const Tweak& t,const Report& r) {
    if (r.state==State::Unavailable || r.state==State::Error) return pick(L"Availability: not confirmed\r\n",L"Доступность: не подтверждена\r\n");
    Text result=pick(L"Availability: target settings are readable",L"Доступность: целевые настройки читаются");
    if (!t.deviceName.empty()) result+=L" / "+t.deviceName;
    return result+L"\r\n";
}
Snapshot captureState(const std::vector<Tweak>& tweaks,const std::vector<Report>& reports) {
    (void)tweaks; (void)reports;
    Snapshot out;
    for (const auto& tweak : configuredCatalog()) out[tweak.id] = currentValues(tweak);
    return out;
}
Text compareState(const Snapshot& before,const Snapshot& after) {
    if (before.empty()) return pick(L"No previous snapshot. A baseline is saved at each launch.\r\n",L"Прошлого снимка нет. Базовое состояние сохраняется при каждом запуске.\r\n");
    Text out;std::set<Text> ids;for(const auto& [id,v]:before)ids.insert(id);for(const auto& [id,v]:after)ids.insert(id);
    size_t count=0;
    for(const auto& id:ids) {
        auto a=before.find(id),b=after.find(id);
        if(a!=before.end()&&b!=after.end()&&a->second==b->second)continue;
        ++count;out+=id+L"\r\nBEFORE / БЫЛО\r\n"+(a==before.end()?L"(absent)":a->second)+L"\r\nNOW / СЕЙЧАС\r\n"+(b==after.end()?L"(absent)":b->second)+L"\r\n\r\n";
    }
    return pick(L"Changed entries: ",L"Изменённых записей: ")+std::to_wstring(count)+L"\r\n\r\n"+out;
}
std::optional<Snapshot> loadState(Text& error) {
    const auto dir=featureDataDirectory();if(dir.empty()){error=L"Could not open data directory";return {};}
    auto file=CreateFileW((dir+L"\\state-v2.txt").c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if(file==INVALID_HANDLE_VALUE){if(GetLastError()==ERROR_FILE_NOT_FOUND)return Snapshot{};error=windowsError(GetLastError());return {};}
    LARGE_INTEGER size{};if(!GetFileSizeEx(file,&size)||size.QuadPart<1||size.QuadPart>16*1024*1024){CloseHandle(file);error=L"Invalid snapshot size";return {};}
    std::string bytes(static_cast<size_t>(size.QuadPart),'\0');DWORD read=0;bool ok=ReadFile(file,bytes.data(),static_cast<DWORD>(bytes.size()),&read,nullptr)&&read==bytes.size();CloseHandle(file);
    if(!ok){error=L"Could not read snapshot";return {};}
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),static_cast<int>(bytes.size()),nullptr,0);
    Text text(n,L'\0');if(n)MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),static_cast<int>(bytes.size()),text.data(),n);
    auto result=decodeState(text);if(!result)error=L"Invalid snapshot format";return result;
}
bool saveState(const Snapshot& state,Text& error){if(!decodeState(encodeState(state))){error=L"Snapshot exceeds supported limits";return false;}auto dir=featureDataDirectory();if(dir.empty()){error=L"Could not open data directory";return false;}return writeTextFile(dir+L"\\state-v2.txt",encodeState(state),error);}
std::set<Text> favoriteIds(){std::set<Text> result;auto value=regText(HKEY_CURRENT_USER,LR"(Software\WindowsPackTweaker)",L"FavoritesV1");std::wistringstream in(value);Text id;while(in>>id)if(std::ranges::find(catalog(),id,&Tweak::id)!=catalog().end())result.insert(id);return result;}
bool saveFavoriteIds(const std::set<Text>& ids){Text value;for(const auto& id:ids){if(std::ranges::find(catalog(),id,&Tweak::id)==catalog().end())return false;value+=id+L"\n";}return !RegSetKeyValueW(HKEY_CURRENT_USER,LR"(Software\WindowsPackTweaker)",L"FavoritesV1",REG_SZ,value.c_str(),static_cast<DWORD>((value.size()+1)*2));}
bool editProfileMetadata(HWND parent,Text& name,Text& description) {
    WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=metadataProc;cls.lpszClassName=L"TweakGrid.ProfileMetadata";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);
    RegisterClassW(&cls);MetadataDialog data;data.initialName=name;data.initialDescription=description;
    RECT rect{};GetWindowRect(parent,&rect);
    auto window=CreateWindowExW(WS_EX_DLGMODALFRAME,cls.lpszClassName,pick(L"Profile details",L"Описание профиля").c_str(),WS_CAPTION|WS_SYSMENU,rect.left+80,rect.top+90,520,300,parent,nullptr,cls.hInstance,&data);
    if(!window)return false;EnableWindow(parent,FALSE);ShowWindow(window,SW_SHOW);MSG message{};
    while(!data.done){auto status=GetMessageW(&message,nullptr,0,0);if(status<=0){if(status==0)PostQuitMessage(static_cast<int>(message.wParam));break;}if(!IsDialogMessageW(window,&message)){TranslateMessage(&message);DispatchMessageW(&message);}}
    if(data.accepted){name=controlText(data.name);description=controlText(data.description);}
    DestroyWindow(window);EnableWindow(parent,TRUE);SetActiveWindow(parent);return data.accepted;
}
bool featuresSelfTest() {
    const Snapshot sample{{L"a",L"quoted \"value\"\r\nnext"},{L"b",L"unchanged"}};
    auto restored=decodeState(encodeState(sample));auto changed=sample;changed[L"a"]=L"different";
    if (!restored || *restored!=sample || decodeState(L"broken") ||
        compareState(sample,sample).find(L"0")==Text::npos || compareState(sample,changed).find(L"different")==Text::npos) return false;
    if (decodeState(L"TWEAKGRID STATE 2\n\"a\" \"first\"\n\"a\" \"duplicate\"\n") ||
        decodeState(L"TWEAKGRID STATE 2\n\"missing value\"") ||
        decodeState(Text(L"TWEAKGRID STATE 2\n") + L'\0')) return false;
    Snapshot oversized;
    for (int i=0;i<513;++i) oversized[std::to_wstring(i)]=L"value";
    if (decodeState(encodeState(oversized))) return false;
    WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=metadataProc;
    cls.lpszClassName=L"TweakGrid.MetadataRegression";RegisterClassW(&cls);
    MetadataDialog data;
    auto window=CreateWindowExW(0,cls.lpszClassName,L"Metadata test",WS_OVERLAPPED,0,0,520,300,nullptr,nullptr,cls.hInstance,&data);
    if (!window) return false;
    SetWindowTextW(data.name,L"Test profile / профиль");
    SetWindowTextW(data.description,L"Line one\r\nLine two");
    SendMessageW(window,WM_COMMAND,IDOK,0);
    const bool passed=data.done&&data.accepted&&controlText(data.name)==L"Test profile / профиль"&&
        controlText(data.description)==L"Line one\r\nLine two";
    DestroyWindow(window);return passed;
}
