#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <winhttp.h>
#include <shellapi.h>
#include <shlobj.h>
#include <gdiplus.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cwchar>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <vector>
#include <ctime>
#include <cstring>
#include <cwctype>
#include <limits>
#include <cctype>
#include <cstdio>


#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "comctl32.lib")

using namespace Gdiplus;
namespace fs = std::filesystem;

namespace {
constexpr int kWidth = 1360;
constexpr int kHeight = 820;
constexpr int kSidebarWidth = 258;
constexpr wchar_t kWindowClass[] = L"SilverwareCppLauncherWindow";
constexpr wchar_t kTitle[] = L"Silverware Launcher";

struct Hitbox {
    std::wstring id;
    RectF bounds;
};

struct LauncherState {
    HWND hwnd = nullptr;
    HINSTANCE instance = nullptr;
    int page = 0; // 0=Overview, 1=Profiles, 2=Settings, 3=About
    int selectedProfile = 0;
    bool confirmLaunch = false;
    bool rememberPage = true;
    std::wstring hovered;
    std::wstring pressed;
    std::wstring status = L"Ready  |  Steam integration available";
    std::vector<Hitbox> hitboxes;
    fs::path appdataDir;
    fs::path prefsFile;
    HFONT controlFont = nullptr;
    HBRUSH inputBrush = nullptr;
    HWND authKey = nullptr;
    HWND authButton = nullptr;
    bool authenticated = false;
    int authMode = 0; // 0 = 24-hour access key, 1 = lifetime account login
    HWND authEmail = nullptr;
    HWND authPassword = nullptr;
    std::wstring authPlan;
    std::wstring deviceToken;
    std::wstring deviceHwid;
    bool authBusy = false;
    std::wstring authMessage = L"Enter your Silverware access key to continue.";

} g;

constexpr int kIdAuthKey = 5101;
constexpr int kIdAuthButton = 5102;
constexpr int kIdAuthEmail = 5103;
constexpr int kIdAuthPassword = 5104;
constexpr UINT kAuthFinished = WM_APP + 84;
constexpr wchar_t kAuthHost[] = L"silverware-auth.jlabisdabest.workers.dev"; // must match your deployed Worker
// Public website (GitHub Pages). Used by the "get a key" / "create account" links on the login screens.
constexpr wchar_t kSiteUrl[] = L"https://jlabisdabest-sudo.github.io/silverware-website";

struct AuthResult { bool valid = false; std::wstring plan; std::wstring deviceToken; std::wstring deviceHwid; std::wstring message; };
struct AuthJob { HWND hwnd = nullptr; int mode = 0; std::wstring hwid; std::wstring key; std::wstring email; std::wstring password; };

Color RgbColor(BYTE r, BYTE green, BYTE b) { return Color(255, r, green, b); }
Color bg() { return RgbColor(9, 10, 16); }
Color sidebar() { return RgbColor(13, 14, 22); }
Color panel() { return RgbColor(20, 21, 31); }
Color panelAlt() { return RgbColor(27, 28, 41); }
Color border() { return RgbColor(49, 47, 69); }
Color titleColor() { return RgbColor(242, 240, 250); }
Color muted() { return RgbColor(164, 161, 181); }
Color dimmed() { return RgbColor(112, 108, 132); }
Color accent() { return RgbColor(167, 139, 250); }
Color subtleGreen() { return RgbColor(167, 139, 250); }

void Rounded(Graphics& canvas, const RectF& r, REAL radius, const Color& fill, const Color& stroke = Color(0, 0, 0, 0)) {
    GraphicsPath path;
    REAL diameter = std::min(radius * 2.0f, std::min(r.Width, r.Height));
    if (diameter < 1.0f) diameter = 1.0f;
    path.AddArc(r.X, r.Y, diameter, diameter, 180.0f, 90.0f);
    path.AddArc(r.GetRight() - diameter, r.Y, diameter, diameter, 270.0f, 90.0f);
    path.AddArc(r.GetRight() - diameter, r.GetBottom() - diameter, diameter, diameter, 0.0f, 90.0f);
    path.AddArc(r.X, r.GetBottom() - diameter, diameter, diameter, 90.0f, 90.0f);
    path.CloseFigure();
    SolidBrush brush(fill);
    canvas.FillPath(&brush, &path);
    if (stroke.GetA() != 0) {
        Pen pen(stroke, 1.0f);
        canvas.DrawPath(&pen, &path);
    }
}

void Fill(Graphics& canvas, const RectF& rect, const Color& c) {
    SolidBrush br(c);
    canvas.FillRectangle(&br, rect);
}
void Stroke(Graphics& canvas, const RectF& rect, const Color& c) {
    Pen pen(c, 1.0f);
    canvas.DrawRectangle(&pen, rect.X, rect.Y, rect.Width, rect.Height);
}

void Text(Graphics& canvas, const std::wstring& s, REAL x, REAL y, REAL width, REAL height,
          REAL size, const Color& color, bool bold = false,
          StringAlignment alignment = StringAlignmentNear) {
    Font font(L"Segoe UI", size, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
    StringFormat format;
    format.SetAlignment(alignment);
    format.SetLineAlignment(StringAlignmentCenter);
    format.SetTrimming(StringTrimmingEllipsisCharacter);
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    SolidBrush br(color);
    canvas.DrawString(s.c_str(), -1, &font, RectF(x, y, width, height), &format, &br);
}

void AddHit(const std::wstring& id, const RectF& r) { g.hitboxes.push_back({id, r}); }

void Button(Graphics& canvas, const std::wstring& id, const std::wstring& caption,
            const RectF& r, bool primary = false, bool quiet = false) {
    bool hot = g.hovered == id;
    bool down = g.pressed == id;
    Color surface = quiet ? panel() : panelAlt();
    Color label = titleColor();
    if (primary) {
        surface = accent();
        label = RgbColor(14, 19, 24);
    } else if (hot) {
        surface = RgbColor(39, 34, 55);
    }
    if (hot && primary) surface = RgbColor(190, 169, 255);
    if (down) surface = RgbColor(126, 101, 205);
    Rounded(canvas, r, 8.0f, surface, primary ? Color(0, 0, 0, 0) : border());
    Text(canvas, caption, r.X + 8, r.Y, r.Width - 16, r.Height, 13.0f, label, true, StringAlignmentCenter);
    AddHit(id, r);
}

void Nav(Graphics& canvas, int page, const wchar_t* name, const wchar_t* subtitle, REAL y) {
    const std::wstring id = L"nav:" + std::to_wstring(page);
    const RectF r(20.0f, y, 216.0f, 61.0f);
    bool active = g.page == page;
    if (active || g.hovered == id) {
        Rounded(canvas, r, 10.0f, active ? RgbColor(39, 34, 55) : RgbColor(28, 27, 41));
        if (active) Fill(canvas, RectF(20.0f, y + 16, 3.0f, 28.0f), accent());
    }
    Text(canvas, name, 40.0f, y + 8, 183.0f, 22.0f, 14.0f, active ? titleColor() : muted(), true);
    Text(canvas, subtitle, 40.0f, y + 32, 183.0f, 17.0f, 11.0f, dimmed());
    AddHit(id, r);
}

void Panel(Graphics& canvas, const RectF& r) { Rounded(canvas, r, 12.0f, panel(), border()); }
void Rule(Graphics& canvas, REAL x, REAL y, REAL width) { Fill(canvas, RectF(x, y, width, 1.0f), border()); }

void SectionLabel(Graphics& canvas, const wchar_t* heading, const wchar_t* description) {
    Text(canvas, heading, 299.0f, 35.0f, 655.0f, 37.0f, 27.0f, titleColor(), true);
    Text(canvas, description, 301.0f, 75.0f, 680.0f, 23.0f, 13.0f, muted());
}

std::array<fs::path, 3> ProfilePaths() {
    return {g.appdataDir / L"default.ini", g.appdataDir / L"profile1.ini", g.appdataDir / L"profile2.ini"};
}
std::array<const wchar_t*, 3> ProfileNames() { return {L"Default", L"Profile 1", L"Profile 2"}; }

void Overview(Graphics& canvas) {
    SectionLabel(canvas, L"Overview", L"Everything you need to start CS2 and manage your Silverware profiles.");
    Panel(canvas, RectF(298, 123, 728, 302));
    Rounded(canvas, RectF(326, 153, 66, 5), 2, accent());
    Text(canvas, L"COUNTER-STRIKE 2", 326, 181, 540, 24, 12, accent(), true);
    Text(canvas, L"Ready when you are.", 326, 218, 635, 52, 32, titleColor(), true);
    Text(canvas, L"Launch the game normally through Steam.",
         328, 282, 650, 42, 13, muted());
    Button(canvas, L"connect", L"CONNECT TO CS2", RectF(326, 350, 190, 46), true);
    Button(canvas, L"nav:1", L"MANAGE PROFILES", RectF(528, 350, 190, 46));

    Panel(canvas, RectF(298, 447, 352, 167));
    Text(canvas, L"YOUR PROFILES", 321, 466, 290, 22, 11, accent(), true);
    const auto paths = ProfilePaths();
    int existing = 0;
    for (const auto& profile : paths) {
        std::error_code ec;
        if (fs::is_regular_file(profile, ec)) ++existing;
    }
    Text(canvas, std::to_wstring(existing) + L" / 3", 321, 493, 290, 42, 28, titleColor(), true);
    Text(canvas, L"Local configuration files found", 321, 548, 300, 23, 12, muted());

    Panel(canvas, RectF(669, 447, 357, 167));
    Text(canvas, L"ACCESS", 692, 466, 300, 22, 11, accent(), true);
    Text(canvas, g.authPlan == L"lifetime" ? L"Lifetime account" : L"24-hour pass",
         692, 495, 306, 31, 19, titleColor(), true);
    Text(canvas, L"This device is authenticated", 692, 535, 306, 22, 12, muted());
    Button(canvas, L"nav:2", L"LAUNCHER SETTINGS", RectF(692, 568, 190, 34));
}

void Profiles(Graphics& canvas) {
    SectionLabel(canvas, L"Profiles", L"Open and back up your local Silverware configuration files.");
    Panel(canvas, RectF(298, 123, 728, 398));
    Text(canvas, L"SELECT A PROFILE", 323, 145, 300, 24, 11, accent(), true);
    const auto names = ProfileNames();
    const auto paths = ProfilePaths();
    for (int i = 0; i < 3; ++i) {
        const REAL y = 184.0f + static_cast<REAL>(i) * 78.0f;
        const RectF r(323, y, 674, 65);
        const bool selected = g.selectedProfile == i;
        Rounded(canvas, r, 9.0f, selected ? RgbColor(43, 37, 65) : panelAlt(), selected ? accent() : border());
        Text(canvas, names[i], 341, y + 7, 320, 26, 16, titleColor(), true);
        std::error_code ec;
        const bool exists = fs::is_regular_file(paths[i], ec);
        Text(canvas, exists ? L"Available  |  INI profile" : L"Not created yet", 342, y + 35, 355, 19, 12,
             exists ? subtleGreen() : muted());
        if (selected) Text(canvas, L"SELECTED", 812, y + 17, 159, 30, 10, accent(), true, StringAlignmentFar);
        AddHit(L"profile:" + std::to_wstring(i), r);
    }
    Button(canvas, L"open_profile", L"OPEN SELECTED INI", RectF(323, 438, 210, 43), true);
    Button(canvas, L"folder", L"OPEN PROFILE FOLDER", RectF(544, 438, 204, 43));
    Button(canvas, L"backup", L"BACK UP PROFILES", RectF(761, 438, 236, 43));
    Panel(canvas, RectF(298, 543, 728, 72));
    Text(canvas, L"Stored locally", 320, 553, 660, 22, 14, titleColor(), true);
    Text(canvas, L"Profiles are INI files in %APPDATA%\\Silverware. Opening one does not change game settings.",
         320, 580, 670, 22, 11, muted());
}

void Toggle(Graphics& canvas, const std::wstring& id, const wchar_t* heading,
            const wchar_t* hint, REAL y, bool active) {
    Text(canvas, heading, 332, y, 525, 24, 15, titleColor(), true);
    Text(canvas, hint, 333, y + 29, 525, 22, 11, muted());
    const RectF slider(923, y + 4, 73, 33);
    Rounded(canvas, slider, 17, active ? accent() : RgbColor(56, 55, 68));
    Rounded(canvas, RectF(active ? 964.0f : 928.0f, y + 9, 23, 23), 12,
            active ? RgbColor(24, 20, 38) : RgbColor(215, 212, 226));
    AddHit(id, RectF(331, y - 3, 667, 60));
}

void Preferences(Graphics& canvas) {
    SectionLabel(canvas, L"Settings", L"Control how Silverware opens and remembers your workspace.");
    Panel(canvas, RectF(298, 123, 728, 390));
    Text(canvas, L"STARTUP", 327, 147, 320, 22, 11, accent(), true);
    Toggle(canvas, L"confirm", L"Confirm before launching CS2",
           L"Show a confirmation before sending the normal Steam launch request.", 190, g.confirmLaunch);
    Rule(canvas, 329, 276, 665);
    Text(canvas, L"WORKSPACE", 327, 298, 330, 22, 11, accent(), true);
    Toggle(canvas, L"remember", L"Remember the last page",
           L"Reopen Silverware on the page you last used.", 340, g.rememberPage);
    Text(canvas, L"Theme: black graphite with violet accents", 329, 474, 667, 23, 12, muted());
    Panel(canvas, RectF(298, 532, 728, 81));
    Text(canvas, L"Preferences are saved automatically", 323, 550, 654, 24, 14, titleColor(), true);
    Text(canvas, L"Settings file: %APPDATA%\\Silverware\\launcher_cpp.ini", 323, 579, 654, 20, 11, dimmed());
}

void About(Graphics& canvas) {
    SectionLabel(canvas, L"About Silverware", L"A lightweight Windows companion for Counter-Strike 2.");
    Panel(canvas, RectF(298, 123, 728, 360));
    Text(canvas, L"SILVERWARE", 327, 153, 622, 48, 36, titleColor(), true);
    Text(canvas, L"NATIVE WINDOWS LAUNCHER", 329, 214, 600, 27, 12, accent(), true);
    Rule(canvas, 330, 264, 655);
    Text(canvas, L"Launches Counter-Strike 2 through Steam's standard game protocol.", 329, 286, 649, 31, 14, muted());
    Text(canvas, L"Includes local profile browsing, backup and launcher preferences.", 329, 330, 649, 31, 14, muted());
    Text(canvas, L"Made by Evan and Tested by Zloux", 329, 395, 649, 32, 17, titleColor(), true);
    Button(canvas, L"folder", L"OPEN SILVERWARE FOLDER", RectF(329, 440, 238, 36));
}

void WorkspaceRail(Graphics& canvas) {
    Panel(canvas, RectF(1046, 123, 266, 480));
    Text(canvas, L"QUICK ACCESS", 1067, 145, 220, 22, 11, accent(), true);
    Rule(canvas, 1067, 178, 222);
    Text(canvas, L"Counter-Strike 2", 1067, 197, 220, 28, 17, titleColor(), true);
    Text(canvas, L"Normal Steam launch", 1067, 231, 222, 22, 12, muted());
    Button(canvas, L"connect", L"CONNECT TO CS2", RectF(1067, 273, 222, 42), true);
    Rule(canvas, 1067, 342, 222);
    Text(canvas, L"PROFILES", 1067, 362, 222, 20, 11, accent(), true);
    Button(canvas, L"nav:1", L"Manage profiles", RectF(1067, 392, 222, 38));
    Button(canvas, L"backup", L"Back up profiles", RectF(1067, 440, 222, 38));
    Text(canvas, L"Made by Evan  ·  Tested by Zloux", 1067, 558, 222, 34, 10, dimmed());
}

void DrawLoginUI(Graphics& canvas) {
    g.hitboxes.clear();
    Fill(canvas, RectF(0, 0, static_cast<REAL>(kWidth), static_cast<REAL>(kHeight)), bg());
    Text(canvas, L"SILVERWARE", 420, 145, 520, 60, 34, titleColor(), true, StringAlignmentCenter);

    // Two separate screens: 24 HOUR (free key) and LIFETIME (account login).
    Button(canvas, L"auth_tab:0", L"24 HOUR", RectF(420, 240, 255, 44), g.authMode == 0);
    Button(canvas, L"auth_tab:1", L"LIFETIME", RectF(685, 240, 255, 44), g.authMode == 1);
    Rounded(canvas, RectF(420, 295, 520, 420), 16, panel(), border());

    const std::wstring status = g.authBusy
        ? (g.authMode == 0 ? L"Checking key with Silverware servers..." : L"Signing in...")
        : g.authMessage;
    if (g.authMode == 0) {
        Text(canvas, L"24-hour access", 465, 320, 430, 44, 29, titleColor(), true, StringAlignmentCenter);
        Text(canvas, L"Enter the free key from the Silverware website", 465, 368, 430, 27, 14, muted(), false, StringAlignmentCenter);
        Text(canvas, L"ACCESS KEY", 480, 408, 400, 22, 11, accent(), true);
        Text(canvas, status, 465, 556, 430, 42, 12, g.authBusy ? accent() : muted(), false, StringAlignmentCenter);
        Button(canvas, L"link_free", L"GET A FREE 24-HOUR KEY", RectF(560, 612, 240, 34), false, true);
        Text(canvas, L"Keys are validated securely over HTTPS", 465, 685, 430, 22, 11, dimmed(), false, StringAlignmentCenter);
    } else {
        Text(canvas, L"Lifetime login", 465, 320, 430, 44, 29, titleColor(), true, StringAlignmentCenter);
        Text(canvas, L"Sign in with your Silverware username", 465, 368, 430, 27, 14, muted(), false, StringAlignmentCenter);
        Text(canvas, L"USERNAME", 480, 400, 400, 22, 11, accent(), true);
        Text(canvas, L"PASSWORD", 480, 468, 400, 22, 11, accent(), true);
        Text(canvas, status, 465, 600, 430, 42, 12, g.authBusy ? accent() : muted(), false, StringAlignmentCenter);
        Button(canvas, L"link_account", L"CREATE ACCOUNT / BUY LIFETIME", RectF(540, 648, 280, 34), false, true);
        Text(canvas, L"Your password is sent over HTTPS only and is never saved", 465, 688, 430, 22, 11, dimmed(), false, StringAlignmentCenter);
    }
}

void DrawUI(Graphics& canvas) {
    g.hitboxes.clear();
    Fill(canvas, RectF(0, 0, static_cast<REAL>(kWidth), static_cast<REAL>(kHeight)), bg());
    Fill(canvas, RectF(0, 0, static_cast<REAL>(kSidebarWidth), static_cast<REAL>(kHeight)), sidebar());
    Fill(canvas, RectF(static_cast<REAL>(kSidebarWidth - 1), 0, 1, static_cast<REAL>(kHeight)), border());
    Fill(canvas, RectF(20, 20, 218, 1), border());
    Text(canvas, L"SILVERWARE", 32, 53, 205, 50, 24, titleColor(), true, StringAlignmentCenter);
    Text(canvas, L"CS2 LAUNCHER", 38, 111, 192, 18, 10, accent(), true, StringAlignmentCenter);
    Fill(canvas, RectF(20, 149, 216, 1), border());
    Nav(canvas, 0, L"Overview", L"Launch Counter-Strike 2", 181);
    Nav(canvas, 1, L"Profiles", L"Local configs and backups", 250);
    Nav(canvas, 2, L"Settings", L"Launcher preferences", 319);
    Nav(canvas, 3, L"About", L"Version and credits", 388);
    Fill(canvas, RectF(20, 717, 216, 1), border());
    Text(canvas, L"SILVERWARE", 35, 730, 193, 22, 10, accent(), true);
    Text(canvas, L"Made by Evan  ·  Tested by Zloux", 35, 756, 208, 23, 9, muted());

    switch (g.page) {
        case 0: Overview(canvas); break;
        case 1: Profiles(canvas); break;
        case 2: Preferences(canvas); break;
        case 3: About(canvas); break;
        default: Overview(canvas); break;
    }
    if (g.page != 3) WorkspaceRail(canvas);
    Fill(canvas, RectF(280, 748, 1032, 1), border());
    Text(canvas, g.status, 299, 760, 1013, 23, 11, muted());
}

bool OpenWithShell(const std::wstring& target) {
    HINSTANCE value = ShellExecuteW(g.hwnd, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(value) > 32;
}

void SavePreferences() {
    if (g.prefsFile.empty()) return;
    WritePrivateProfileStringW(L"Launcher", L"ConfirmLaunch", g.confirmLaunch ? L"1" : L"0", g.prefsFile.c_str());
    WritePrivateProfileStringW(L"Launcher", L"RememberPage", g.rememberPage ? L"1" : L"0", g.prefsFile.c_str());
    WritePrivateProfileStringW(L"Launcher", L"Page", std::to_wstring(g.page).c_str(), g.prefsFile.c_str());
    WritePrivateProfileStringW(L"Launcher", L"AuthMode", std::to_wstring(g.authMode).c_str(), g.prefsFile.c_str());
    if (g.authEmail) { // remember the email only; the password is never stored
        wchar_t email[260] = {};
        GetWindowTextW(g.authEmail, email, 260);
        WritePrivateProfileStringW(L"Launcher", L"LifetimeUsername", email, g.prefsFile.c_str());
    }
}

void LoadPreferences() {
    g.confirmLaunch = GetPrivateProfileIntW(L"Launcher", L"ConfirmLaunch", 0, g.prefsFile.c_str()) != 0;
    g.rememberPage = GetPrivateProfileIntW(L"Launcher", L"RememberPage", 1, g.prefsFile.c_str()) != 0;
    int page = static_cast<int>(GetPrivateProfileIntW(L"Launcher", L"Page", 0, g.prefsFile.c_str()));
    g.page = g.rememberPage ? std::clamp(page, 0, 3) : 0;
    g.authMode = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Launcher", L"AuthMode", 0, g.prefsFile.c_str())), 0, 1);
}

void InitPaths() {
    wchar_t base[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA | CSIDL_FLAG_CREATE, nullptr, SHGFP_TYPE_CURRENT, base))) {
        g.appdataDir = fs::path(base) / L"Silverware";
    } else {
        g.appdataDir = fs::current_path() / L"Silverware";
    }
    std::error_code ec;
    fs::create_directories(g.appdataDir, ec);
    g.prefsFile = g.appdataDir / L"launcher_cpp.ini";
}

void BackupProfiles() {
    const auto paths = ProfilePaths();
    std::vector<fs::path> found;
    for (const auto& p : paths) {
        std::error_code ec;
        if (fs::is_regular_file(p, ec)) found.push_back(p);
    }
    if (found.empty()) { g.status = L"No existing profiles to back up."; return; }
    std::time_t now = std::time(nullptr);
    std::tm calendar = {};
    localtime_s(&calendar, &now);
    wchar_t stamp[40] = {};
    std::wcsftime(stamp, sizeof(stamp) / sizeof(*stamp), L"%Y-%m-%d_%H-%M-%S", &calendar);
    const fs::path dest = g.appdataDir / L"backups" / stamp;
    std::error_code ec;
    fs::create_directories(dest, ec);
    if (ec) { g.status = L"Could not create backup folder."; return; }
    int copied = 0;
    for (const auto& p : found) {
        ec.clear();
        if (fs::copy_file(p, dest / p.filename(), fs::copy_options::none, ec)) ++copied;
    }
    g.status = std::to_wstring(copied) + L" profile(s) backed up to AppData\\Silverware\\backups.";
}

void Refresh();
std::string JsonEscape(const std::wstring& w);

std::string JsonStringField(const std::string& object, const std::string& key) {
    const std::string token = "\"" + key + "\"";
    size_t pos = object.find(token);
    if (pos == std::string::npos) return {};
    pos = object.find(':', pos + token.size());
    if (pos == std::string::npos) return {};
    pos = object.find_first_not_of(" \t\r\n", pos + 1);
    if (pos == std::string::npos || object[pos] != '"') return {};
    std::string out;
    for (++pos; pos < object.size(); ++pos) {
        char c = object[pos];
        if (c == '"') return out;
        if (c == '\\') {
            if (++pos >= object.size()) return {};
            char escaped = object[pos];
            switch (escaped) {
                case '"': case '\\': case '/': out += escaped; break;
                default: return {}; // URLs and digest should need no other escapes.
            }
        } else out += c;
    }
    return {};
}

std::string Utf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), out.data(), n, nullptr, nullptr);
    return out;
}

// UTF-8 encodes and JSON-escapes user text so quotes, backslashes and non-ASCII
// characters in passwords can't break (or inject into) the request body.
std::string JsonEscape(const std::wstring& w) {
    std::string in = Utf8(w), out;
    out.reserve(in.size() + 8);
    for (const unsigned char c : in) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) { char buf[8]; std::snprintf(buf, sizeof(buf), "\\u%04x", c); out += buf; }
            else out += static_cast<char>(c);
        }
    }
    if (!in.empty()) SecureZeroMemory(in.data(), in.size());
    return out;
}

// Stable per-PC id (Windows MachineGuid). The server only stores a hash of it.
std::wstring DeviceId() {
    HKEY key = nullptr;
    std::wstring id;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", 0,
                      KEY_READ | KEY_WOW64_64KEY, &key) == ERROR_SUCCESS) {
        wchar_t buffer[128] = {};
        DWORD size = sizeof(buffer) - sizeof(wchar_t), type = 0;
        if (RegQueryValueExW(key, L"MachineGuid", nullptr, &type, reinterpret_cast<LPBYTE>(buffer), &size) == ERROR_SUCCESS &&
            type == REG_SZ) id = buffer;
        RegCloseKey(key);
    }
    return id.size() >= 8 ? L"sw-" + id : L"";
}

DWORD WINAPI ValidateKeyThread(LPVOID parameter) {
    std::unique_ptr<AuthJob> job(static_cast<AuthJob*>(parameter));
    auto result = std::make_unique<AuthResult>();
    const bool lifetime = job->mode == 1;
    HINTERNET session = WinHttpOpen(L"Silverware-Launcher/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) result->message = L"Could not initialise secure networking.";
    HINTERNET connection = session ? WinHttpConnect(session, kAuthHost, INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr;
    if (session && !connection) result->message = L"Could not connect to the authentication server.";
    // LIFETIME = account login. 24 HOUR = key check that only accepts 24-hour keys.
    HINTERNET request = connection ? WinHttpOpenRequest(connection, L"POST",
        lifetime ? L"/api/login" : L"/api/validate", nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    if (connection && !request) result->message = L"Could not create the secure request.";
    if (request) {
        DWORD timeout = 12000;
        WinHttpSetTimeouts(request, timeout, timeout, timeout, timeout);
        std::string body = lifetime
            ? "{\"username\":\"" + JsonEscape(job->email) + "\",\"password\":\"" + JsonEscape(job->password) +
              "\",\"client\":\"launcher\",\"hwid\":\"" + JsonEscape(job->hwid) + "\"}"
            : "{\"key\":\"" + JsonEscape(job->key) + "\",\"expect\":\"free24\",\"hwid\":\"" + JsonEscape(job->hwid) + "\"}";
        const wchar_t* headers = L"Content-Type: application/json\r\n";
        BOOL sent = WinHttpSendRequest(request, headers, static_cast<DWORD>(-1L),
            const_cast<char*>(body.c_str()), static_cast<DWORD>(body.size()),
            static_cast<DWORD>(body.size()), 0);
        if (!body.empty()) SecureZeroMemory(body.data(), body.size());
        if (sent && WinHttpReceiveResponse(request, nullptr)) {
            DWORD status = 0, size = sizeof(status);
            WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
            std::string responseBody;
            char buffer[1024]; DWORD got = 0;
            while (WinHttpReadData(request, buffer, sizeof(buffer), &got) && got)
                responseBody.append(buffer, got);
            const auto has = [&](const char* needle) { return responseBody.find(needle) != std::string::npos; };
            const bool valid = status == 200 && has("\"valid\":true");
            const bool planOk = has(lifetime ? "\"plan\":\"lifetime\"" : "\"plan\":\"free24\"");
            const std::string token = JsonStringField(responseBody, "deviceToken");
            const bool tokenOk = token.size() == 64 &&
                token.find_first_not_of("0123456789abcdef") == std::string::npos;
            if (valid && planOk && tokenOk) {
                result->valid = true;
                result->plan = lifetime ? L"lifetime" : L"free24";
                result->deviceToken.assign(token.begin(), token.end());
                result->deviceHwid = job->hwid;
                result->message = L"Access granted. Your Silverware launcher is ready.";
            } else if (valid && planOk && !tokenOk) {
                result->message = L"Sign-in succeeded but the server did not issue a device session token. Check the Worker deployment.";
            } else if (status == 429 || has("rate_limited")) {
                result->message = L"Too many attempts. Wait a few minutes and try again.";
            } else if (has("hwid_mismatch")) {
                result->message = L"This licence is already activated on another PC. Ask support to reset it.";
            } else if (has("wrong_plan")) {
                result->message = L"That is not a 24-hour key. Lifetime access uses the LIFETIME screen.";
            } else if (has("no_license")) {
                result->message = L"Signed in, but this account has no active lifetime licence.";
            } else if (lifetime && (status == 401 || has("bad_credentials"))) {
                result->message = L"Incorrect username or password.";
            } else if (!lifetime && status == 200) {
                result->message = L"That key is invalid, expired or revoked.";
            } else {
                result->message = L"Authentication failed. Please try again.";
            }
        } else result->message = L"Could not reach the authentication server. Check your connection.";
    }
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    if (session) WinHttpCloseHandle(session);
    if (!job->password.empty()) SecureZeroMemory(job->password.data(), job->password.size() * sizeof(wchar_t));
    PostMessageW(job->hwnd, kAuthFinished, 0, reinterpret_cast<LPARAM>(result.release()));
    return 0;
}

std::wstring ControlText(HWND control) {
    if (!control) return L"";
    const int length = GetWindowTextLengthW(control);
    if (length < 1) return L"";
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    GetWindowTextW(control, text.data(), length + 1);
    text.resize(static_cast<size_t>(length));
    return text;
}

void StartKeyValidation() {
    if (g.authBusy || g.authenticated || !g.authButton) return;
    auto job = std::make_unique<AuthJob>();
    job->hwnd = g.hwnd;
    job->mode = g.authMode;
    job->hwid = DeviceId();
    if (job->hwid.empty()) { g.authMessage = L"Could not read this PC's device ID."; Refresh(); return; }
    if (g.authMode == 0) {
        std::wstring key = ControlText(g.authKey);
        if (key.empty() || key.size() > 100) { g.authMessage = L"Enter your 24-hour key."; Refresh(); return; }
        for (wchar_t ch : key) {
            if (!((ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z') ||
                  (ch >= L'0' && ch <= L'9') || ch == L'-')) {
                g.authMessage = L"The key contains unsupported characters."; Refresh(); return;
            }
        }
        job->key = std::move(key);
    } else {
        std::wstring email = ControlText(g.authEmail);
        while (!email.empty() && iswspace(email.front())) email.erase(email.begin());
        while (!email.empty() && iswspace(email.back())) email.pop_back();
        std::wstring password = ControlText(g.authPassword);
        if (email.size() < 3 || email.size() > 254) {
            g.authMessage = L"Enter your Silverware username."; Refresh(); return;
        }
        if (password.empty() || password.size() > 200) { g.authMessage = L"Enter your password."; Refresh(); return; }
        job->email = std::move(email);
        job->password = std::move(password);
    }
    HANDLE thread = CreateThread(nullptr, 0, ValidateKeyThread, job.get(), 0, nullptr);
    if (!thread) { g.authMessage = L"Could not start the login request."; Refresh(); return; }
    job.release(); CloseHandle(thread);
    g.authBusy = true;
    g.authMessage = L"";
    EnableWindow(g.authButton, FALSE);
    Refresh();
}

// Shows only the controls that belong to the active authentication screen.
void SetAuthenticatedVisibility() {
    const bool login = !g.authenticated;
    const bool keyScreen = login && g.authMode == 0;
    const bool accountScreen = login && g.authMode == 1;
    if (g.authKey) ShowWindow(g.authKey, keyScreen ? SW_SHOW : SW_HIDE);
    if (g.authEmail) ShowWindow(g.authEmail, accountScreen ? SW_SHOW : SW_HIDE);
    if (g.authPassword) ShowWindow(g.authPassword, accountScreen ? SW_SHOW : SW_HIDE);
    if (g.authButton) {
        MoveWindow(g.authButton, 480, g.authMode == 0 ? 500 : 550, 400, 46, TRUE);
        SetWindowTextW(g.authButton, g.authMode == 0 ? L"ACTIVATE" : L"SIGN IN");
        ShowWindow(g.authButton, login ? SW_SHOW : SW_HIDE);
    }
}

void SetAuthMode(int mode) {
    if (g.authBusy || g.authenticated) return;
    g.authMode = std::clamp(mode, 0, 1);
    g.authMessage = g.authMode == 0 ? L"Enter your 24-hour key to continue."
                                    : L"Sign in to use your lifetime licence.";
    SetAuthenticatedVisibility();
    HWND focus = g.authMode == 0 ? g.authKey : (ControlText(g.authEmail).empty() ? g.authEmail : g.authPassword);
    if (focus) SetFocus(focus);
    SavePreferences();
    Refresh();
}

// Enter submits; Tab moves between email and password.
LRESULT CALLBACK AuthEditProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR, DWORD_PTR) {
    if (message == WM_CHAR && wparam == VK_RETURN) { StartKeyValidation(); return 0; }
    if (message == WM_CHAR && wparam == VK_TAB) return 0;
    if (message == WM_KEYDOWN && wparam == VK_TAB) {
        if (hwnd == g.authEmail && g.authPassword) SetFocus(g.authPassword);
        else if (hwnd == g.authPassword && g.authEmail) SetFocus(g.authEmail);
        return 0;
    }
    return DefSubclassProc(hwnd, message, wparam, lparam);
}

void CreateAuthControls() {
    g.controlFont = CreateFontW(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    g.inputBrush = CreateSolidBrush(RGB(27, 28, 41));
    const auto makeAuthEdit = [&](int id, DWORD style, int x, int y, int w, int h) -> HWND {
        HWND edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | ES_AUTOHSCROLL | style, x, y, w, h, g.hwnd,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g.instance, nullptr);
        if (edit) {
            SendMessageW(edit, WM_SETFONT, reinterpret_cast<WPARAM>(g.controlFont), TRUE);
            SetWindowSubclass(edit, AuthEditProc, static_cast<UINT_PTR>(id), 0);
        }
        return edit;
    };
    g.authKey = makeAuthEdit(kIdAuthKey, 0, 480, 435, 400, 40);
    g.authEmail = makeAuthEdit(kIdAuthEmail, 0, 480, 424, 400, 36);
    g.authPassword = makeAuthEdit(kIdAuthPassword, ES_PASSWORD, 480, 492, 400, 36);
    g.authButton = CreateWindowExW(0, L"BUTTON", L"ACTIVATE", WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON,
        480, 500, 400, 46, g.hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdAuthButton)), g.instance, nullptr);
    if (g.authKey) {
        SendMessageW(g.authKey, EM_SETCUEBANNER, TRUE,
            reinterpret_cast<LPARAM>(L"SILVERWARE-XXXXXX-XXXXXX-XXXXXX-XXXXXX"));
        SendMessageW(g.authKey, EM_LIMITTEXT, 100, 0);
    }
    if (g.authEmail) {
        SendMessageW(g.authEmail, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Your username"));
        SendMessageW(g.authEmail, EM_LIMITTEXT, 254, 0);
        wchar_t saved[260] = {};
        GetPrivateProfileStringW(L"Launcher", L"LifetimeUsername", L"", saved, 260, g.prefsFile.c_str());
        SetWindowTextW(g.authEmail, saved);
    }
    if (g.authPassword) {
        SendMessageW(g.authPassword, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Password"));
        SendMessageW(g.authPassword, EM_LIMITTEXT, 200, 0);
    }
    if (g.authButton)
        SendMessageW(g.authButton, WM_SETFONT, reinterpret_cast<WPARAM>(g.controlFont), TRUE);
    g.authMessage = g.authMode == 0 ? L"Enter your 24-hour key to continue."
                                    : L"Sign in to use your lifetime licence.";
    SetAuthenticatedVisibility();
}

void Activate(const std::wstring& id) {
    if (id.rfind(L"auth_tab:", 0) == 0) { SetAuthMode(id.back() == L'1' ? 1 : 0); return; }
    if (id == L"link_free") { OpenWithShell(std::wstring(kSiteUrl) + L"/sponsor.html"); return; }
    if (id == L"link_account") { OpenWithShell(std::wstring(kSiteUrl) + L"/login.html?mode=register"); return; }
    if (!g.authenticated) return;

    if (id.rfind(L"nav:", 0) == 0) {
        try { g.page = std::clamp(std::stoi(id.substr(4)), 0, 3); }
        catch (...) { g.page = 0; }
        SavePreferences();
    } else if (id.rfind(L"profile:", 0) == 0) {
        try { g.selectedProfile = std::clamp(std::stoi(id.substr(8)), 0, 2); }
        catch (...) { g.selectedProfile = 0; }
        g.status = std::wstring(ProfileNames()[g.selectedProfile]) + L" selected.";
    } else if (id == L"connect") {
        if (g.confirmLaunch && MessageBoxW(g.hwnd,
            L"Launch Counter-Strike 2 through Steam?", kTitle, MB_ICONQUESTION | MB_YESNO) != IDYES)
            return;
        const bool ok = OpenWithShell(L"steam://rungameid/730");
        g.status = ok ? L"Connected: CS2 launch request sent through Steam." : L"Could not open Steam. Is Steam installed?";
    } else if (id == L"folder") {
        g.status = OpenWithShell(g.appdataDir.wstring()) ?
            L"Opened Silverware config folder." : L"Could not open config folder.";
    } else if (id == L"open_profile") {
        const fs::path profile = ProfilePaths()[g.selectedProfile];
        std::error_code ec;
        if (!fs::is_regular_file(profile, ec))
            g.status = L"Selected INI does not exist yet.";
        else
            g.status = OpenWithShell(profile.wstring()) ? L"Opening selected profile." :
                                                         L"Unable to open selected profile.";
    } else if (id == L"backup") {
        BackupProfiles();
    } else if (id == L"confirm") {
        g.confirmLaunch = !g.confirmLaunch;
        g.status = L"Launch confirmation preference saved.";
        SavePreferences();
    } else if (id == L"remember") {
        g.rememberPage = !g.rememberPage;
        g.status = L"Remember-page preference saved.";
        SavePreferences();
    }
}

std::wstring HitAt(int x, int y) {
    for (auto it = g.hitboxes.rbegin(); it != g.hitboxes.rend(); ++it) {
        const RectF& r = it->bounds;
        if (x >= r.X && x < r.GetRight() && y >= r.Y && y < r.GetBottom()) return it->id;
    }
    return L"";
}
void Refresh() { if (g.hwnd) InvalidateRect(g.hwnd, nullptr, FALSE); }

LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_CREATE:
        g.hwnd = hwnd;
        InitPaths();
        LoadPreferences();
        CreateAuthControls();
        return 0;
    case WM_COMMAND:
        if (LOWORD(wparam) == kIdAuthButton && HIWORD(wparam) == BN_CLICKED) {
            StartKeyValidation();
            return 0;
        }
        if ((LOWORD(wparam) == kIdAuthKey || LOWORD(wparam) == kIdAuthEmail || LOWORD(wparam) == kIdAuthPassword) &&
            HIWORD(wparam) == EN_UPDATE) {
            if (!g.authBusy) g.authMessage = g.authMode == 0 ? L"Press ACTIVATE to validate your key."
                                                             : L"Press SIGN IN to log in.";
            Refresh();
            return 0;
        }
        break;
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: {
        const HWND control = reinterpret_cast<HWND>(lparam);
        if (control == g.authKey || control == g.authEmail || control == g.authPassword) {
            HDC dc = reinterpret_cast<HDC>(wparam);
            SetTextColor(dc, RGB(228, 233, 240));
            SetBkColor(dc, RGB(25, 30, 37));
            return reinterpret_cast<LRESULT>(g.inputBrush);
        }
        break;
    }
    case kAuthFinished: {
        std::unique_ptr<AuthResult> result(reinterpret_cast<AuthResult*>(lparam));
        g.authBusy = false;
        g.authenticated = result->valid;
        g.authPlan = result->plan;
        g.deviceToken = result->deviceToken;
        g.deviceHwid = result->deviceHwid;
        if (g.authenticated && g.authPassword) SetWindowTextW(g.authPassword, L""); // never keep the password around
        g.authMessage = result->message; // set after clearing: clearing the box fires EN_UPDATE
        if (g.authButton) EnableWindow(g.authButton, TRUE);
        if (g.authenticated) {
            g.status = g.authPlan == L"lifetime" ? L"Signed in  |  Lifetime access" : L"Signed in  |  24-hour access";
            SetAuthenticatedVisibility();
            SetFocus(g.hwnd);
        }
        Refresh();
        return 0;
    }
    case WM_ERASEBKGND: return 1; // double buffered WM_PAINT
    case WM_MOUSEMOVE: {
        const std::wstring now = HitAt(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
        if (now != g.hovered) { g.hovered = now; Refresh(); }
        return 0;
    }
    case WM_LBUTTONDOWN:
        g.pressed = HitAt(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
        SetCapture(hwnd);
        Refresh();
        return 0;
    case WM_LBUTTONUP: {
        const std::wstring released = HitAt(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
        const std::wstring clicked = (released == g.pressed) ? released : L"";
        g.pressed.clear();
        if (GetCapture() == hwnd) ReleaseCapture();
        if (!clicked.empty()) Activate(clicked);
        Refresh();
        return 0;
    }
    case WM_KEYDOWN:
        if (!g.authenticated) { if (wparam == VK_RETURN) StartKeyValidation(); return 0; }
        if (wparam == VK_ESCAPE && g.page != 0) { g.page = 0; SavePreferences(); Refresh(); }
        else if (wparam == VK_F5) { Refresh(); }
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC screen = BeginPaint(hwnd, &ps);
        if (!screen) return 0;
        RECT r;
        GetClientRect(hwnd, &r);
        const int w = r.right - r.left, h = r.bottom - r.top;
        HDC mem = CreateCompatibleDC(screen);
        HBITMAP surface = mem ? CreateCompatibleBitmap(screen, w, h) : nullptr;
        if (mem && surface) {
            HGDIOBJ old = SelectObject(mem, surface);
            {
                Graphics canvas(mem);
                canvas.SetSmoothingMode(SmoothingModeAntiAlias);
                canvas.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
                if (g.authenticated) DrawUI(canvas); else DrawLoginUI(canvas);
                canvas.Flush(FlushIntentionSync);
            }
            BitBlt(screen, 0, 0, w, h, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
        } else {
            Graphics canvas(screen);
            canvas.SetSmoothingMode(SmoothingModeAntiAlias);
            canvas.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
            if (g.authenticated) DrawUI(canvas); else DrawLoginUI(canvas);
        }
        if (surface) DeleteObject(surface);
        if (mem) DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DESTROY:
        SavePreferences();
        if (g.authKey) { DestroyWindow(g.authKey); g.authKey = nullptr; }
        if (g.authButton) { DestroyWindow(g.authButton); g.authButton = nullptr; }
        if (g.authEmail) { DestroyWindow(g.authEmail); g.authEmail = nullptr; }
        if (g.authPassword) { DestroyWindow(g.authPassword); g.authPassword = nullptr; }
        if (g.controlFont) { DeleteObject(g.controlFont); g.controlFont = nullptr; }
        if (g.inputBrush) { DeleteObject(g.inputBrush); g.inputBrush = nullptr; }
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    SetProcessDPIAware();
    ULONG_PTR gdiplusToken = 0;
    GdiplusStartupInput gdiplusStartup;
    if (GdiplusStartup(&gdiplusToken, &gdiplusStartup, nullptr) != Ok) {
        MessageBoxW(nullptr, L"Could not initialise Windows graphics.", kTitle, MB_ICONERROR);
        return 1;
    }
    g.instance = instance;
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc)) { GdiplusShutdown(gdiplusToken); return 1; }
    RECT rect = {0, 0, kWidth, kHeight};
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    AdjustWindowRectEx(&rect, style, FALSE, 0);
    HWND hwnd = CreateWindowExW(0, kWindowClass, kTitle, style,
        CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
        nullptr, nullptr, instance, nullptr);
    if (!hwnd) { GdiplusShutdown(gdiplusToken); return 1; }
    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);
    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    GdiplusShutdown(gdiplusToken);
    return static_cast<int>(msg.wParam);
}
