#include "engine.hpp"
#include "bundle.hpp"
#include "tools.hpp"
#include "locale.hpp"
#include "brand.hpp"
#include "pack.hpp"
#include "nvidia.hpp"
#include "setup_queue.hpp"
#include "eye.hpp"
#include "features.hpp"
#include <atomic>
#include <mutex>

#include <commctrl.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <uxtheme.h>
#include <array>
#include <map>
#include <set>
#include <utility>
#include <future>
#include <chrono>

namespace {
constexpr COLORREF black = RGB(0, 0, 0);
constexpr COLORREF panel = RGB(0, 0, 0);
constexpr COLORREF border = RGB(61, 61, 61);
constexpr COLORREF headerBg = RGB(17, 17, 17);
constexpr COLORREF orange = RGB(255, 100, 45);
constexpr COLORREF white = RGB(235, 235, 235);
constexpr COLORREF dim = RGB(162, 162, 162);
constexpr COLORREF green = RGB(116, 208, 154);
constexpr COLORREF red = RGB(255, 128, 120);
constexpr COLORREF amber = RGB(255, 184, 100);
constexpr wchar_t windowClass[] = L"TweakGrid.Main";
constexpr wchar_t tweakFilter[] = L"Tweak profiles (*.relic)\0*.relic\0All files\0*.*\0";
constexpr wchar_t tweakFilterRu[] = L"Профили твиков (*.relic)\0*.relic\0Все файлы\0*.*\0";
constexpr wchar_t irqFilter[] = L"IRQ profiles (*.relicirq)\0*.relicirq\0All files\0*.*\0";
constexpr wchar_t irqFilterRu[] = L"Профили IRQ (*.relicirq)\0*.relicirq\0Все файлы\0*.*\0";
constexpr UINT_PTR packTimer = 1;
constexpr UINT_PTR setupTimer = 2;
constexpr UINT_PTR eyeTimer = 3;
constexpr UINT_PTR progressTimer = 4;
constexpr wchar_t eyePreferences[] = LR"(SOFTWARE\WindowsPackTweaker)";
bool darkCombo(int id);

enum Id { SettingsTab = 100, IrqTab, PreviewTab, JournalTab, DeviceLaunch, SettingsList, DeviceList, Details, Journal,
          Refresh, Apply, CheckIrq, ApplyIrq, EditValues, Undo, UndoIrq, Parameter, ValueInput, Stage, Remove, Reset,
          LoadProfile, SaveProfile, LoadIrq, SaveIrq, UndoBatch,
          LanguageEnglish, LanguageRussian, AuthorLink,
          PackTab, PackRefresh, PackToolList, PackOpen, Activation, CruOpen, CruReset, CruRestart,
          PackNetwork, PackApps, PackTasks, PackAppList, PackAppRemove, PackAppStore, PackNotifications,
          PackAppInstall, NvidiaApply, NvidiaCheck, NvidiaUndo,
          SetupTab, HistoryTab, SetupList, SetupRun, SetupCapture, SetupRemove, SetupVerify,
          SetupRemoveStep, SetupAddApp, SetupAddV4, SetupAddDriver,
          HistoryList, HistoryRestore, HistoryRefresh, FindTweak, FilterState, FilterHardware, FilterRestart,
          EthernetTarget, NvidiaTarget, More, Options, ToggleFilters, PackAppsMode, PackNvidiaMode, PackToolsMode, PackInventory,
          PreviewBack, ResetFilters, ToggleEye, ToggleEyeMotion,
          PcReport, StateChanges, SaveBaseline, ExportDiagnostic, ToggleFavorite, FavoriteFilter,
          RecoveryTab, CancelWork, HardwareNav, SystemNav, AdvancedMode, TechnicalDetails, WindowsTools,
          CpuStart = 300 };
bool darkCombo(int id) {
    return id == PackToolList || id == PackAppList || id == FilterState || id == FilterHardware ||
        id == FilterRestart || id == EthernetTarget || id == NvidiaTarget;
}
enum class Page { Settings, Irq, Preview, Journal, Pack, Setup, History, Report, Recovery, Hardware, System };
enum class PackMode { Apps, Nvidia, Tools };
struct MenuAction { int id; const wchar_t* label; bool enabled = true; };

std::optional<bool> eyePreference(const wchar_t* name) {
    DWORD value = 0, length = sizeof(value);
    if (RegGetValueW(HKEY_CURRENT_USER, eyePreferences, name, RRF_RT_REG_DWORD,
                     nullptr, &value, &length) != ERROR_SUCCESS) return {};
    return value != 0;
}

struct Startup {
    std::vector<Text> selected;
    Text sid;
    bool autoApply = false;
    Text irqDevice;
    Text irqProcessors;
    Text edits;
    Text undo;
    std::optional<size_t> undoField;
    bool relicus = false;
    Text previewStamp;
    std::optional<Language> language;
    Text history;
    bool openSetup = false;
    bool runSetup = false;
    bool testUi = false;
    bool openRecovery = false;
};

Text executable() {
    wchar_t buffer[32768]{};
    const auto length = GetModuleFileNameW(nullptr, buffer, 32768);
    return length && length < 32768 ? Text(buffer, length) : Text{};
}

Text windowText(HWND control) {
    const auto size = GetWindowTextLengthW(control);
    Text text(size + 1, L'\0');
    GetWindowTextW(control, text.data(), size + 1);
    text.resize(size);
    return text;
}

void setText(HWND control, const Text& text) {
    SetWindowTextW(control, text.c_str());
}

void drawText(HDC dc, const Text& value, RECT rect, COLORREF color, HFONT font, UINT flags) {
    const auto oldFont = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, value.c_str(), static_cast<int>(value.size()), &rect, flags | DT_NOPREFIX);
    SelectObject(dc, oldFont);
}

void fill(HDC dc, const RECT& rect, COLORREF color) {
    const auto brush = CreateSolidBrush(color);
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
}

COLORREF stateColor(State state) {
    switch (state) {
    case State::Match: return green;
    case State::Pending: case State::SessionDiffers: case State::Partial: return amber;
    case State::Error: case State::Unavailable: return red;
    default: return dim;
    }
}

class App {
    HINSTANCE instance_;
    Startup startup_;
    HWND window_ = nullptr;
    HWND tabs_[3]{}, more_ = nullptr, options_ = nullptr, filters_ = nullptr, previewBack_ = nullptr;
    HWND launch_ = nullptr, settings_ = nullptr, devices_ = nullptr, details_ = nullptr, journal_ = nullptr;
    HWND refresh_ = nullptr, apply_ = nullptr, checkIrq_ = nullptr, applyIrq_ = nullptr;
    HWND undoIrq_ = nullptr;
    HWND parameter_ = nullptr, valueInput_ = nullptr, stage_ = nullptr, remove_ = nullptr, reset_ = nullptr;
    HWND loadIrq_ = nullptr, saveIrq_ = nullptr;
    HWND authorLink_ = nullptr, packModes_[3]{};
    HWND packToolList_ = nullptr, packOpen_ = nullptr, cruOpen_ = nullptr, packAppList_ = nullptr;
    HWND packAppInstall_ = nullptr, nvidiaApply_ = nullptr, nvidiaCheck_ = nullptr, nvidiaUndo_ = nullptr;
    std::optional<DWORD> installedApps_;
    NvidiaV4Report nvidia_;
    HANDLE installer_ = nullptr, nvidiaWorker_ = nullptr;
    size_t installingApp_ = 0;
    bool restoringNvidia_ = false;
    HWND search_ = nullptr, stateFilter_ = nullptr, hardwareFilter_ = nullptr, restartFilter_ = nullptr;
    HWND driverCombo_[2]{}, driverLabels_[2]{};
    PackMode packMode_ = PackMode::Apps;
    bool filtersShown_ = false, showPackContents_ = false;
    std::array<std::vector<DriverDevice>, 2> driverChoices_;
    std::vector<size_t> visibleRows_;
    std::vector<bool> marked_;
    HWND setupList_ = nullptr, setupRun_ = nullptr, setupCapture_ = nullptr, setupAddApp_ = nullptr;
    HWND historyList_ = nullptr, historyRestore_ = nullptr, historyRefresh_ = nullptr;
    std::vector<SetupStep> setup_;
    std::vector<SetupStep> setupStored_;
    std::vector<Text> setupRows_;
    std::vector<Batch> history_;
    bool setupRunning_ = false, queueBusy_ = false, setupReadable_ = true;
    HANDLE setupProcess_ = nullptr;
    HANDLE setupLock_ = nullptr;
    Text activeSetup_;
    Text historyPreviewStamp_;
    std::vector<std::pair<HWND, Text>> labels_;
    struct ColumnLabel { HWND window; int index; const wchar_t* label; };
    std::vector<ColumnLabel> columns_;
    std::array<HWND, 64> processors_{};
    uint64_t irqMask_ = 0;
    HIMAGELIST boxes_ = nullptr;
    HBRUSH pane_ = CreateSolidBrush(panel);
    HFONT normal_ = nullptr, small_ = nullptr, title_ = nullptr, heading_ = nullptr, mono_ = nullptr, linkFont_ = nullptr;
    HFONT eyeSmall_ = nullptr, eyeLarge_ = nullptr;
    bool eyeVisible_ = eyePreference(L"EyeVisible").value_or(true);
    bool eyeMotion_ = eyePreference(L"EyeMotion").value_or(true);
    bool eyeTimerRunning_ = false;
    ULONGLONG eyeStarted_ = GetTickCount64(), eyeElapsed_ = 0;
    HANDLE fontResource_ = nullptr;
    Text fontFamily_ = L"Consolas";
    Page page_ = Page::Settings;
    bool populating_ = false;
    bool editing_ = false;
    int editorRow_ = -1;
    int dpi_ = 96;
    DWORD deviceError_ = ERROR_SUCCESS;
    const bool admin_ = isAdmin();
    std::vector<Device> available_;
    std::vector<Report> reports_;
    std::vector<Tweak> working_ = configuredCatalog();
    std::map<std::pair<size_t, size_t>, Text> edits_;
    std::vector<Text> results_;
    std::vector<bool> resultErrors_;
    std::vector<bool> conflicts_;
    Text journalText_;
    Text footer_;
    Text profileNotes_;
    Text irqProfileNotes_;
    Text previewStamp_;
    std::map<Text, uint64_t> draftIrq_;

    #include "design-ui.inc"
    #include "features-ui.inc"
    bool taskBusy_ = false;
    bool deferredSetup_ = false;
    template<class Work> std::invoke_result_t<Work> runTask(Work work, bool cancellable = false) {
        canCancel_ = cancellable;
        if (!setupRunning_) { cancelRequested_ = false; operationStarted_ = GetTickCount64(); }
        workDone_ = 0; workTotal_ = 0;
        { std::lock_guard lock(workMutex_); workStep_ = tr(L"Checking"); }
        struct BusyGuard {
            bool& busy;
            bool& deferred;
            HWND window;
            std::vector<HWND> enabled;
            std::function<void()> finish;
            BusyGuard(bool& b, bool& d, HWND w, std::function<void()> f) : busy(b), deferred(d), window(w), finish(std::move(f)) {
                busy = true;
                EnumChildWindows(window, [](HWND child, LPARAM data) -> BOOL {
                    auto& controls = *reinterpret_cast<std::vector<HWND>*>(data);
                    if (IsWindowEnabled(child)) { controls.push_back(child); EnableWindow(child, FALSE); }
                    return TRUE;
                }, reinterpret_cast<LPARAM>(&enabled));
            }
            ~BusyGuard() {
                busy = false;
                for (auto child : enabled) if (IsWindow(child)) EnableWindow(child, TRUE);
                if (std::exchange(deferred, false) && IsWindow(window))
                    PostMessageW(window, WM_APP + 10, 0, 0);
                finish();
            }
        } guard(taskBusy_, deferredSetup_, window_, [this] { canCancel_ = false; if (!setupRunning_) footer_ = tr(L"Ready"); layout(); });
        if (cancelWork_ && (cancellable || setupRunning_)) EnableWindow(cancelWork_, TRUE);
        layout();
        auto job = std::async(std::launch::async, std::move(work));
        // Keep painting and moving the window, but reject edits while a snapshot
        // is being used by the worker. All result rendering stays on this thread.
        while (job.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) {
            MsgWaitForMultipleObjectsEx(0, nullptr, 25, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            MSG message{};
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
                if (message.message == WM_QUIT) {
                    job.wait(); PostQuitMessage(static_cast<int>(message.wParam));
                    return job.get();
                }
                TranslateMessage(&message); DispatchMessageW(&message);
            }
        }
        return job.get();
    }
    bool operationActive() const {
        return taskBusy_ || setupRunning_ || installer_ || nvidiaWorker_ || setupProcess_;
    }

    int px(int n) const { return MulDiv(n, dpi_, 96); }
    bool russian() const { return uiLanguage() == Language::Russian; }
    const wchar_t* fileFilter(const wchar_t* english, const wchar_t* russianText) const {
        return russian() ? russianText : english;
    }
    DWORD cpuCount() const { return GetActiveProcessorGroupCount() == 1 ? GetActiveProcessorCount(0) : 0; }
    int cpuRows() const { return static_cast<int>((cpuCount() + 7) / 8); }
    void loadFont() {
        for (const auto& pair : {std::pair{startup_.relicus ? Asset::Relicus : Asset::CpMono,
                                         startup_.relicus ? L"LLG_Relicus" : L"CPMono_v07 Plain"},
                                 std::pair{Asset::CpMono, L"CPMono_v07 Plain"}}) {
            const auto bytes = asset(pair.first);
            DWORD fonts = 0;
            if (!bytes.empty() && (fontResource_ = AddFontMemResourceEx(const_cast<BYTE*>(bytes.data()),
                    static_cast<DWORD>(bytes.size()), nullptr, &fonts))) {
                fontFamily_ = pair.second;
                return;
            }
        }
    }
    HWND child(const wchar_t* klass, const wchar_t* name, DWORD style, int id, DWORD extended = 0) {
        auto control = CreateWindowExW(extended, klass, name, WS_CHILD | style,
                                       0, 0, 1, 1, window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                       instance_, nullptr);
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(normal_), FALSE);
        return control;
    }
    HWND button(const wchar_t* text, int id) {
        const auto control = child(L"BUTTON", tr(text), BS_OWNERDRAW | WS_TABSTOP, id);
        if (id < CpuStart) labels_.push_back({control, text});
        return control;
    }
    HWND list(int id, bool checks) {
        auto control = child(WC_LISTVIEWW, L"", LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS |
                             LVS_SHAREIMAGELISTS | WS_TABSTOP, id);
        const DWORD flags = LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP |
                            (checks ? LVS_EX_CHECKBOXES : 0);
        ListView_SetExtendedListViewStyle(control, flags);
        ListView_SetBkColor(control, panel);
        ListView_SetTextBkColor(control, panel);
        ListView_SetTextColor(control, white);
        SetWindowTheme(control, L"DarkMode_Explorer", nullptr);
        const auto header = ListView_GetHeader(control);
        SetWindowTheme(header, L"", L"");
        SetWindowSubclass(header, paintListHeader, 1, reinterpret_cast<DWORD_PTR>(this));
        if (checks) updateCheckboxes(control);
        return control;
    }
    static LRESULT CALLBACK paintListHeader(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
                                             UINT_PTR, DWORD_PTR app) {
        if (message == WM_ERASEBKGND) return 1;
        if (message != WM_PAINT) return DefSubclassProc(window, message, wParam, lParam);
        const auto& self = *reinterpret_cast<App*>(app);
        PAINTSTRUCT paint{};
        const auto dc = BeginPaint(window, &paint);
        RECT area{};
        GetClientRect(window, &area);
        fill(dc, area, headerBg);
        for (int i = 0; i < Header_GetItemCount(window); ++i) {
            RECT column{};
            if (!Header_GetItemRect(window, i, &column)) continue;
            wchar_t label[128]{};
            HDITEMW item{};
            item.mask = HDI_TEXT;
            item.pszText = label;
            item.cchTextMax = static_cast<int>(std::size(label));
            Header_GetItem(window, i, &item);
            fill(dc, {column.right - 1, column.top, column.right, column.bottom}, border);
            column.left += self.px(7);
            drawText(dc, label, column, dim, self.small_, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
        fill(dc, {area.left, area.bottom - 1, area.right, area.bottom}, border);
        EndPaint(window, &paint);
        return 0;
    }
    void updateCheckboxes(HWND list) {
        const int size = px(18);
        const auto images = ImageList_Create(size, size, ILC_COLOR24, 2, 0);
        if (!images) return;
        const auto screen = GetDC(window_);
        const auto memory = CreateCompatibleDC(screen);
        const auto bitmap = CreateCompatibleBitmap(screen, size, size);
        const auto old = SelectObject(memory, bitmap);
        for (bool checked : {false, true}) {
            fill(memory, {0, 0, size, size}, black);
            fill(memory, {px(3), px(3), size - px(3), size - px(3)}, checked ? orange : dim);
            fill(memory, {px(4), px(4), size - px(4), size - px(4)}, checked ? orange : black);
            if (checked) {
                const auto pen = CreatePen(PS_SOLID, std::max(1, px(1)), black);
                const auto saved = SelectObject(memory, pen);
                MoveToEx(memory, px(5), px(9), nullptr);
                LineTo(memory, px(8), px(12));
                LineTo(memory, px(13), px(6));
                SelectObject(memory, saved);
                DeleteObject(pen);
            }
            ImageList_Add(images, bitmap, nullptr);
        }
        SelectObject(memory, old);
        DeleteObject(bitmap);
        DeleteDC(memory);
        ReleaseDC(window_, screen);
        const auto previous = ListView_SetImageList(list, images, LVSIL_STATE);
        if (previous) ImageList_Destroy(previous);
        boxes_ = images;
    }
    void column(HWND list, int index, const wchar_t* text, int width) {
        LVCOLUMNW column{};
        column.mask = LVCF_TEXT | LVCF_WIDTH;
        column.pszText = const_cast<wchar_t*>(tr(text));
        column.cx = px(width);
        ListView_InsertColumn(list, index, &column);
        columns_.push_back({list, index, text});
    }
    void addRow(HWND list, int index, const Text& name) {
        LVITEMW item{};
        item.mask = LVIF_TEXT;
        item.iItem = index;
        item.pszText = const_cast<wchar_t*>(name.c_str());
        ListView_InsertItem(list, &item);
    }
    void cell(HWND list, int row, int col, const Text& value) {
        ListView_SetItemText(list, row, col, const_cast<wchar_t*>(value.c_str()));
    }
    int selectedRow(HWND list) const { return ListView_GetNextItem(list, -1, LVNI_SELECTED); }
    void select(HWND list, int i) {
        if (i < 0 || i >= ListView_GetItemCount(list)) return;
        ListView_SetItemState(list, i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(list, i, FALSE);
    }
    HFONT font(int height, int weight, const wchar_t* family, bool underline = false) {
        return CreateFontW(-px(height), 0, 0, 0, weight, FALSE, underline, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, family);
    }
    void createFonts() {
        const auto uiFamily = L"Segoe UI";
        normal_ = font(15, FW_NORMAL, uiFamily);
        small_ = font(13, FW_NORMAL, uiFamily);
        title_ = font(23, FW_NORMAL, fontFamily_.c_str());
        heading_ = font(15, FW_NORMAL, uiFamily);
        mono_ = font(14, FW_NORMAL, L"Consolas");
        linkFont_ = font(13, FW_NORMAL, L"Segoe UI", true);
        eyeSmall_ = font(4, FW_NORMAL, L"Consolas");
        eyeLarge_ = font(10, FW_NORMAL, L"Consolas");
    }
    void destroyFonts() {
        for (auto font : {normal_, small_, title_, heading_, mono_, linkFont_, eyeSmall_, eyeLarge_})
            if (font) DeleteObject(font);
    }
    void updateFonts() {
        const auto oldFonts = {normal_, title_, heading_, small_, mono_, linkFont_, eyeSmall_, eyeLarge_};
        createFonts();
        EnumChildWindows(window_, [](HWND control, LPARAM data) -> BOOL {
            auto& app = *reinterpret_cast<App*>(data);
            const int id = GetDlgCtrlID(control);
            const auto font = id == Details || id == Journal ? app.mono_ : app.normal_;
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
            return TRUE;
        }, reinterpret_cast<LPARAM>(this));
        for (auto font : oldFonts) DeleteObject(font);
        updateCheckboxes(settings_);
    }
    void updateLanguage(Language language) {
        if (language == uiLanguage()) return;
        const bool saved = setUiLanguage(language, true);
        updateFonts();
        for (const auto& [control, label] : labels_) setText(control, tr(label.c_str()));
        for (const auto& item : columns_) {
            LVCOLUMNW column{};
            column.mask = LVCF_TEXT;
            column.pszText = const_cast<wchar_t*>(tr(item.label));
            ListView_SetColumn(item.window, item.index, &column);
            InvalidateRect(ListView_GetHeader(item.window), nullptr, TRUE);
        }
        for (size_t i = 0; i < available_.size(); ++i)
            cell(devices_, static_cast<int>(i), 1, draftIrq_.contains(available_[i].id) ?
                 tr(L"Staged") : localizedText(deviceSummary(available_[i])));
        footer_.clear();
        editorRow_ = -1;
        populatePackTools();
        populateFilters();
        populateDriverChoices();
        setPage(page_);
        refreshSettings(false);
        updateCount();
        if(page_==Page::System)openSystem();
        if (!saved) showError(tr(L"Could not save the language preference."));
    }
    LONG textWidth(const Text& text, HFONT font) {
        const auto dc = GetDC(window_);
        const auto previous = SelectObject(dc, font);
        SIZE size{};
        GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()), &size);
        SelectObject(dc, previous);
        ReleaseDC(window_, dc);
        return size.cx;
    }
    void create() {
        dpi_ = GetDpiForWindow(window_);
        loadFont();
        createFonts();
        progress_ = child(PROGRESS_CLASSW, L"", PBS_SMOOTH, 290);
        cancelWork_ = button(L"STOP AFTER STEP", CancelWork);
        SetTimer(window_, progressTimer, 200, nullptr);
        const BOOL dark = TRUE;
        DwmSetWindowAttribute(window_, 20, &dark, sizeof(dark));
        tabs_[0] = button(L"Tweaks", SettingsTab);
        tabs_[1] = button(L"Applications", PackTab);
        tabs_[2] = button(L"Queue", SetupTab);
        more_ = button(L"MORE", More);
        authorLink_ = button(brand::telegram, AuthorLink);
        launch_ = button(L"BYND-TOOL", DeviceLaunch);
        options_ = button(L"OPTIONS", Options);
        filters_ = button(L"FILTERS", ToggleFilters);
        previewBack_ = button(L"BACK TO TWEAKS", PreviewBack);
        settings_ = list(SettingsList, true);
        column(settings_, 0, L"Tweak", 280);
        column(settings_, 1, L"Status", 140);
        column(settings_, 2, L"Type", 140);
        column(settings_, 3, L"★", 42);
        devices_ = list(DeviceList, false);
        column(devices_, 0, L"PCI Device", 330);
        column(devices_, 1, L"IRQ Policy", 250);
        setupList_ = list(SetupList, false);
        column(setupList_, 0, L"Step", 330);
        column(setupList_, 1, L"Status", 170);
        historyList_ = list(HistoryList, false);
        column(historyList_, 0, L"Date", 220);
        column(historyList_, 1, L"Status", 170);
        search_ = child(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, FindTweak, WS_EX_CLIENTEDGE);
        constexpr DWORD combo = CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_TABSTOP | WS_VSCROLL;
        stateFilter_ = child(L"COMBOBOX", L"", combo, FilterState);
        hardwareFilter_ = child(L"COMBOBOX", L"", combo, FilterHardware);
        restartFilter_ = child(L"COMBOBOX", L"", combo, FilterRestart);
        driverCombo_[0] = child(L"COMBOBOX", L"", combo, EthernetTarget);
        driverCombo_[1] = child(L"COMBOBOX", L"", combo, NvidiaTarget);
        driverLabels_[0] = child(L"STATIC", L"ETHERNET", SS_CENTERIMAGE, 0);
        driverLabels_[1] = child(L"STATIC", L"NVIDIA", SS_CENTERIMAGE, 0);
        for (auto control : {search_, stateFilter_, hardwareFilter_, restartFilter_, driverCombo_[0], driverCombo_[1]})
            SetWindowTheme(control, L"DarkMode_Explorer", nullptr);
        const DWORD textStyle = WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY;
        details_ = child(L"EDIT", L"", textStyle, Details);
        journal_ = child(L"EDIT", L"", textStyle, Journal);
        for (auto control : {details_, journal_}) {
            SetWindowTheme(control, L"DarkMode_Explorer", nullptr);
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(mono_), FALSE);
            SendMessageW(control, EM_SETLIMITTEXT, 1'000'000, 0);
            SendMessageW(control, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(px(12), px(12)));
        }
        refresh_ = button(L"REFRESH", Refresh);
        apply_ = button(L"APPLY SELECTED", Apply);
        checkIrq_ = button(L"CHECK MASK", CheckIrq);
        applyIrq_ = button(L"APPLY MASK", ApplyIrq);
        undoIrq_ = button(L"UNDO", UndoIrq);
        parameter_ = child(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, Parameter);
        valueInput_ = child(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, ValueInput, WS_EX_CLIENTEDGE);
        SendMessageW(valueInput_, EM_SETLIMITTEXT, 32, 0);
        SetWindowTheme(parameter_, L"DarkMode_Explorer", nullptr);
        SetWindowTheme(valueInput_, L"DarkMode_Explorer", nullptr);
        stage_ = button(L"QUEUE", Stage);
        remove_ = button(L"REMOVE", Remove);
        reset_ = button(L"RESET", Reset);
        loadIrq_ = button(L"LOAD IRQ", LoadIrq);
        saveIrq_ = button(L"SAVE IRQ", SaveIrq);
        packModes_[0] = button(L"APPS", PackAppsMode);
        packModes_[1] = button(L"NVIDIA", PackNvidiaMode);
        packModes_[2] = button(L"TOOLS", PackToolsMode);
        cruOpen_ = button(L"CRU", CruOpen);
        packToolList_ = child(L"COMBOBOX", L"", CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS |
                              WS_TABSTOP | WS_VSCROLL, PackToolList);
        SetWindowTheme(packToolList_, L"DarkMode_Explorer", nullptr);
        packOpen_ = button(L"OPEN TOOL", PackOpen);
        packAppList_ = child(L"COMBOBOX", L"", CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS |
                             WS_TABSTOP | WS_VSCROLL, PackAppList);
        SetWindowTheme(packAppList_, L"DarkMode_Explorer", nullptr);
        packAppInstall_ = button(L"INSTALL APP", PackAppInstall);
        nvidiaApply_ = button(L"APPLY V4", NvidiaApply);
        nvidiaCheck_ = button(L"CHECK V4", NvidiaCheck);
        nvidiaUndo_ = button(L"UNDO V4", NvidiaUndo);
        setupRun_ = button(L"RUN / RESUME", SetupRun);
        setupCapture_ = button(L"ADD TO SETUP", SetupCapture);
        setupAddApp_ = button(L"ADD APP TO SETUP", SetupAddApp);
        historyRestore_ = button(L"RESTORE SELECTED", HistoryRestore);
        historyRefresh_ = button(L"REFRESH", HistoryRefresh);
        createDesignControls();
        populatePackTools();
        populateFilters();
        populateDriverChoices();
        for (DWORD i = 0; i < std::min<DWORD>(cpuCount(), processors_.size()); ++i) {
            const auto label = L"CPU " + std::to_wstring(i);
            processors_[i] = button(label.c_str(), CpuStart + i);
        }
        if(!startup_.irqDevice.empty() || startup_.undoField)advancedMode_=true;
        for(const auto& id:startup_.selected){const auto item=std::ranges::find(working_,id,&Tweak::id);if(item!=working_.end()&&advancedTweak(*item))advancedMode_=true;}
        if(!startup_.undo.empty()){const auto item=std::ranges::find(working_,startup_.undo,&Tweak::id);if(item!=working_.end()&&advancedTweak(*item))advancedMode_=true;}
        restoreQueuedEdits();
        populateSettings();
        auto initialPage = startup_.openSetup ? Page::Setup : !startup_.history.empty() ? Page::History : Page::Settings;
        if (initialPage == Page::Settings && !startup_.autoApply && startup_.undo.empty() && startup_.irqDevice.empty()) {
            const auto queue = loadSetupQueue();
            if (queue && std::ranges::any_of(*queue, [](const SetupStep& step) {
                return step.state == SetupState::Pending || step.state == SetupState::Running;
            })) initialPage = Page::Setup;
        }
        setPage(initialPage);
        if (startup_.runSetup && startup_.sid == userSid() && admin_) PostMessageW(window_, WM_COMMAND, SetupRun, 0);
        if (startup_.autoApply) {
            if (admin_ && !startup_.sid.empty() && startup_.sid == userSid()) {
                setPage(Page::Preview);
                if (startup_.previewStamp == previewStamp_) PostMessageW(window_, WM_COMMAND, Apply, 0);
                else note(tr(L"Preview changed after elevation. Review it before applying."));
            } else {
                note(tr(L"Cancelled: elevation changed the Windows account."));
            }
        }
        if (startup_.undo == L"batch" && startup_.sid == userSid() && admin_) {
            setPage(Page::Preview);
            PostMessageW(window_, WM_COMMAND, UndoBatch, 0);
        } else if (!startup_.undo.empty() && !startup_.undo.starts_with(L"irq")) {
            const auto entry = std::ranges::find(working_, startup_.undo, &Tweak::id);
            if (entry != working_.end()) {
                selectSettings(static_cast<size_t>(entry - working_.begin()));
                if (startup_.undoField && *startup_.undoField < entry->targets.size()) {
                    editing_ = true;
                    layout();
                    showEditor(settingsRow());
                    SendMessageW(parameter_, CB_SETCURSEL, *startup_.undoField, 0);
                    showEditor(settingsRow(), true);
                }
                if (startup_.sid == userSid() && admin_) PostMessageW(window_, WM_COMMAND, Undo, 0);
            }
        }
        initializeSnapshot();
        if (startup_.openRecovery) setPage(Page::Recovery);
    }
    void place(HWND control, int x, int y, int w, int h, bool shown = true) {
        MoveWindow(control, x, y, std::max(0, w), std::max(0, h), TRUE);
        ShowWindow(control, shown ? SW_SHOWNA : SW_HIDE);
    }
    void setPage(Page page) {
        if(page==Page::Irq&&!advancedMode_)page=Page::Hardware;
        page_ = page;
        if (page == Page::Irq && available_.empty()) refreshDevices();
        if (page == Page::Journal) setText(journal_, journalText_.empty() ?
            tr(L"No changes this session.") : journalText_);
        if (page == Page::Preview) refreshPreview();
        if (page == Page::Pack || page == Page::Hardware) refreshPack();
        if (page == Page::Setup) openSetupQueue();
        if(page==Page::History||page==Page::Recovery){
            LVCOLUMNW label{};label.mask=LVCF_TEXT;label.pszText=const_cast<wchar_t*>(tr(page==Page::Recovery?L"Restore point":L"Date"));ListView_SetColumn(historyList_,0,&label);
        }
        if (page == Page::History) refreshHistory();
        if (page == Page::Recovery) refreshRecovery();
        if (page == Page::Settings) updateCount();
        layout();
        updateDetail();
    }
    int settingsRow() const {
        const auto row = selectedRow(settings_);
        return row < 0 || static_cast<size_t>(row) >= visibleRows_.size() ? -1 : static_cast<int>(visibleRows_[row]);
    }
    void selectSettings(size_t index) {
        const auto row = std::ranges::find(visibleRows_, index);
        if (row != visibleRows_.end()) select(settings_, static_cast<int>(row - visibleRows_.begin()));
    }
    void markSetting(size_t index, bool value) {
        marked_[index] = value;
        const auto row = std::ranges::find(visibleRows_, index);
        if (row != visibleRows_.end()) ListView_SetCheckState(settings_, row - visibleRows_.begin(), value);
    }
    void fillCombo(HWND control, std::initializer_list<const wchar_t*> labels) {
        const auto old = std::max<LRESULT>(0, SendMessageW(control, CB_GETCURSEL, 0, 0));
        SendMessageW(control, CB_RESETCONTENT, 0, 0);
        for (const auto label : labels)
            SendMessageW(control, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(tr(label)));
        SendMessageW(control, CB_SETCURSEL, old, 0);
    }
    void populateFilters() {
        SendMessageW(search_, EM_SETCUEBANNER, FALSE, reinterpret_cast<LPARAM>(tr(L"Search tweaks")));
        fillCombo(stateFilter_, {L"Any status", L"Match", L"Needs changes", L"Pending", L"Unavailable", L"Read error"});
        fillCombo(hardwareFilter_, {L"Any hardware", L"Network", L"NVIDIA", L"USB", L"Other tweaks"});
        fillCombo(restartFilter_, {L"Any restart", L"No restart", L"Sign out", L"Restart Windows"});
    }
    void populateDriverChoices() {
        for (size_t i = 0; i < driverChoices_.size(); ++i) {
            const auto binding = i == 0 ? Binding::Ethernet : Binding::Nvidia;
            driverChoices_[i] = driverDevices(binding);
            const auto selected = selectedDriverDevice(binding);
            auto control = driverCombo_[i];
            SendMessageW(control, CB_RESETCONTENT, 0, 0);
            const Text automatic = driverChoices_[i].empty() ? tr(L"No supported device") :
                driverChoices_[i].size() == 1 ? tr(L"Auto: ") + driverChoices_[i].front().name : tr(L"Choose a device");
            SendMessageW(control, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(automatic.c_str()));
            size_t chosen = 0;
            for (size_t j = 0; j < driverChoices_[i].size(); ++j) {
                const auto& device = driverChoices_[i][j];
                Text label = device.name;
                if (std::ranges::count(driverChoices_[i], device.name, &DriverDevice::name) > 1)
                    label += L" [" + device.key.substr(device.key.find_last_of(L'\\') + 1) + L"]";
                SendMessageW(control, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
                if (device.id == selected) chosen = j + 1;
            }
            if (!selected.empty() && !chosen) {
                SendMessageW(control, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(tr(L"Saved device disconnected")));
                chosen = driverChoices_[i].size() + 1;
            }
            if (chosen) SendMessageW(control, CB_SETCURSEL, chosen, 0);
            else SendMessageW(control, CB_SETCURSEL, 0, 0);
        }
    }
    void useDriverChoice(size_t side) {
        const auto selected = SendMessageW(driverCombo_[side], CB_GETCURSEL, 0, 0);
        const auto& choices = driverChoices_[side];
        if (selected < 0 || static_cast<size_t>(selected) > choices.size()) return;
        const auto binding = side == 0 ? Binding::Ethernet : Binding::Nvidia;
        const auto id = selected ? choices[selected - 1].id : Text{};
        if (!selectDriverDevice(binding, id)) { showError(tr(L"Could not save the device selection.")); return; }
        const auto defaults = configuredCatalog();
        for (size_t i = 0; i < working_.size(); ++i) {
            if (working_[i].binding != binding) continue;
            working_[i] = defaults[i];
            for (auto it = edits_.lower_bound({i, 0}); it != edits_.end() && it->first.first == i;)
                it = edits_.erase(it);
        }
        editorRow_ = -1;
        refreshSettings(true);
    }
    void rebuildSettings() {
        if (reports_.empty()) return;
        const auto prior = settingsRow();
        auto lower = [](Text value) {
            if (!value.empty()) CharLowerBuffW(value.data(), static_cast<DWORD>(value.size()));
            return value;
        };
        const auto query = lower(windowText(search_));
        const auto state = SendMessageW(stateFilter_, CB_GETCURSEL, 0, 0);
        const auto hardware = SendMessageW(hardwareFilter_, CB_GETCURSEL, 0, 0);
        const auto restart = SendMessageW(restartFilter_, CB_GETCURSEL, 0, 0);
        const auto count = (state > 0) + (hardware > 0) + (restart > 0);
        setText(filters_, count ? Text(tr(L"FILTERS")) + L" (" + std::to_wstring(count) + L")" : Text(tr(L"FILTERS")));
        populating_ = true;
        ListView_DeleteAllItems(settings_);
        visibleRows_.clear();
        for (size_t i = 0; i < working_.size(); ++i) {
            const auto& tweak = working_[i];
            if(!advancedMode_&&advancedTweak(tweak))continue;
            if (favoritesOnly_ && !favorites_.contains(tweak.id)) continue;
            const auto current = reports_[i].state;
            const bool usb = tweak.id == L"pack-usb-power" || tweak.id == L"raw-mouse";
            const bool graphics = tweak.binding == Binding::Nvidia;
            const bool network = tweak.binding == Binding::Ethernet || tweak.category == L"Network";
            if ((hardware == 1 && !network) || (hardware == 2 && !graphics) || (hardware == 3 && !usb) ||
                (hardware == 4 && (network || graphics || usb))) continue;
            if (restart > 0 && static_cast<int>(tweak.restart) != restart - 1) continue;
            if ((state == 1 && current != State::Match) ||
                (state == 2 && current != State::Partial && current != State::Different) ||
                (state == 3 && current != State::Pending && current != State::SessionDiffers) ||
                (state == 4 && current != State::Unavailable) ||
                (state == 5 && current != State::Error && !resultErrors_[i])) continue;
            const Text label = tweakLabel(tweak);
            if (!query.empty() && lower(label + L" " + tweak.name + L" " + tweak.id + L" " +
                tweak.category + L" " + tweak.deviceName).find(query) == Text::npos) continue;
            const auto row = static_cast<int>(visibleRows_.size());
            visibleRows_.push_back(i);
            addRow(settings_, row, label);
            cell(settings_,row,2,impactLabel(tweak));
            cell(settings_,row,3,favorites_.contains(tweak.id)?L"★":L"☆");
            ListView_SetCheckState(settings_, row, marked_[i]);
        }
        if (prior >= 0 && std::ranges::find(visibleRows_, prior) != visibleRows_.end()) selectSettings(prior);
        else if (!visibleRows_.empty()) select(settings_, 0);
        editorRow_ = -1;
        populating_ = false;
        updateDetail();
        updateCount();
    }
    void populateSettings() {
        const auto& all = working_;
        reports_.resize(all.size());
        results_.resize(all.size());
        resultErrors_.resize(all.size());
        conflicts_.resize(all.size());
        marked_.resize(all.size());
        for (size_t i = 0; i < all.size(); ++i)
            marked_[i] = std::ranges::find(startup_.selected, all[i].id) != startup_.selected.end();
        refreshSettings(true);
    }
    void refreshSettings(bool clearResults) {
        auto reports = runTask([&] {
            std::vector<Report> values;
            for (const auto& tweak : working_) values.push_back(inspect(tweak));
            return values;
        });
        reports_ = std::move(reports);
        if (clearResults) for (size_t i = 0; i < working_.size(); ++i) {
            results_[i].clear(); resultErrors_[i] = false;
        }
        rebuildSettings();
    }
    void refreshDevices() {
        Text previous;
        const auto row = selectedRow(devices_);
        if (row >= 0 && row < static_cast<int>(available_.size())) previous = available_[row].id;
        populating_ = true;
        ListView_DeleteAllItems(devices_);
        available_ = devices(deviceError_);
        int selection = 0;
        if (previous.empty()) previous = startup_.irqDevice;
        for (size_t i = 0; i < available_.size(); ++i) {
            addRow(devices_, static_cast<int>(i), available_[i].name);
            cell(devices_, static_cast<int>(i), 1, draftIrq_.contains(available_[i].id) ? tr(L"Staged") : localizedText(deviceSummary(available_[i])));
            if (available_[i].id == previous) selection = static_cast<int>(i);
        }
        select(devices_, selection);
        populating_ = false;
        updateDeviceSelection();
        if (!startup_.irqDevice.empty() && selection >= 0 && selection < static_cast<int>(available_.size()) &&
            available_[selection].id == startup_.irqDevice) {
            if (const auto requested = parseProcessors(startup_.irqProcessors, cpuCount())) irqMask_ = *requested;
            startup_.irqDevice.clear();
            updateIrqButtons();
        }
    }
    void updateDeviceSelection() {
        const int i = selectedRow(devices_);
        const bool found = i >= 0 && i < static_cast<int>(available_.size());
        irqMask_ = 0;
        if (found) {
            const auto staged = draftIrq_.find(available_[i].id);
            irqMask_ = staged != draftIrq_.end() ? staged->second : storedIrqMask(available_[i]).value_or(0);
        }
        updateIrqButtons();
        updateDetail();
    }
    void updateIrqButtons() {
        const bool enabled = selectedRow(devices_) >= 0 && cpuCount();
        for (auto button : processors_) {
            if (!button) break;
            EnableWindow(button, enabled);
            InvalidateRect(button, nullptr, FALSE);
        }
        EnableWindow(checkIrq_, enabled && irqMask_);
        EnableWindow(applyIrq_, enabled && irqMask_);
        const int i = selectedRow(devices_);
        EnableWindow(undoIrq_, i >= 0 && i < static_cast<int>(available_.size()) &&
                     hasRestorePoint(irqTweak(available_[i], irqMask_)));
        InvalidateRect(window_, nullptr, FALSE);
    }
    void updateDetail() {
        if (populating_ || !details_) return;
        if (page_ == Page::Settings) {
            const int i = settingsRow();
            if (i < 0) {
                setText(details_, tr(L"No tweaks match these filters."));
                if (editing_) { editing_ = false; layout(); }
                return;
            }
            const auto& tweak = working_[i];
            const auto& report = reports_[i];
            if (editing_) {
                if (tweak.targets.empty()) {
                    editing_ = false;
                    editorRow_ = -1;
                    layout();
                } else {
                    showEditor(i);
                    return;
                }
            }
            SendMessageW(details_,WM_SETFONT,reinterpret_cast<WPARAM>(technicalDetails_?mono_:normal_),FALSE);
            Text out=tweakLabel(tweak)+L"\r\n"+localizedText(statusText(report.state))+L"\r\n\r\n"+tweakNotes(tweak)+L"\r\n\r\n"+impactExplanation(tweak);
            if(tweak.restart!=Restart::None)out+=tr(L"\r\nAfter applying: ")+restartText(tweak.restart)+L".\r\n";
            if(requiresAdmin(tweak))out+=tr(L"\r\nAdministrator access required.");
            if(!results_[i].empty())out+=L"\r\n\r\n"+localizedText(results_[i]);
            const auto selectedTweaks=checked();
            for(const auto otherIndex:selectedTweaks){const auto& other=working_[otherIndex];if(other.id==tweak.id)continue;
                const auto conflict=conflictDetails(tweak,other);
                if(!conflict.empty())out+=tr(L"\r\n\r\nConflict / ")+tweakLabel(other)+L"\r\n"+localizedText(conflict);
            }
            if(technicalDetails_)out+=L"\r\n\r\n"+tweak.id+L"\r\n"+compatibility(tweak,report)+localizedText(report.detail)+tr(L"\r\nSource\r\n")+tweak.source;
            setText(details_, out);
            updateCount();
        } else if (page_ == Page::Irq) {
            const int i = selectedRow(devices_);
            if (i < 0) {
                setText(details_, deviceError_ ? tr(L"Could not enumerate PCI devices.\r\n") + windowsError(deviceError_) :
                    tr(L"No supported PCI devices found.\r\nOpen Device Tweaker from the toolbar."));
                return;
            }
            const auto& device = available_[i];
            Text out = device.name + L"\r\n\r\n" + device.id + L"\r\n\r\n" + localizedText(deviceSummary(device));
            if (draftIrq_.contains(device.id)) out += tr(L"\r\nStaged: CPU ") + processorList(draftIrq_.at(device.id));
            out += tr(L"\r\n\r\nSelect logical CPUs. Check Mask reads DevicePolicy and AssignmentSetOverride.");
            out += tr(L"\r\n\r\nFor RSS and NetAdapterCx, open Device Tweaker.");
            out += L"\r\n\r\nПривязка меняет маску маршрутизации прерываний. На гибридном CPU отдельно проверьте "
                   L"выбор логических процессоров. Сравните ISR/DPC или frametime до и после.";
            if (!irqProfileNotes_.empty()) out += L"\r\n\r\n" + irqProfileNotes_;
            if (GetActiveProcessorGroupCount() != 1)
                out += tr(L"\r\n\r\nA single processor group is required.");
            setText(details_, out);
        }
    }
    void showEditor(int row, bool refreshInput = false) {
        const auto& entry = working_[row];
        if (editorRow_ != row) {
            SendMessageW(parameter_, CB_RESETCONTENT, 0, 0);
            for (const auto& target : entry.targets) {
                const auto* name = target.name.empty() ? tr(L"(Default)") : target.name.c_str();
                SendMessageW(parameter_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name));
            }
            SendMessageW(parameter_, CB_SETCURSEL, 0, 0);
            editorRow_ = row;
            refreshInput = true;
        }
        const auto index = SendMessageW(parameter_, CB_GETCURSEL, 0, 0);
        if (index == CB_ERR) return;
        const auto v = valueEditor(entry, static_cast<size_t>(index));
        const auto edit = edits_.find({static_cast<size_t>(row), static_cast<size_t>(index)});
        const Text queued = edit == edits_.end() ? L"-" : edit->second == L"!" ? tr(L"Remove") : edit->second;
        Text info = tweakLabel(entry) + L"\r\n" + entry.id + L"\r\n\r\n" + v.address +
            tr(L"\r\n\r\nCurrent    ") + localizedText(v.current) + tr(L"\r\nYour pack  ") + localizedText(v.pack) + L"\r\nSeniroad   " + localizedText(v.guide) +
            tr(L"\r\nSuggested  ") + localizedText(v.suggested) + tr(L"\r\nQueued     ") + queued;
        if (!v.limits.empty()) info += Text(tr(L"\r\nAllowed    ")) + localizedText(v.limits);
        else info += tr(L"\r\nThis field uses the source value.");
        info += L"\r\n\r\n" + tweakNotes(entry);
        if (!results_[row].empty()) info += L"\r\n\r\n" + localizedText(results_[row]);
        setText(details_, info);
        if (refreshInput) setText(valueInput_, v.input);
        EnableWindow(valueInput_, v.editable);
        EnableWindow(stage_, v.editable);
        EnableWindow(remove_, v.removable);
        EnableWindow(reset_, edit != edits_.end());
        updateCount();
    }
    void updateEnabledFields(size_t row) {
        auto& targets = working_[row].targets;
        const auto first = edits_.lower_bound({row, 0});
        const bool custom = first != edits_.end() && first->first.first == row;
        for (size_t i = 0; i < targets.size(); ++i)
            targets[i].enabled = targets[i].supported && (!custom || edits_.contains({row, i}));
    }
    void queueValue(int action) {
        const auto row = settingsRow();
        const auto index = SendMessageW(parameter_, CB_GETCURSEL, 0, 0);
        if (!editing_ || row < 0 || index == CB_ERR) return;
        auto& entry = working_[row];
        const auto key = std::pair{static_cast<size_t>(row), static_cast<size_t>(index)};
        if (action == Reset) {
            auto defaults = catalog()[row];
            if (defaults.binding != Binding::None) bindDriverDevice(defaults, entry.deviceId);
            entry.targets[index] = defaults.targets[index];
            edits_.erase(key);
        } else {
            const auto input = windowText(valueInput_);
            if (!setCustomValue(entry, index, input, action == Remove)) {
                showError(tr(L"Invalid value.\r\n") + valueEditor(entry, index).limits);
                return;
            }
            edits_[key] = action == Remove ? L"!" : valueEditor(entry, index).input;
            markSetting(row, true);
        }
        updateEnabledFields(row);
        refreshSettings(true);
        showEditor(row, true);
    }
    void restoreQueuedEdits() {
        size_t start = 0;
        while (start < startup_.edits.size()) {
            const auto end = startup_.edits.find(L';', start);
            const auto token = startup_.edits.substr(start, end == Text::npos ? Text::npos : end - start);
            const auto separator = token.find(L':');
            const auto second = separator == Text::npos ? Text::npos : token.find(L':', separator + 1);
            if (second != Text::npos) {
                const auto entry = std::ranges::find(working_, token.substr(0, separator), &Tweak::id);
                const auto digits = token.substr(separator + 1, second - separator - 1);
                const auto value = token.substr(second + 1);
                if (entry != working_.end() && !digits.empty() && digits.size() <= 3 &&
                    digits.find_first_not_of(L"0123456789") == Text::npos) {
                    const auto index = static_cast<size_t>(std::stoul(digits));
                    if (setCustomValue(*entry, index, value, value == L"!")) {
                        const auto row = static_cast<size_t>(entry - working_.begin());
                        edits_[{row, index}] = value;
                        updateEnabledFields(row);
                    }
                }
            }
            if (end == Text::npos) break;
            start = end + 1;
        }
    }
    std::vector<size_t> checked() const {
        std::vector<size_t> checked;
        for (size_t i = 0; i < marked_.size(); ++i)
            if (marked_[i]) checked.push_back(i);
        return checked;
    }
    void updateCount() {
        const auto selected = checked();
        std::fill(conflicts_.begin(), conflicts_.end(), false);
        for (const auto i : selected) {
            for (const auto j : selected) {
                if (j <= i || !hasConflict(working_[i], working_[j])) continue;
                conflicts_[i] = conflicts_[j] = true;
            }
        }
        for (size_t row = 0; row < visibleRows_.size(); ++row) {
            const auto i = visibleRows_[row];
            cell(settings_, static_cast<int>(row), 1, conflicts_[i] ? tr(L"Conflict") :
                 resultErrors_[i] ? tr(L"Write error") : localizedText(statusText(reports_[i].state)));
        }
        EnableWindow(apply_, !selected.empty());
        EnableWindow(setupCapture_, !setupRunning_ && !selected.empty());
        InvalidateRect(window_, nullptr, FALSE);
    }
    void note(const Text& message) {
        SYSTEMTIME time{};
        GetLocalTime(&time);
        wchar_t stamp[32]{};
        swprintf(stamp, 32, L"%02u:%02u:%02u", time.wHour, time.wMinute, time.wSecond);
        const auto display = localizedText(message);
        journalText_ += Text(stamp) + L"   " + display + L"\r\n\r\n";
        if (page_ == Page::Journal) setText(journal_, journalText_);
        footer_ = display.substr(0, display.find(L"\r\n"));
        InvalidateRect(window_, nullptr, FALSE);
    }
    void showError(const Text& message) {
        note(message);
        MessageBoxW(window_, localizedText(message).c_str(), brand::title, MB_ICONWARNING | MB_OK);
    }
    void refreshPreview() {
        const auto items = checked();
        Text plan;
        size_t unchanged = 0, changed = 0;
        const auto origin = [](const Tweak& tweak) {
            return tweak.id.starts_with(L"guide-") ? L"Seniroad" : tr(L"Your pack");
        };
        for (size_t a = 0; a < items.size(); ++a) {
            const auto row = items[a];
            const auto& tweak = working_[row];
            for (size_t b = a + 1; b < items.size(); ++b) {
                const auto& other = working_[items[b]];
                const auto conflict = conflictDetails(tweak, other);
                if (!conflict.empty()) plan += tr(L"CONFLICT / ") + tweakLabel(tweak) + L" / " + tweakLabel(other) + L"\r\n" + localizedText(conflict) + L"\r\n";
            }
            const auto differences = previewChanges(tweak);
            const auto report = inspect(tweak);
            if (differences.empty()) {
                ++unchanged;
                if (report.state == State::Pending || report.state == State::SessionDiffers)
                    plan += statusText(report.state) + L" / " + tweakLabel(tweak) + L"\r\n\r\n";
                continue;
            }
            ++changed;
            plan += tweakLabel(tweak) + L" / " + origin(tweak) + L"\r\n" + impactExplanation(tweak) + compatibility(tweak, report);
            const auto first = edits_.lower_bound({row, 0});
            if (first != edits_.end() && first->first.first == row) plan += tr(L"Custom values\r\n");
            if (requiresAdmin(tweak)) plan += tr(L"Administrator\r\n");
            if (tweak.restart != Restart::None) plan += tr(L"After Apply: ") + restartText(tweak.restart) + L"\r\n";
            for (const auto& value : differences) {
                plan += L"  " + localizedText(value.address) + L"\r\n  ";
                plan += value.error ? tr(L"Unavailable: ") : L"";
                plan += localizedText(value.current) + L"  ->  " + localizedText(value.target) + L"\r\n";
            }
            plan += L"\r\n";
        }
        const auto header = tr(L"Rows with changes ") + std::to_wstring(changed) + tr(L"  /  Already match ") +
                            std::to_wstring(unchanged) + L"\r\n\r\n";
        uint64_t digest = 14695981039346656037ull;
        for (const auto letter : header + plan) digest = (digest ^ static_cast<uint16_t>(letter)) * 1099511628211ull;
        previewStamp_ = std::to_wstring(digest);
        Text display;
        if (!profileNotes_.empty()) display += profileNotes_ + L"\r\n\r\n";
        display += items.empty() ? tr(L"Select tweaks or load a profile.") : header + plan;
        setText(journal_, display);
    }
    void profileFile(bool save) {
        if (save && checked().empty()) { showError(tr(L"Select at least one tweak.")); return; }
        const auto path = fileDialog(window_, save, fileFilter(tweakFilter, tweakFilterRu), L"relic");
        if (path.empty()) return;
        Text error;
        if (save) {
            Profile profile;
            Text name = profileName_, description = profileDescription_;
            if (!editProfileMetadata(window_, name, description)) return;
            profile.name = name; profile.description = description;
            profileName_ = name; profileDescription_ = description;
            for (const auto row : checked()) {
                profile.rows.push_back(working_[row].id);
                for (auto edit = edits_.lower_bound({row, 0}); edit != edits_.end() && edit->first.first == row; ++edit)
                    profile.edits.push_back({working_[row].id, edit->first.second,
                        working_[row].targets[edit->first.second].name, edit->second});
            }
            if (!saveProfile(path, profile, error)) { showError(error); return; }
            note(tr(L"Profile saved: ") + path);
            return;
        }
        const auto profile = loadProfile(path, error);
        if (!profile || profile->irq) { showError(profile ? tr(L"Use Load IRQ for this file.") : error); return; }
        profileName_ = profile->name; profileDescription_ = profile->description;
        auto loaded = configuredCatalog();
        decltype(edits_) custom;
        std::vector<bool> selectRows(loaded.size(), false), rejected(loaded.size(), false);
        Text problems;
        for (const auto& id : profile->rows) {
            const auto row = std::ranges::find(loaded, id, &Tweak::id);
            if (row == loaded.end()) problems += tr(L"Unavailable tweak: ") + id + L"\r\n";
            else selectRows[row - loaded.begin()] = true;
        }
        for (const auto& entry : profile->edits) {
            const auto row = std::ranges::find(loaded, entry.row, &Tweak::id);
            if (row == loaded.end()) continue;
            const auto i = static_cast<size_t>(row - loaded.begin());
            if (!selectRows[i] || entry.index >= row->targets.size() || row->targets[entry.index].name != entry.field ||
                !setCustomValue(*row, entry.index, entry.value, entry.value == L"!")) {
                rejected[i] = true;
                problems += tr(L"Unavailable choice: ") + entry.row + L" / " + entry.field + L"\r\n";
                continue;
            }
            custom[{i, entry.index}] = entry.value == L"!" ? L"!" : valueEditor(*row, entry.index).input;
        }
        populating_ = true;
        working_ = std::move(loaded);
        for(size_t i=0;i<working_.size();++i)if(selectRows[i]&&advancedTweak(working_[i]))advancedMode_=true;
        edits_.clear();
        for (const auto& [key, input] : custom) if (!rejected[key.first]) edits_[key] = input;
        for (size_t i = 0; i < working_.size(); ++i) {
            updateEnabledFields(i);
            markSetting(i, selectRows[i] && !rejected[i]);
        }
        populating_ = false;
        editorRow_ = -1;
        profileNotes_ = profileName_ + L"\r\n" + profileDescription_ + L"\r\n" + tr(L"Profile: ") + path.substr(path.find_last_of(L"\\/") + 1) + L"\r\n" + problems;
        refreshSettings(true);
        updateCount();
        setPage(Page::Preview);
        note(tr(L"Profile loaded. Review changes."));
    }
    void irqProfileFile(bool save) {
        const auto topology = cpuTopology();
        if (topology.empty()) { showError(tr(L"IRQ profiles require readable single-group CPU topology.")); return; }
        const auto path = fileDialog(window_, save, fileFilter(irqFilter, irqFilterRu), L"relicirq");
        if (path.empty()) return;
        Text error;
        const auto selected = selectedRow(devices_);
        if (save) {
            Profile profile{true, topology};
            for (size_t i = 0; i < available_.size(); ++i) {
                const auto& device = available_[i];
                const auto draft = draftIrq_.find(device.id);
                const auto mask = static_cast<int>(i) == selected ? irqMask_ :
                                  draft != draftIrq_.end() ? draft->second : storedIrqMask(device).value_or(0);
                if (mask && !device.hardwareId.empty())
                    profile.devices.push_back({device.id, device.hardwareId, device.location, device.name, processorList(mask)});
            }
            if (!saveProfile(path, profile, error)) { showError(error); return; }
            note(tr(L"IRQ profile saved: ") + path);
            return;
        }
        const auto profile = loadProfile(path, error);
        if (!profile || !profile->irq) { showError(profile ? tr(L"Use Load Profile for this file.") : error); return; }
        if (profile->topology != topology) {
            showError(tr(L"CPU topology differs. Choose CPUs manually.\r\n\r\nSaved: ") + profile->topology +
                      tr(L"\r\n\r\nCurrent: ") + topology);
            return;
        }
        std::map<Text, uint64_t> staged;
        std::set<Text> duplicates;
        Text detail;
        for (const auto& entry : profile->devices) {
            const auto mask = parseProcessors(entry.cpus, cpuCount());
            if (!mask) { detail += entry.name + tr(L": CPU list unavailable.\r\n"); continue; }
            std::vector<const Device*> matches;
            for (const auto& device : available_) {
                if (_wcsicmp(device.hardwareId.c_str(), entry.hardware.c_str()) != 0) continue;
                if (_wcsicmp(device.id.c_str(), entry.id.c_str()) == 0) { matches = {&device}; break; }
                matches.push_back(&device);
            }
            if (matches.size() > 1 && !entry.location.empty()) {
                const auto count = std::ranges::count_if(matches, [&](const auto* candidate) {
                    return _wcsicmp(candidate->location.c_str(), entry.location.c_str()) == 0;
                });
                if (count == 1) std::erase_if(matches, [&](const auto* candidate) {
                    return _wcsicmp(candidate->location.c_str(), entry.location.c_str()) != 0;
                });
            }
            const Device* chosen = matches.size() == 1 ? matches.front() : nullptr;
            if (matches.size() > 1) {
                Text alternatives;
                for (const auto* candidate : matches) alternatives += L"\r\n" + candidate->name + L" / " + candidate->id;
                detail += entry.name + tr(L": multiple matching devices.") + alternatives + L"\r\n";
                if (selected >= 0 && std::ranges::find(matches, &available_[selected]) != matches.end()) {
                    const auto& current = available_[selected];
                    const auto prompt = tr(L"Stage CPU ") + entry.cpus + tr(L" for the selected device?\r\n\r\n") +
                                        current.name + L"\r\n" + current.id + tr(L"\r\n\r\nOther matches:") + alternatives;
                    if (MessageBoxW(window_, prompt.c_str(), tr(L"Choose IRQ device"), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES)
                        chosen = &current;
                }
            }
            if (!chosen) {
                detail += entry.name + tr(L": no device staged. Select the intended device and reload to resolve a tie.\r\n");
            } else if (duplicates.contains(chosen->id) || !staged.emplace(chosen->id, *mask).second) {
                staged.erase(chosen->id);
                duplicates.insert(chosen->id);
                detail += chosen->name + tr(L": more than one saved entry mapped here. Choose the CPUs manually.\r\n");
            } else {
                detail += chosen->name + L": CPU " + entry.cpus + tr(L" staged.\r\n");
            }
        }
        draftIrq_ = std::move(staged);
        irqProfileNotes_ = detail;
        refreshDevices();
        setText(details_, detail + tr(L"\r\nSelect a device and use Check Mask or Apply Mask."));
        note(tr(L"IRQ profile loaded. ") + std::to_wstring(draftIrq_.size()) + tr(L" staged."));
    }
    void applySettings() {
        if(!advancedMode_)for(const auto i:checked())if(advancedTweak(working_[i])){showError(tr(L"Enable advanced mode to apply these settings."));return;}
        if (setupRunning_) { note(tr(L"The setup queue is running.")); return; }
        const auto items = checked();
        if (items.empty()) return;
        if (page_ != Page::Preview) { setPage(Page::Preview); return; }
        const auto reviewed = previewStamp_;
        refreshPreview();
        if (reviewed != previewStamp_) { note(tr(L"Values changed. Review the updated preview before applying.")); return; }
        const auto& all = working_;
        bool elevation = false;
        for (size_t a = 0; a < items.size(); ++a) {
            const auto i = items[a];
            for (size_t b = a + 1; b < items.size(); ++b) {
                const auto j = items[b];
                if (hasConflict(all[i], all[j])) {
                    showError(tr(L"These selections conflict.\r\n\r\n") + tweakLabel(all[i]) + L"\r\n" + tweakLabel(all[j]) +
                              L"\r\n\r\n" + conflictDetails(all[i], all[j]));
                    return;
                }
            }
            const auto state = inspect(all[i]);
            elevation |= requiresAdmin(all[i]) && !state.complete() && state.state != State::Unavailable;
        }
        if (elevation && !admin_) {
            Text args = L"--apply --user=" + userSid() + L" --selected=";
            for (auto i : items) args += all[i].id + L",";
            if (!edits_.empty()) {
                args += L" \"--edits=";
                for (const auto& [key, value] : edits_) {
                    const auto [row, index] = key;
                    args += all[row].id + L":" + std::to_wstring(index) + L":" + value + L";";
                }
                args += L"\"";
            }
            args += L" --preview-stamp=" + previewStamp_;
            args += russian() ? L" --lang=ru" : L" --lang=en";
            if (startup_.relicus) args += L" --font=relicus";
            const auto error = runElevated(executable(), args);
            if (error) showError(tr(L"Elevation: ") + windowsError(error));
            else DestroyWindow(window_);
            return;
        }
        SetCursor(LoadCursorW(nullptr, IDC_WAIT));
        std::vector<Tweak> queue;
        for (const auto i : items) queue.push_back(all[i]);
        Text error;
        const auto outcomes = runTask([&] { return applyBatch(queue, error, workProgress()); }, true);
        if (!error.empty() && outcomes.empty()) {
            SetCursor(LoadCursorW(nullptr, IDC_ARROW));
            showError(error);
            return;
        }
        if (!error.empty()) note(error);
        size_t good = 0, skipped = 0, errors = 0;
        bool needsBoot = false, needsSignIn = false;
        for (size_t k = 0; k < outcomes.size(); ++k) {
            const auto i = items[k];
            const auto& outcome = outcomes[k];
            results_[i] = outcome.message;
            const bool already = outcome.message.starts_with(L"Already");
            const bool done = outcome.message.starts_with(L"Applied");
            resultErrors_[i] = !already && !done;
            if (already) ++skipped;
            else if (done) ++good;
            else ++errors;
            if (outcome.report.state == State::Pending || outcome.message.find(L"Could not save restart state") != Text::npos) {
                needsBoot |= all[i].restart == Restart::Boot;
                needsSignIn |= all[i].restart == Restart::SignIn;
            }
            note(tweakLabel(all[i]) + L" [" + all[i].id + L"]\r\n" + outcome.message);
        }
        refreshSettings(false);
        refreshPreview();
        footer_ = tr(L"Applied ") + std::to_wstring(good) + tr(L"  /  skipped ") + std::to_wstring(skipped) +
                  tr(L"  /  errors ") + std::to_wstring(errors);
        if (needsBoot) footer_ += tr(L"  /  restart required");
        else if (needsSignIn) footer_ += tr(L"  /  sign out required");
        if (cancelRequested_ && outcomes.size() < queue.size()) footer_ += tr(L" / cancelled between steps");
        SetCursor(LoadCursorW(nullptr, IDC_ARROW));
        InvalidateRect(window_, nullptr, FALSE);
    }
    void restoreBatch() {
        if (setupRunning_ || installer_ || nvidiaWorker_) return;
        const auto batch = lastBatch();
        if (!batch) return;
        if (batch->elevated && !admin_) {
            Text args = L"--user=" + userSid() + L" --undo=batch";
            if (startup_.relicus) args += L" --font=relicus";
            const auto error = runElevated(executable(), args);
            if (error) showError(tr(L"Elevation: ") + windowsError(error));
            else DestroyWindow(window_);
            return;
        }
        const auto prompt = tr(L"Restore the last batch (") + std::to_wstring(batch->rows.size()) + tr(L" rows)?");
        if (MessageBoxW(window_, prompt.c_str(), tr(L"Undo Batch"), MB_OKCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2) != IDOK)
            return;
        Text error;
        const auto outcomes = runTask([&] { return ::undoBatch(batch->label, error); });
        if (!error.empty()) { showError(error); return; }
        Text summary = tr(L"UNDO BATCH\r\n\r\n");
        for (const auto& outcome : outcomes) summary += localizedText(outcome.message) + L"\r\n";
        refreshSettings(true);
        refreshPreview();
        setText(journal_, summary + L"\r\n" + windowText(journal_));
        note(summary);
    }
    void handleIrq(bool write) {
        if (write && (setupRunning_ || installer_ || nvidiaWorker_)) return;
        const int i = selectedRow(devices_);
        if (i < 0 || i >= static_cast<int>(available_.size()) || GetActiveProcessorGroupCount() != 1) return;
        if (!irqMask_) return;
        const auto device = available_[i];
        const auto tweak = irqTweak(device, irqMask_);
        if (!write) {
            const auto report = inspect(tweak);
            setText(details_, device.name + L"\r\n" + device.id + L"\r\n\r\n" + localizedText(tweak.description) + L"\r\n" +
                              statusText(report.state) + L"\r\n\r\n" + localizedText(report.detail));
            return;
        }
        if (!admin_) {
            const auto error = runElevated(executable(), L"--irq \"--device=" + device.id +
                                           L"\" \"--cpu=" + processorList(irqMask_) + L"\"" +
                                           (startup_.relicus ? L" --font=relicus" : L""));
            if (error) showError(tr(L"Elevation: ") + windowsError(error));
            else DestroyWindow(window_);
            return;
        }
        DWORD queryError = 0;
        const auto present = devices(queryError);
        if (queryError || std::ranges::none_of(present, [&](const Device& fresh) { return fresh.id == device.id; })) {
            showError(queryError ? tr(L"PCI enumeration: ") + windowsError(queryError) : tr(L"The device is no longer present."));
            refreshDevices();
            return;
        }
        const auto before = inspect(tweak);
        if (!before.complete() && before.state != State::Error) {
            Text prompt = device.name + L"\r\n" + device.id + L"\r\n\r\n" + localizedText(tweak.description) +
                          tr(L"\r\nWindows must restart after the change.");
            if (MessageBoxW(window_, prompt.c_str(), tr(L"Apply IRQ Mask"), MB_OKCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2) != IDOK)
                return;
        }
        auto outcome = runTask([&] { return apply(tweak); });
        if (outcome.report.complete()) draftIrq_.erase(device.id);
        cell(devices_, i, 1, draftIrq_.contains(device.id) ? tr(L"Staged") : localizedText(deviceSummary(device)));
        updateIrqButtons();
        setText(details_, device.name + L"\r\n" + device.id + L"\r\n\r\n" + localizedText(tweak.description) + L"\r\n" +
                          localizedText(outcome.message) + L"\r\n\r\n" + localizedText(outcome.report.detail));
        note(L"IRQ  " + device.name + L" [" + device.id + L"]\r\n" + outcome.message);
    }
    void undoSelection(bool irq) {
        if (setupRunning_ || installer_ || nvidiaWorker_) return;
        const auto row = irq ? selectedRow(devices_) : settingsRow();
        if (row < 0) return;
        const auto tweak = irq ? irqTweak(available_[row], irqMask_) : working_[row];
        const auto index = editing_ && !irq ? SendMessageW(parameter_, CB_GETCURSEL, 0, 0) : CB_ERR;
        const auto field = index == CB_ERR ? std::nullopt : std::optional<size_t>{static_cast<size_t>(index)};
        if (!hasRestorePoint(tweak, field)) return;
        if (requiresAdmin(tweak) && !admin_) {
            Text args = L"--user=" + userSid() + L" --undo=" + (irq ? L"irq" : tweak.id);
            if (irq) args += L" --irq \"--device=" + available_[row].id + L"\"";
            if (field) args += L" --undo-field=" + std::to_wstring(*field);
            if (startup_.relicus) args += L" --font=relicus";
            const auto code = runElevated(executable(), args);
            if (code) showError(tr(L"Elevation: ") + windowsError(code));
            else DestroyWindow(window_);
            return;
        }
        const auto label = field ? tweak.targets[*field].name : tweakLabel(tweak);
        if (MessageBoxW(window_, (tr(L"Restore the saved value(s)?\r\n\r\n") + label).c_str(),
                        tr(L"Undo"), MB_OKCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2) != IDOK) return;
        const auto outcome = runTask([&] { return restore(tweak, field); });
        note(tweakLabel(tweak) + L"\r\n" + outcome.message);
        if (irq) {
            refreshDevices();
            setText(details_, localizedText(outcome.message) + L"\r\n\r\n" + windowText(details_));
        } else {
            results_[row] = outcome.message;
            resultErrors_[row] = !outcome.message.starts_with(L"Restored");
            refreshSettings(false);
        }
    }
    void launchDevice() {
        const auto code = runElevated(executable(), L"--device-tool");
        if (code) showError(tr(L"Device Tweaker launch: ") + windowsError(code));
        else note(tr(L"Device Tweaker launch requested."));
    }
#include "operations-ui.inc"
    void populatePackTools() {
        const auto prior = SendMessageW(packToolList_, CB_GETCURSEL, 0, 0);
        SendMessageW(packToolList_, CB_RESETCONTENT, 0, 0);
        for (const auto& tool : packTools())
            SendMessageW(packToolList_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(russian() ? tool.russian : tool.english));
        SendMessageW(packToolList_, CB_SETCURSEL, prior == CB_ERR ? 0 : prior, 0);
        const auto priorApp = SendMessageW(packAppList_, CB_GETCURSEL, 0, 0);
        SendMessageW(packAppList_, CB_RESETCONTENT, 0, 0);
        for (const auto& app : packApps())
            SendMessageW(packAppList_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(russian() ? app.russian : app.english));
        SendMessageW(packAppList_, CB_SETCURSEL, priorApp == CB_ERR ? 0 : priorApp, 0);
    }
    void updateAppButtons() {
        const auto index = SendMessageW(packAppList_, CB_GETCURSEL, 0, 0);
        const bool valid = index >= 0 && static_cast<size_t>(index) < packApps().size();
        const bool installed = valid && installedApps_ && (*installedApps_ & (1u << index));
        EnableWindow(packAppInstall_, !installer_ && !setupRunning_ && valid && !installed);
        EnableWindow(setupAddApp_, !setupRunning_ && valid);
        EnableWindow(nvidiaApply_, !nvidiaWorker_ && !setupRunning_ && nvidia_.canApply);
        EnableWindow(nvidiaCheck_, !nvidiaWorker_);
        EnableWindow(nvidiaUndo_, !nvidiaWorker_ && !setupRunning_ && nvidia_.hasUndo);
    }
    void showPackReport() {
        if (page_ != Page::Pack && page_ != Page::Hardware) return;
        updateAppButtons();
        if (packMode_ == PackMode::Tools) {
            setText(journal_, showPackContents_ ? packContents() : Text{});
            return;
        }
        if (packMode_ == PackMode::Apps) {
            Text heading;
            if (installer_) {
                const auto& app = packApps()[installingApp_];
                heading = Text(tr(L"Installing: ")) + (russian() ? app.russian : app.english) + L"\r\n\r\n";
            }
            setText(journal_, heading + packAppStatus(installedApps_));
            return;
        }
        Text summary = L"NVIDIA / LLC-OPTIMIZED-V4 / Base Profile\r\n";
        if (nvidiaWorker_) summary += tr(L"Updating NVIDIA profile...");
        else if (!nvidia_.readable) summary += tr(L"Unavailable");
        else {
            if (nvidia_.matched == nvidia_.total) summary += tr(L"Applied");
            else if (nvidia_.matched && nvidia_.matched + nvidia_.unsupported == nvidia_.total)
                summary += tr(L"Supported settings applied");
            else summary += nvidia_.matched ? tr(L"Partial") : tr(L"Different");
            summary += L" (" + std::to_wstring(nvidia_.matched) + L"/" + std::to_wstring(nvidia_.total) + L")";
            if (nvidia_.unsupported) summary += L"  /  " + std::to_wstring(nvidia_.unsupported) + L" " + tr(L"unsupported");
            if (nvidia_.hasUndo) summary += Text(L"  /  ") + tr(L"Undo available");
        }
        const Text diagnostic = nvidia_.detail.empty() ? tr(L"No V4 differences to show.") : nvidia_.detail;
        setText(journal_, summary + L"\r\n\r\n" + diagnostic);
    }
    void refreshPack() {
        if (packMode_ == PackMode::Apps) installedApps_ = runTask([&] { return readPackApps(); });
        if (packMode_ == PackMode::Nvidia) nvidia_ = runTask([&] { return inspectNvidiaV4(); });
        showPackReport();
    }
    void setPackMode(PackMode mode) {
        if(mode==PackMode::Nvidia&&!advancedMode_)return;
        page_=mode==PackMode::Tools?Page::Hardware:Page::Pack;
        packMode_ = mode;
        layout();
        refreshPack();
    }
    void installSelectedPackApp() {
        const auto index = SendMessageW(packAppList_, CB_GETCURSEL, 0, 0);
        if (setupRunning_ || installer_ || index < 0 || static_cast<size_t>(index) >= packApps().size()) return;
        if (const auto error = startPackAppInstall(index, installer_)) {
            showError(error == ERROR_NOT_FOUND ? tr(L"Windows Package Manager is unavailable. Use Store Page.") :
                                                windowsError(error));
            return;
        }
        installingApp_ = index;
        SetTimer(window_, packTimer, 300, nullptr);
        showPackReport();
    }
    void checkNvidiaV4() {
        nvidia_ = runTask([&] { return inspectNvidiaV4(); });
        showPackReport();
    }
    void applyNvidiaV4(bool restore) {
        if (setupRunning_ || nvidiaWorker_ || (restore ? !nvidia_.hasUndo : !nvidia_.canApply)) return;
        SHELLEXECUTEINFOW request{sizeof(request)};
        request.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
        request.hwnd = window_;
        request.lpVerb = admin_ ? L"open" : L"runas";
        const auto image = executable();
        const Text args = Text(restore ? L"--nvidia-v4=undo" : L"--nvidia-v4=apply") +
                          (russian() ? L" --lang=ru" : L" --lang=en");
        request.lpFile = image.c_str();
        request.lpParameters = args.c_str();
        request.nShow = SW_SHOWNORMAL;
        if (!ShellExecuteExW(&request)) { showError(windowsError(GetLastError())); return; }
        restoringNvidia_ = restore;
        nvidiaWorker_ = request.hProcess;
        if (nvidiaWorker_) SetTimer(window_, packTimer, 300, nullptr);
        showPackReport();
    }
    void refreshPackJobs() {
        if (installer_ && WaitForSingleObject(installer_, 0) == WAIT_OBJECT_0) {
            DWORD code = ERROR_GEN_FAILURE;
            GetExitCodeProcess(installer_, &code);
            CloseHandle(std::exchange(installer_, nullptr));
            installedApps_ = runTask([&] { return readPackApps(); });
            showPackReport();
            if (!code && installedApps_ && (*installedApps_ & (1u << installingApp_))) {
                note(tr(L"Installation verified."));
            } else if (code) {
                showError(Text(tr(L"WinGet installation failed. ")) + windowsError(code));
            } else {
                note(tr(L"WinGet finished. Installed status could not be confirmed."));
            }
        }
        if (nvidiaWorker_ && WaitForSingleObject(nvidiaWorker_, 0) == WAIT_OBJECT_0) {
            DWORD code = ERROR_GEN_FAILURE;
            GetExitCodeProcess(nvidiaWorker_, &code);
            CloseHandle(std::exchange(nvidiaWorker_, nullptr));
            checkNvidiaV4();
            if (!code) note(restoringNvidia_ ? tr(L"V4 rollback verified.") : tr(L"Supported V4 settings verified."));
        }
        if (!installer_ && !nvidiaWorker_) KillTimer(window_, packTimer);
    }
    void managePackApp(bool findInStore) {
        if (!findInStore && (setupRunning_ || installer_)) return;
        const auto index = SendMessageW(packAppList_, CB_GETCURSEL, 0, 0);
        const auto apps = packApps();
        if (index < 0 || static_cast<size_t>(index) >= apps.size()) return;
        if (findInStore) {
            if (apps[index].traditional) {
                openPackPanel(L"https://www.microsoft.com/microsoft-365/onedrive/download");
                return;
            }
            const Text query = L"ms-windows-store://pdp/?ProductId=" + Text(apps[index].installId);
            openPackPanel(query.c_str());
            return;
        }
        if (!installedApps_ || !(*installedApps_ & (1u << index))) return;
        const auto prompt = Text(russian() ? apps[index].russian : apps[index].english) + L"\r\n\r\n" +
            (apps[index].traditional ? tr(L"Uninstall the OneDrive sync client?") :
             tr(L"Remove this app from the current Windows account? Its local data may be removed."));
        if (MessageBoxW(window_, prompt.c_str(), brand::title, MB_OKCANCEL | MB_DEFBUTTON2 | MB_ICONWARNING) != IDOK) return;
        const auto error = runTask([&] { return removePackApp(index); });
        refreshPack();
        if (error) showError(windowsError(error));
        else note(tr(L"App absent after verification."));
    }
    void launchPackTool() {
        const auto chosen = SendMessageW(packToolList_, CB_GETCURSEL, 0, 0);
        const auto tools = packTools();
        if (chosen < 0 || static_cast<size_t>(chosen) >= tools.size()) return;
        const auto& tool = tools[chosen];
        if (tool.confirm) {
            const auto prompt = Text(tr(L"Open this installer or driver utility from your pack?")) +
                                L"\r\n\r\n" + (russian() ? tool.russian : tool.english);
            if (MessageBoxW(window_, prompt.c_str(), brand::title, MB_OKCANCEL | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDOK) return;
        }
        SHELLEXECUTEINFOW request{sizeof(request)};
        request.fMask = SEE_MASK_FLAG_NO_UI;
        request.hwnd = window_;
        request.lpVerb = L"open";
        const auto image = executable();
        const auto args = L"--pack-tool=" + std::to_wstring(chosen) + (russian() ? L" --lang=ru" : L" --lang=en");
        request.lpFile = image.c_str();
        request.lpParameters = args.c_str();
        request.nShow = SW_SHOWNORMAL;
        if (!ShellExecuteExW(&request)) showError(windowsError(GetLastError()));
        else note((russian() ? tool.russian : tool.english) + Text(L"."));
    }
    void openPackPanel(const wchar_t* uri) {
        if (const auto code = openPackUri(window_, uri); code) showError(windowsError(code));
    }
    void launchCru(CruAction action) {
        const wchar_t* args = L"--cru=editor";
        if (action != CruAction::Editor) {
            const bool reset = action == CruAction::Reset;
            const auto message = reset ? tr(L"Remove custom display overrides for all displays?") :
                                         tr(L"Restart the graphics driver now? The display can go black briefly.");
            if (MessageBoxW(window_, message, L"CRU", MB_OKCANCEL | MB_DEFBUTTON2 | MB_ICONWARNING) != IDOK) return;
            args = reset ? L"--cru=reset" : L"--cru=restart";
        }
        if (const auto code = runElevated(executable(), args); code) showError(windowsError(code));
    }
    void showCommandMenu(HWND anchor, std::initializer_list<MenuAction> actions) {
        const auto menu = CreatePopupMenu();
        if (!menu) return;
        for (const auto& action : actions) {
            if (!action.id) {
                AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                continue;
            }
            MENUITEMINFOW item{sizeof(item)};
            item.fMask = MIIM_ID | MIIM_FTYPE | MIIM_STATE | MIIM_STRING | MIIM_DATA;
            item.fType = MFT_OWNERDRAW;
            item.fState = action.enabled ? MFS_ENABLED : MFS_DISABLED;
            item.wID = action.id;
            item.dwTypeData = const_cast<wchar_t*>(tr(action.label));
            item.dwItemData = reinterpret_cast<ULONG_PTR>(&action);
            InsertMenuItemW(menu, GetMenuItemCount(menu), TRUE, &item);
        }
        RECT position{};
        GetWindowRect(anchor, &position);
        const auto command = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, position.left, position.bottom, window_, nullptr);
        DestroyMenu(menu);
        if (command) onCommand(command);
    }
    void showMoreMenu() {
        showCommandMenu(more_, {
            {PcReport, L"PC REPORT"}, {StateChanges, L"STATE CHANGES"}, {RecoveryTab, L"RECOVERY"},
            {ExportDiagnostic, L"EXPORT DIAGNOSTICS"}, {0, nullptr}, {IrqTab, L"IRQ AFFINITY"}, {HistoryTab, L"HISTORY"}, {JournalTab, L"LOG"},
            {0, nullptr}, {LanguageEnglish, L"English", russian()}, {LanguageRussian, L"Русский", !russian()},
            {ToggleEye, eyeVisible_ ? L"HIDE EYE" : L"SHOW EYE"},
            {ToggleEyeMotion, eyeMotion_ ? L"PAUSE EYE" : L"ANIMATE EYE", eyeVisible_}
        });
    }
    void showOptions() {
        if (page_ == Page::Report) {
            showCommandMenu(options_, {{PcReport,L"PC REPORT"},{StateChanges,L"STATE CHANGES"},
                {SaveBaseline,L"SAVE BASELINE"},{ExportDiagnostic,L"EXPORT DIAGNOSTICS"}});
        } else if (page_ == Page::Settings) {
            const auto row = settingsRow();
            bool canUndo = false;
            if (row >= 0) {
                const auto index = editing_ ? SendMessageW(parameter_, CB_GETCURSEL, 0, 0) : CB_ERR;
                canUndo = hasRestorePoint(working_[row], index == CB_ERR ? std::nullopt : std::optional<size_t>(index));
            }
            showCommandMenu(options_, {
                {Refresh, L"REFRESH"}, {ToggleFavorite, L"TOGGLE FAVORITE", row >= 0},
                {FavoriteFilter, favoritesOnly_ ? L"SHOW ALL" : L"FAVORITES ONLY"}, {EditValues, editing_ ? L"CLOSE VALUE EDITOR" : L"EDIT VALUES",
                                            row >= 0 && !working_[row].targets.empty()},
                {Undo, editing_ ? L"UNDO SELECTED VALUE" : L"UNDO SELECTED TWEAK", canUndo},
                {LoadProfile, L"LOAD PROFILE"}, {SaveProfile, L"SAVE PROFILE", !checked().empty()},
                {0, nullptr}, {ResetFilters, L"CLEAR SEARCH AND FILTERS"}
            });
        } else if (page_ == Page::Preview) {
            showCommandMenu(options_, {{Refresh, L"REFRESH"}, {UndoBatch, L"UNDO BATCH", lastBatch().has_value()},
                {LoadProfile, L"LOAD PROFILE"}, {SaveProfile, L"SAVE PROFILE", !checked().empty()}});
        } else if (page_ == Page::Setup) {
            const bool canEdit = setupReadable_ && !setupRunning_;
            showCommandMenu(options_, {
                {SetupVerify, L"VERIFY QUEUE", canEdit && !setup_.empty()},
                {SetupRemoveStep, L"REMOVE STEP", canEdit && selectedRow(setupList_) >= 0},
                {SetupRemove, L"CLEAR FINISHED", canEdit && std::ranges::any_of(setup_, [](const SetupStep& step) {
                    return step.state == SetupState::Done;
                })}
            });
        } else if (page_ == Page::Pack && packMode_ == PackMode::Apps) {
            const auto index = SendMessageW(packAppList_, CB_GETCURSEL, 0, 0);
            const bool app = index >= 0 && static_cast<size_t>(index) < packApps().size();
            const bool removable = app && installedApps_ && (*installedApps_ & (1u << index)) && !setupRunning_ && !installer_;
            showCommandMenu(options_, {
                {PackRefresh, L"REFRESH"}, {PackAppStore, L"STORE PAGE", app},
                {PackAppRemove, L"REMOVE APP", removable}, {PackApps, L"INSTALLED APPS"}
            });
        } else if (page_ == Page::Pack && packMode_ == PackMode::Nvidia) {
            showCommandMenu(options_, {{SetupAddV4, L"ADD V4 TO SETUP", !setupRunning_},
                                      {SetupAddDriver, L"ADD NVIDIA DRIVER", !setupRunning_}});
        } else if (page_ == Page::Pack) {
            showCommandMenu(options_, {
                {Activation, L"ACTIVATION"}, {PackNetwork, L"NETWORK"}, {PackTasks, L"TASK SCHEDULER"},
                {PackNotifications, L"NOTIFICATIONS"}, {0, nullptr},
                {CruRestart, L"RESTART GPU"}, {CruReset, L"RESET EDID"}, {0, nullptr},
                {PackInventory, showPackContents_ ? L"SYSTEM STATUS" : L"PACK CONTENTS"}
            });
        }
    }
    void onCommand(int id) {
        if (id >= CpuStart && id < CpuStart + static_cast<int>(cpuCount()) && selectedRow(devices_) >= 0) {
            const auto row = selectedRow(devices_);
            const auto& device = available_[row];
            irqMask_ ^= uint64_t{1} << (id - CpuStart);
            draftIrq_[device.id] = irqMask_;
            cell(devices_, row, 1, irqMask_ ? tr(L"Staged") : tr(L"No CPUs selected"));
            updateIrqButtons();
            updateDetail();
            return;
        }
        switch (id) {
        case PcReport: hardwareReport(); break;
        case StateChanges: stateReport(); break;
        case SaveBaseline: saveBaseline(); break;
        case ExportDiagnostic: exportDiagnostic(); break;
        case ToggleFavorite: toggleFavorite(); break;
        case FavoriteFilter: favoritesOnly_ = !favoritesOnly_; rebuildSettings(); break;
        case RecoveryTab: setPage(Page::Recovery); break;
        case CancelWork: cancelRequested_ = true; updateProgress(); break;
        case HardwareNav:openHardware();break;
        case SystemNav:openSystem();break;
        case AdvancedMode:toggleAdvancedMode();break;
        case TechnicalDetails:setTechnicalDetails(!technicalDetails_);break;
        case WindowsTools:showCommandMenu(windowsTools_,{{Activation,L"ACTIVATION"},{PackNetwork,L"NETWORK"},{PackTasks,L"TASK SCHEDULER"},{PackNotifications,L"NOTIFICATIONS"},{CruRestart,L"RESTART GPU"},{CruReset,L"RESET EDID"}});break;
        case More: showMoreMenu(); break;
        case ToggleEye: toggleEye(); break;
        case ToggleEyeMotion: toggleEyeMotion(); break;
        case Options: showOptions(); break;
        case ToggleFilters: filtersShown_ = !filtersShown_; layout(); break;
        case ResetFilters:
            for (auto combo : {stateFilter_, hardwareFilter_, restartFilter_}) SendMessageW(combo, CB_SETCURSEL, 0, 0);
            setText(search_, L"");
            rebuildSettings();
            break;
        case PackAppsMode: setPackMode(PackMode::Apps); break;
        case PackNvidiaMode: setPackMode(PackMode::Nvidia); break;
        case PackToolsMode: setPackMode(PackMode::Tools); break;
        case PackInventory: showPackContents_ = !showPackContents_; showPackReport(); layout(); break;
        case LanguageEnglish: updateLanguage(Language::English); break;
        case LanguageRussian: updateLanguage(Language::Russian); break;
        case AuthorLink: {
            const auto menu = CreatePopupMenu();
            if (!menu) { showError(windowsError(GetLastError())); break; }
            const MenuAction links[] = {{1, L"GitHub"}, {2, L"Telegram"},
                                        {3, russian() ? L"Открыть оба" : L"Open both"}};
            const auto background = CreateSolidBrush(panel);
            MENUINFO info{sizeof(info)};
            info.fMask = MIM_BACKGROUND | MIM_STYLE;
            info.hbrBack = background;
            info.dwStyle = MNS_NOCHECK;
            SetMenuInfo(menu, &info);
            for (const auto& link : links) {
                MENUITEMINFOW item{sizeof(item)};
                item.fMask = MIIM_ID | MIIM_FTYPE | MIIM_DATA;
                item.fType = MFT_OWNERDRAW;
                item.wID = link.id;
                item.dwItemData = reinterpret_cast<ULONG_PTR>(&link);
                InsertMenuItemW(menu, GetMenuItemCount(menu), TRUE, &item);
            }
            RECT anchor{};
            GetWindowRect(authorLink_, &anchor);
            const auto choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_LEFTALIGN | TPM_BOTTOMALIGN,
                                               anchor.left, anchor.top, 0, window_, nullptr);
            DestroyMenu(menu);
            if (background) DeleteObject(background);
            const auto openLink = [&](const wchar_t* url) {
                const auto result = reinterpret_cast<INT_PTR>(ShellExecuteW(window_, L"open", url,
                                                                            nullptr, nullptr, SW_SHOWNORMAL));
                if (result <= 32) showError(russian() ? L"Не удалось открыть ссылку." : L"Could not open link.");
            };
            if (choice == 1 || choice == 3) openLink(brand::githubUrl);
            if (choice == 2 || choice == 3) openLink(brand::telegramUrl);
            break;
        }
        case SettingsTab: case PreviewBack: setPage(Page::Settings); break;
        case IrqTab: setPage(Page::Irq); break;
        case PreviewTab: setPage(Page::Preview); break;
        case JournalTab: setPage(Page::Journal); break;
        case PackTab: packMode_=PackMode::Apps;setPage(Page::Pack);break;
        case SetupTab: setPage(Page::Setup); break;
        case HistoryTab: setPage(Page::History); break;
        case SetupRun: runSetupQueue(); break;
        case SetupCapture: addCheckedSetupTweaks(); break;
        case SetupAddApp: {
            const auto index = SendMessageW(packAppList_, CB_GETCURSEL, 0, 0);
            if (index >= 0 && static_cast<size_t>(index) < packApps().size())
                addSetupSteps({{L"app:" + Text(packApps()[index].installId)}});
            break;
        }
        case SetupAddV4: addSetupSteps({{nvidiaPresetStep}}); break;
        case SetupAddDriver: addSetupSteps({{nvidiaDriverStep}}); break;
        case SetupVerify: verifySetupQueue(); break;
        case SetupRemoveStep: removeSelectedSetupStep(); break;
        case SetupRemove:
            if (!setupRunning_) {
                std::erase_if(setup_, [](const SetupStep& step) { return step.state == SetupState::Done; });
                persistSetup();
                renderSetup();
            }
            break;
        case HistoryRefresh: if (page_ == Page::Recovery) refreshRecovery(); else refreshHistory(); break;
        case HistoryRestore: if (page_ == Page::Recovery) restoreRecovery(); else restoreHistoryEntry(); break;
        case PackRefresh: refreshPack(); break;
        case PackOpen: launchPackTool(); break;
        case Activation: openPackPanel(L"ms-settings:activation"); break;
        case PackNetwork: openPackPanel(L"ms-settings:network-status"); break;
        case PackApps: openPackPanel(L"ms-settings:appsfeatures"); break;
        case PackTasks: openPackPanel(systemPath(L"taskschd.msc").c_str()); break;
        case PackAppRemove: managePackApp(false); break;
        case PackAppInstall: installSelectedPackApp(); break;
        case PackAppStore: managePackApp(true); break;
        case NvidiaApply: applyNvidiaV4(false); break;
        case NvidiaCheck: checkNvidiaV4(); break;
        case NvidiaUndo: applyNvidiaV4(true); break;
        case PackNotifications: openPackPanel(L"ms-settings:notifications"); break;
        case CruOpen: launchCru(CruAction::Editor); break;
        case CruRestart: launchCru(CruAction::Restart); break;
        case CruReset: launchCru(CruAction::Reset); break;
        case DeviceLaunch: launchDevice(); break;
        case Refresh:
            if (page_ == Page::Irq) refreshDevices();
            else {
                if (page_ == Page::Settings) {
                    populateDriverChoices();
                    const auto refreshed = runTask([&] { return configuredCatalog(); });
                    for (size_t i = 0; i < working_.size(); ++i) {
                        if (working_[i].binding == Binding::None && working_[i].id != L"pack-usb-power") continue;
                        working_[i] = refreshed[i];
                        for (auto it = edits_.lower_bound({i, 0}); it != edits_.end() && it->first.first == i;)
                            it = edits_.erase(it);
                    }
                }
                refreshSettings(true);
                if (page_ == Page::Preview) refreshPreview();
            }
            footer_ = tr(L"Refreshed.");
            InvalidateRect(window_, nullptr, FALSE);
            break;
        case Apply: applySettings(); break;
        case CheckIrq: handleIrq(false); break;
        case ApplyIrq: handleIrq(true); break;
        case EditValues:
            if(!advancedMode_)return;
            technicalDetails_=true;
            if (settingsRow() < 0) return;
            editing_ = !editing_;
            editorRow_ = -1;
            layout();
            updateDetail();
            break;
        case Stage: case Remove: case Reset: queueValue(id); break;
        case Undo: undoSelection(false); break;
        case UndoIrq: undoSelection(true); break;
        case UndoBatch: restoreBatch(); break;
        case LoadProfile: profileFile(false); break;
        case SaveProfile: profileFile(true); break;
        case LoadIrq: irqProfileFile(false); break;
        case SaveIrq: irqProfileFile(true); break;
        }
    }
    LRESULT notify(NMHDR* notice) {
        if(notice->idFrom==SettingsList&&notice->code==NM_CLICK){
            const auto* click=reinterpret_cast<NMITEMACTIVATE*>(notice);
            if(click->iItem>=0&&click->iSubItem==3&&static_cast<size_t>(click->iItem)<visibleRows_.size()){
                select(settings_,click->iItem);toggleFavorite();return 0;
            }
        }
        if (notice->code == LVN_ITEMCHANGED && !populating_) {
            const auto* change = reinterpret_cast<NMLISTVIEW*>(notice);
            const auto delta = change->uOldState ^ change->uNewState;
            if (notice->idFrom == SettingsList) {
                if (delta & LVIS_SELECTED) { technicalDetails_=false;updateDetail();layout(); }
                if ((delta & LVIS_STATEIMAGEMASK) && change->iItem >= 0 &&
                    static_cast<size_t>(change->iItem) < visibleRows_.size()) {
                    marked_[visibleRows_[change->iItem]] = ((change->uNewState & LVIS_STATEIMAGEMASK) >> 12) == 2;
                    updateCount();
                }
            }
            if (notice->idFrom == DeviceList && (delta & LVIS_SELECTED)) updateDeviceSelection();
            if (notice->idFrom == HistoryList && (delta & LVIS_SELECTED)) { if (page_ == Page::Recovery) previewRecovery(); else previewHistory(); }
            if (notice->idFrom == SetupList && (delta & LVIS_SELECTED)) renderSetupDetail();
        }
        if (notice->code == NM_CUSTOMDRAW && (notice->idFrom == SettingsList || notice->idFrom == DeviceList ||
            notice->idFrom == SetupList || notice->idFrom == HistoryList)) {
            auto* drawing = reinterpret_cast<NMLVCUSTOMDRAW*>(notice);
            const auto stage = drawing->nmcd.dwDrawStage;
            if (stage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
            if (stage == CDDS_ITEMPREPAINT) return CDRF_NOTIFYSUBITEMDRAW;
            if (stage == (CDDS_ITEMPREPAINT | CDDS_SUBITEM)) {
                drawing->clrText = white;
                drawing->clrTextBk = panel;
                const auto list = notice->hwndFrom;
                if (drawing->iSubItem == 0 &&
                    static_cast<int>(drawing->nmcd.dwItemSpec) == selectedRow(list))
                    drawing->clrText = orange;
                if (notice->idFrom == SettingsList && drawing->iSubItem == 1 && drawing->nmcd.dwItemSpec < visibleRows_.size()) {
                    const auto i = visibleRows_[drawing->nmcd.dwItemSpec];
                    drawing->clrText = resultErrors_[i] || conflicts_[i] ? red : stateColor(reports_[i].state);
                } else if (notice->idFrom == SettingsList && drawing->iSubItem == 3) {
                    drawing->clrText = orange;
                }
                return CDRF_NEWFONT;
            }
        }
        return 0;
    }
    void drawButton(const DRAWITEMSTRUCT& draw) {
        if (draw.CtlType == ODT_MENU && draw.itemData) {
            const auto& action = *reinterpret_cast<const MenuAction*>(draw.itemData);
            const bool selected = (draw.itemState & ODS_SELECTED) != 0;
            const bool authorMenu = action.id >= 1 && action.id <= 3;
            if (authorMenu) {
                fill(draw.hDC, draw.rcItem, selected ? orange : border);
                auto inside = draw.rcItem;
                InflateRect(&inside, -px(1), -px(1));
                fill(draw.hDC, inside, selected ? RGB(49, 23, 12) : panel);
            } else fill(draw.hDC, draw.rcItem, selected ? RGB(49, 23, 12) : panel);
            auto line = draw.rcItem;
            line.left += px(12);
            line.right -= px(12);
            drawText(draw.hDC, tr(action.label), line, action.enabled ? selected ? orange : white : dim,
                     authorMenu ? mono_ : normal_, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
            return;
        }
        if (darkCombo(draw.CtlID)) {
            const bool selected = (draw.itemState & ODS_SELECTED) != 0;
            fill(draw.hDC, draw.rcItem, selected ? RGB(49, 23, 12) : panel);
            const auto length = SendMessageW(draw.hwndItem, CB_GETLBTEXTLEN, draw.itemID, 0);
            if (length != CB_ERR && length < 1024) {
                Text caption(length + 1, L'\0');
                SendMessageW(draw.hwndItem, CB_GETLBTEXT, draw.itemID, reinterpret_cast<LPARAM>(caption.data()));
                caption.resize(length);
                auto label = draw.rcItem;
                label.left += px(5);
                drawText(draw.hDC, caption, label, selected ? orange : white,
                         mono_, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
            }
            if ((draw.itemState & ODS_FOCUS) && !(draw.itemState & ODS_NOFOCUSRECT)) DrawFocusRect(draw.hDC, &draw.rcItem);
            return;
        }
        if (draw.CtlID == AuthorLink) {
            fill(draw.hDC, draw.rcItem, black);
            drawText(draw.hDC, brand::telegram, draw.rcItem, orange, linkFont_, DT_SINGLELINE | DT_VCENTER);
            if ((draw.itemState & ODS_FOCUS) && !(draw.itemState & ODS_NOFOCUSRECT)) DrawFocusRect(draw.hDC, &draw.rcItem);
            return;
        }
        const bool selectedTab = draw.CtlID == static_cast<UINT>(activeNavigationId()) ||
                                 (draw.CtlID == AdvancedMode && advancedMode_) ||
                                 (draw.CtlID == ToggleFilters && filtersShown_) ||
                                 (page_ == Page::Pack && ((draw.CtlID == PackAppsMode && packMode_ == PackMode::Apps) ||
                                   (draw.CtlID == PackNvidiaMode && packMode_ == PackMode::Nvidia) ||
                                   (draw.CtlID == PackToolsMode && packMode_ == PackMode::Tools)));
        const bool cpu = draw.CtlID >= CpuStart && draw.CtlID < CpuStart + processors_.size();
        const bool checked = cpu && (irqMask_ & (uint64_t{1} << (draw.CtlID - CpuStart)));
        const bool disabled = (draw.itemState & ODS_DISABLED) != 0;
        const bool accent = draw.CtlID == Apply || draw.CtlID == ApplyIrq || draw.CtlID == PackAppInstall ||
                            draw.CtlID == SetupRun || draw.CtlID == NvidiaApply;
        const bool pressed = (draw.itemState & ODS_SELECTED) != 0;
        const auto frame = disabled ? border : selectedTab || checked || accent ? orange : border;
        fill(draw.hDC, draw.rcItem, frame);
        RECT inside = draw.rcItem;
        InflateRect(&inside, -px(1), -px(1));
        const auto background = disabled ? panel : checked ? RGB(49, 23, 12) :
                                pressed || selectedTab ? RGB(29, 15, 9) : panel;
        fill(draw.hDC, inside, background);
        const bool navigation=draw.CtlID==SettingsTab||draw.CtlID==HardwareNav||draw.CtlID==PackTab||draw.CtlID==SetupTab||draw.CtlID==RecoveryTab||draw.CtlID==SystemNav;
        if(navigation)inside.left+=px(14);
        drawText(draw.hDC, windowText(draw.hwndItem), inside,
                 disabled ? dim : accent || selectedTab || checked ? orange : white,
                 cpu ? small_ : heading_, (navigation?DT_LEFT:DT_CENTER) | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if ((draw.itemState & ODS_FOCUS) && !(draw.itemState & ODS_NOFOCUSRECT)) {
            InflateRect(&inside, -px(3), -px(3));
            DrawFocusRect(draw.hDC, &inside);
        }
    }
    const wchar_t* pageTitle() const {
        switch (page_) {
        case Page::Settings:return tr(L"Tweaks");
        case Page::Preview:return tr(L"Review changes");
        case Page::Setup:return tr(L"Queue");
        case Page::Pack:return packMode_==PackMode::Nvidia?L"NVIDIA":tr(L"Applications");
        case Page::Hardware:return tr(L"Hardware");
        case Page::System:return tr(L"System");
        case Page::Irq: return tr(L"IRQ AFFINITY");
        case Page::Journal: return tr(L"LOG");
        case Page::Report: return reportTitle_.c_str();
        case Page::Recovery: return tr(L"RECOVERY");
        case Page::History: return tr(L"HISTORY");
        default: return nullptr;
        }
    }
    RECT eyeBounds(const RECT&, bool& large) const {
        large=false;return {px(18),px(14),px(114),px(58)};
    }
    void invalidateEye() {
        RECT client{};
        GetClientRect(window_, &client);
        bool large = false;
        const auto bounds = eyeBounds(client, large);
        InvalidateRect(window_, &bounds, FALSE);
    }
    void refreshEyeTimer(bool active) {
        const bool play = eyeVisible_ && eyeAnimation_ && active && !IsIconic(window_);
        if (play && !eyeTimerRunning_) {
            eyeStarted_ = GetTickCount64() - eyeElapsed_;
            eyeTimerRunning_ = SetTimer(window_, eyeTimer, 40, nullptr) != 0;
        }
        if (!play && eyeTimerRunning_) {
            KillTimer(window_, eyeTimer);
            eyeTimerRunning_ = false;
        }
    }
    void toggleEye() {
        const DWORD visible = eyeVisible_ ? 0 : 1;
        const auto error = RegSetKeyValueW(HKEY_CURRENT_USER, eyePreferences, L"EyeVisible", REG_DWORD, &visible, sizeof(visible));
        if (error) { showError(windowsError(error)); return; }
        eyeVisible_ = visible != 0;
        eyeElapsed_ = 0;
        eyeStarted_ = GetTickCount64();
        refreshEyeTimer(GetActiveWindow() == window_);
        invalidateEye();
    }
    void toggleEyeMotion() {
        const DWORD animate=eyeAnimation_?0:1;
        const auto error=RegSetKeyValueW(HKEY_CURRENT_USER,eyePreferences,L"LogoAnimation",REG_DWORD,&animate,sizeof(animate));
        if(error){showError(windowsError(error));return;}
        eyeAnimation_=animate!=0;eyeElapsed_=0;eyeStarted_=GetTickCount64();
        refreshEyeTimer(GetActiveWindow()==window_);invalidateEye();
    }

public:
    App(HINSTANCE instance, Startup startup) : instance_(instance), startup_(std::move(startup)) {}
    ~App() {
        if (installer_) CloseHandle(installer_);
        if (nvidiaWorker_) CloseHandle(nvidiaWorker_);
        if (setupProcess_) CloseHandle(setupProcess_);
        releaseSetupLock();
        destroyFonts();
        if (fontResource_) RemoveFontMemResourceEx(fontResource_);
        if (boxes_) ImageList_Destroy(boxes_);
        DeleteObject(pane_);
    }

    static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
        if (message == WM_NCCREATE) {
            const auto create = reinterpret_cast<CREATESTRUCTW*>(lParam);
            auto* app = static_cast<App*>(create->lpCreateParams);
            app->window_ = window;
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
        }
        const auto app = reinterpret_cast<App*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        return app ? app->dispatch(window, message, wParam, lParam) : DefWindowProcW(window, message, wParam, lParam);
    }
    LRESULT dispatch(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
        if (taskBusy_ && message == WM_APP + 10) { deferredSetup_ = true; return 0; }
        if (taskBusy_ && message == WM_COMMAND && LOWORD(wParam) == CancelWork) { cancelRequested_ = true; return 0; }
        if (taskBusy_ && (message == WM_COMMAND || message == WM_NOTIFY ||
            (message == WM_TIMER && wParam != eyeTimer && wParam != progressTimer))) return 0;
        switch (message) {
        case WM_CLOSE:
            if (operationActive()) {
                note(tr(L"Wait for the current operation to finish before closing."));
                return 0;
            }
            DestroyWindow(window); return 0;
        case WM_QUERYENDSESSION: return !operationActive();
        case WM_CREATE: create(); return 0;
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) layout();
            refreshEyeTimer(wParam != SIZE_MINIMIZED && GetActiveWindow() == window);
            return 0;
        case WM_ACTIVATE:
            refreshEyeTimer(LOWORD(wParam) != WA_INACTIVE && !HIWORD(wParam));
            return DefWindowProcW(window, message, wParam, lParam);
        case WM_GETMINMAXINFO: {
            auto* limits = reinterpret_cast<MINMAXINFO*>(lParam);
            limits->ptMinTrackSize.x = px(1100);
            limits->ptMinTrackSize.y = px(650);
            return 0;
        }
        case WM_DPICHANGED: {
            dpi_ = HIWORD(wParam);
            updateFonts();
            const auto* suggested = reinterpret_cast<RECT*>(lParam);
            SetWindowPos(window, nullptr, suggested->left, suggested->top, suggested->right - suggested->left,
                         suggested->bottom - suggested->top, SWP_NOZORDER | SWP_NOACTIVATE);
            layout();
            return 0;
        }
        case WM_PAINT: paint(); return 0;
        case WM_TIMER:
            if (wParam == progressTimer) { updateProgress(); return 0; }
            if (wParam == eyeTimer) {
                if (eyeTimerRunning_) {
                    eyeElapsed_ = GetTickCount64() - eyeStarted_;
                    invalidateEye();
                }
                return 0;
            }
            if (wParam == packTimer) { refreshPackJobs(); return 0; }
            if (wParam == setupTimer) { checkSetupProcess(); return 0; }
            return DefWindowProcW(window, message, wParam, lParam);
        case WM_APP + 10: advanceSetup(); return 0;
        case WM_SETCURSOR:
            if (reinterpret_cast<HWND>(wParam) == authorLink_) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
            return DefWindowProcW(window, message, wParam, lParam);
        case WM_ERASEBKGND: return 1;
        case WM_MEASUREITEM: {
            auto* measure = reinterpret_cast<MEASUREITEMSTRUCT*>(lParam);
            if (measure->CtlType == ODT_MENU && measure->itemData) {
                const auto& action = *reinterpret_cast<const MenuAction*>(measure->itemData);
                measure->itemWidth = std::max<LONG>(px(186), textWidth(tr(action.label), action.id >= 1 && action.id <= 3 ? mono_ : normal_) + px(24));
                measure->itemHeight = px(action.id >= 1 && action.id <= 3 ? 36 : 28);
                return TRUE;
            }
            if (!darkCombo(measure->CtlID)) return FALSE;
            measure->itemHeight = px(24);
            return TRUE;
        }
        case WM_DRAWITEM: drawButton(*reinterpret_cast<DRAWITEMSTRUCT*>(lParam)); return TRUE;
        case WM_COMMAND:
            if (LOWORD(wParam) == Parameter && HIWORD(wParam) == CBN_SELCHANGE && settingsRow() >= 0)
                showEditor(settingsRow(), true);
            else if (LOWORD(wParam) == PackAppList && HIWORD(wParam) == CBN_SELCHANGE)
                updateAppButtons();
            else if ((LOWORD(wParam) == FindTweak && HIWORD(wParam) == EN_CHANGE) ||
                ((LOWORD(wParam) == FilterState || LOWORD(wParam) == FilterHardware || LOWORD(wParam) == FilterRestart) &&
                 HIWORD(wParam) == CBN_SELCHANGE))
                rebuildSettings();
            else if ((LOWORD(wParam) == EthernetTarget || LOWORD(wParam) == NvidiaTarget) && HIWORD(wParam) == CBN_SELCHANGE)
                useDriverChoice(LOWORD(wParam) == EthernetTarget ? 0 : 1);
            else if (HIWORD(wParam) == BN_CLICKED) onCommand(LOWORD(wParam));
            return 0;
        case WM_NOTIFY: return notify(reinterpret_cast<NMHDR*>(lParam));
        case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: {
            const auto dc = reinterpret_cast<HDC>(wParam);
            SetTextColor(dc, white);
            SetBkColor(dc, panel);
            return reinterpret_cast<LRESULT>(pane_);
        }
        case WM_DESTROY: PostQuitMessage(0); return 0;
        default: return DefWindowProcW(window, message, wParam, lParam);
        }
    }
    int run(bool openIrq, int show) {
        SetCurrentProcessExplicitAppUserModelID(brand::appId);
        INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES | ICC_PROGRESS_CLASS};
        InitCommonControlsEx(&controls);
        WNDCLASSEXW type{sizeof(type)};
        type.lpfnWndProc = procedure;
        type.hInstance = instance_;
        type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        type.hIcon = static_cast<HICON>(LoadImageW(instance_, MAKEINTRESOURCEW(brand::icon), IMAGE_ICON,
                                                  GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_SHARED));
        type.hIconSm = static_cast<HICON>(LoadImageW(instance_, MAKEINTRESOURCEW(brand::icon), IMAGE_ICON,
                                                    GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED));
        type.lpszClassName = windowClass;
        if (!RegisterClassExW(&type)) return 1;
        const int dpi = GetDpiForSystem();
        RECT work{};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        const int width = std::min<int>(MulDiv(1380, dpi, 96), work.right - work.left);
        const int height = std::min<int>(MulDiv(850, dpi, 96), work.bottom - work.top);
        auto window = CreateWindowExW(0, windowClass, brand::title, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                      work.left + (work.right - work.left - width) / 2,
                                      work.top + (work.bottom - work.top - height) / 2,
                                      width, height, nullptr, nullptr, instance_, this);
        if (!window) return 2;
        if (startup_.testUi) {
            const bool enabled = IsWindowEnabled(tabs_[0]);
            PostMessageW(window, WM_APP + 10, 0, 0);
            PostMessageW(window, WM_CLOSE, 0, 0);
            PostMessageW(window, WM_COMMAND, CancelWork, 0);
            const int result = runTask([] { Sleep(80); return 37; }, true);
            MSG deferred{};
            const bool resumed = PeekMessageW(&deferred, window, WM_APP + 10, WM_APP + 10, PM_REMOVE);
            const bool passed = result == 37 && resumed && cancelRequested_ && IsWindow(window) && !taskBusy_ &&
                enabled && IsWindowEnabled(tabs_[0]);
            hardwareReport();
            const bool hardware = page_ == Page::Report && !reportHasBaseline_ && reportBody_.find(L"CPU:") != Text::npos;
            stateReport();
            const bool snapshot = page_ == Page::Report && reportHasBaseline_ && !reportBody_.empty();
            setPage(Page::Recovery);
            const bool recovery = page_ == Page::Recovery && IsWindow(historyList_);
            setPage(Page::Settings);
            const bool ready = !taskBusy_ && IsWindowEnabled(tabs_[0]);
            advancedMode_=false;favoritesOnly_=false;setPage(Page::Settings);rebuildSettings();
            const auto basicCount=visibleRows_.size();
            bool simple=std::ranges::all_of(visibleRows_,[&](size_t i){return !advancedTweak(working_[i]);});
            advancedMode_=true;rebuildSettings();bool expanded=visibleRows_.size()>basicCount;
            advancedMode_=false;rebuildSettings();
            const auto mouse=std::ranges::find(working_,L"mouse-accel",&Tweak::id);
            if(mouse!=working_.end())selectSettings(static_cast<size_t>(mouse-working_.begin()));
            setTechnicalDetails(false);const bool compact=windowText(details_).find(L"HKCU") == Text::npos;
            setTechnicalDetails(true);const bool technical=windowText(details_).find(L"HKCU") != Text::npos;
            reportTitle_=L"Layout test";setPage(Page::Report);
            SetWindowPos(window,nullptr,0,0,px(1200),px(800),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
            RECT small{};GetClientRect(journal_,&small);
            SetWindowPos(window,nullptr,0,0,px(1900),px(900),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
            RECT wide{};GetClientRect(journal_,&wide);
            const bool responsive=wide.right>small.right+px(500);
            bool navigation=true;
            HWND navs[]={tabs_[0],hardwareNav_,tabs_[1],tabs_[2],recoveryNav_,systemNav_};
            // Reproduce several visited tabs, then a same-size, same-position switch.
            for(const auto page:{Page::Settings,Page::System,Page::Recovery,Page::Hardware,Page::Setup,Page::Hardware}){
                for(auto nav:navs)ValidateRect(nav,nullptr);
                page_=page;packMode_=PackMode::Tools;layout();
                const auto expected=page==Page::Settings?SettingsTab:page==Page::System?SystemNav:page==Page::Recovery?RecoveryTab:page==Page::Setup?SetupTab:HardwareNav;
                size_t selected=0;
                for(auto nav:navs)selected+=GetDlgCtrlID(nav)==activeNavigationId();
                navigation=navigation&&selected==1&&activeNavigationId()==expected&&lastNavigationId_==expected;
            }
            DestroyWindow(window);
            return passed && hardware && snapshot && recovery && ready && simple && expanded && compact && technical && responsive && navigation ? 0 : 26;
        }
        if (openIrq) {
            const auto requestedDevice = startup_.irqDevice;
            setPage(Page::Irq);
            if (startup_.undo == L"irq" && startup_.sid == userSid() && admin_) {
                const auto i = selectedRow(devices_);
                if (i >= 0 && available_[i].id == requestedDevice) PostMessageW(window_, WM_COMMAND, UndoIrq, 0);
            }
        }
        ShowWindow(window, show);
        UpdateWindow(window);
        MSG message{};
        BOOL status;
        while ((status = GetMessageW(&message, nullptr, 0, 0)) > 0) {
            if (message.message == WM_KEYDOWN && message.wParam == VK_TAB && IsDialogMessageW(window, &message))
                continue;
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        return status < 0 ? 3 : static_cast<int>(message.wParam);
    }
};
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    int count = 0;
    auto args = CommandLineToArgvW(GetCommandLineW(), &count);
    Startup startup;
    bool irq = false, test = false, verifyBundle = false, runDevice = false, checkPackExtraction = false, checkPackApps = false;
    bool checkV4 = false, checkWinGet = false;
    std::optional<bool> changeV4;
    std::optional<size_t> packTool;
    std::optional<CruAction> cru;
    for (int i = 1; args && i < count; ++i) {
        const Text arg = args[i];
        if (arg == L"--self-test") test = true;
        if (arg == L"--self-test-ui") startup.testUi = true;
        if (arg == L"--recovery") startup.openRecovery = true;
        if (arg == L"--verify-bundle") verifyBundle = true;
        if (arg == L"--verify-extraction") checkPackExtraction = true;
        if (arg == L"--verify-apps") checkPackApps = true;
        if (arg == L"--verify-nvidia-v4") checkV4 = true;
        if (arg == L"--verify-winget") checkWinGet = true;
        if (arg == L"--setup" || arg == L"--setup-run") {
            startup.openSetup = true;
            startup.runSetup = arg == L"--setup-run";
        }
        if (arg.starts_with(L"--history=") && arg.size() == 26 &&
            arg.substr(10).find_first_not_of(L"0123456789ABCDEF") == Text::npos) startup.history = arg.substr(10);
        if (arg == L"--nvidia-v4=apply") changeV4 = false;
        if (arg == L"--nvidia-v4=undo") changeV4 = true;
        if (arg.starts_with(L"--pack-tool=")) {
            const auto index = arg.substr(12);
            if (index.empty() || index.size() > 3 || index.find_first_not_of(L"0123456789") != Text::npos)
                return ERROR_INVALID_PARAMETER;
            packTool = std::stoul(index);
        }
        if (arg == L"--device-tool") runDevice = true;
        if (arg == L"--cru=editor") cru = CruAction::Editor;
        if (arg == L"--cru=restart") cru = CruAction::Restart;
        if (arg == L"--cru=reset") cru = CruAction::Reset;
        if (arg == L"--irq") irq = true;
        if (arg == L"--lang=ru") startup.language = Language::Russian;
        if (arg == L"--lang=en") startup.language = Language::English;
        if (arg == L"--font=relicus") startup.relicus = true;
        if (arg.starts_with(L"--edits=")) startup.edits = arg.substr(8);
        if (arg.starts_with(L"--preview-stamp=")) startup.previewStamp = arg.substr(16);
        if (arg.starts_with(L"--undo=")) startup.undo = arg.substr(7);
        if (arg.starts_with(L"--undo-field=")) {
            const auto index = arg.substr(13);
            if (!index.empty() && index.size() <= 3 && index.find_first_not_of(L"0123456789") == Text::npos)
                startup.undoField = static_cast<size_t>(std::stoul(index));
        }
        if (arg == L"--apply") startup.autoApply = true;
        if (arg.starts_with(L"--user=")) startup.sid = arg.substr(7);
        if (arg.starts_with(L"--device=")) startup.irqDevice = arg.substr(9);
        if (arg.starts_with(L"--cpu=")) startup.irqProcessors = arg.substr(6);
        if (arg.starts_with(L"--selected=")) {
            const auto ids = arg.substr(11);
            size_t start = 0;
            while (start < ids.size()) {
                const auto end = ids.find(L',', start);
                startup.selected.push_back(ids.substr(start, end == Text::npos ? Text::npos : end - start));
                if (end == Text::npos) break;
                start = end + 1;
            }
        }
    }
    if (args) LocalFree(args);
    if (test) return selfTest() && toolsSelfTest() && localizationSelfTest() && setupQueueSelfTest() && packSelfTest() && featuresSelfTest() ? 0 : 20;
    if (verifyBundle) return verifyAssets() && verifyPackTools() &&
        FindResourceW(instance, MAKEINTRESOURCEW(brand::icon), RT_GROUP_ICON) ? 0 : 21;
    if (checkPackApps) return readPackApps().has_value() ? 0 : 22;
    if (checkV4) {
        const auto error = testNvidiaV4();
        if (error.empty()) return 0;
        const auto stderrHandle = GetStdHandle(STD_ERROR_HANDLE);
        const auto length = WideCharToMultiByte(CP_UTF8, 0, error.data(), static_cast<int>(error.size()),
                                               nullptr, 0, nullptr, nullptr);
        std::string utf8(length, '\0');
        if (length) {
            WideCharToMultiByte(CP_UTF8, 0, error.data(), static_cast<int>(error.size()), utf8.data(), length, nullptr, nullptr);
            DWORD written = 0;
            WriteFile(stderrHandle, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
        }
        return 23;
    }
    if (checkWinGet) return testPackInstaller() ? 0 : 24;
    if (checkPackExtraction) {
        AssetDirectory bynd(true);
        if (!verifyAssets() || bynd.add(Asset::Device, L"BYND-TOOL.exe").empty()) return ERROR_INVALID_DATA;
        for (size_t i = 0; i < packTools().size(); ++i)
            if (const auto error = launchBundledPackTool(i, true); error) return static_cast<int>(error);
        return 0;
    }
    setUiLanguage(startup.language.value_or(storedLanguage()));
    if ((startup.runSetup || startup.openRecovery || !startup.history.empty()) && !startup.sid.empty() && startup.sid != userSid()) {
        MessageBoxW(nullptr, tr(L"Use the original Windows account to resume this operation."), brand::title, MB_OK | MB_ICONWARNING);
        return ERROR_ACCESS_DENIED;
    }
    if (changeV4) {
        const auto error = changeNvidiaV4(*changeV4);
        if (!error.empty()) MessageBoxW(nullptr, error.c_str(), L"LLC-OPTIMIZED-V4", MB_OK | MB_ICONERROR);
        return error.empty() ? 0 : 25;
    }
    if (packTool) {
        const auto code = launchBundledPackTool(*packTool);
        if (code) MessageBoxW(nullptr, windowsError(code).c_str(), brand::title, MB_OK | MB_ICONERROR);
        return static_cast<int>(code);
    }
    if (runDevice) {
        const auto code = launchBundledDevice();
        if (code) MessageBoxW(nullptr, windowsError(code).c_str(), L"Device Tweaker", MB_OK | MB_ICONERROR);
        return static_cast<int>(code);
    }
    if (cru) {
        const auto code = launchBundledCru(*cru);
        if (code) MessageBoxW(nullptr, windowsError(code).c_str(), L"CRU", MB_OK | MB_ICONERROR);
        return static_cast<int>(code);
    }
    App app(instance, std::move(startup));
    return app.run(irq, show);
}
