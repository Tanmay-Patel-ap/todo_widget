#include "Storage.h"
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <shlobj.h>
#include <windows.h>

// === Helper: time_point <-> epoch seconds ===
static long long ToEpoch(std::chrono::system_clock::time_point tp) {
    return std::chrono::duration_cast<std::chrono::seconds>(
        tp.time_since_epoch()).count();
}

static std::chrono::system_clock::time_point FromEpoch(long long secs) {
    return std::chrono::system_clock::time_point(
        std::chrono::seconds(secs));
}

// === Minimal JSON writer ===
static std::wstring Escape(const std::wstring& s) {
    std::wstring r;
    r.reserve(s.size() + 4);
    for (wchar_t c : s) {
        switch (c) {
            case L'"':  r += L"\\\""; break;
            case L'\\': r += L"\\\\"; break;
            case L'\n': r += L"\\n";  break;
            case L'\r': r += L"\\r";  break;
            case L'\t': r += L"\\t";  break;
            default:    r += c;       break;
        }
    }
    return r;
}

static std::wstring Serialize(const AppData& d) {
    std::wostringstream os;
    os << L"{\"tasks\":[";
    for (size_t i = 0; i < d.tasks.size(); ++i) {
        if (i) os << L",";
        const auto& t = d.tasks[i];
        os << L"{\"text\":\"" << Escape(t.text)
           << L"\",\"done\":" << (t.done ? L"true" : L"false")
           << L",\"sort\":" << t.sort_order
           << L",\"created\":" << ToEpoch(t.created_at)
           << L",\"completed\":" << ToEpoch(t.completed_at)
           << L"}";
    }
    os << L"],\"settings\":{"
       << L"\"idle_opacity\":" << d.settings.idle_opacity
       << L",\"auto_purge_days\":" << d.settings.auto_purge_days
       << L",\"auto_start\":" << (d.settings.auto_start ? L"true" : L"false")
       << L",\"show_completed\":" << (d.settings.show_completed ? L"true" : L"false")
       << L",\"window_x\":" << d.settings.window_x
       << L",\"window_y\":" << d.settings.window_y
       << L",\"expanded\":" << (d.settings.expanded ? L"true" : L"false")
       << L",\"font_size\":" << d.settings.font_size
       << L"}}";
    return os.str();
}

// === Minimal JSON reader ===
static void SkipWS(const std::wstring& s, size_t& p) {
    while (p < s.size() && (s[p] == L' ' || s[p] == L'\t' || s[p] == L'\n' || s[p] == L'\r'))
        ++p;
}

static wchar_t Peek(const std::wstring& s, size_t& p) {
    SkipWS(s, p);
    return p < s.size() ? s[p] : L'\0';
}

static wchar_t Next(const std::wstring& s, size_t& p) {
    SkipWS(s, p);
    return p < s.size() ? s[p++] : L'\0';
}

static bool Expect(const std::wstring& s, size_t& p, wchar_t c) {
    SkipWS(s, p);
    if (p < s.size() && s[p] == c) { ++p; return true; }
    return false;
}

static std::wstring ReadString(const std::wstring& s, size_t& p) {
    if (Next(s, p) != L'"') return {};
    std::wstring r;
    while (p < s.size()) {
        wchar_t c = s[p++];
        if (c == L'"') break;
        if (c == L'\\' && p < s.size()) {
            wchar_t e = s[p++];
            switch (e) {
                case L'"':  r += L'"';  break;
                case L'\\': r += L'\\'; break;
                case L'n':  r += L'\n'; break;
                case L'r':  r += L'\r'; break;
                case L't':  r += L'\t'; break;
                case L'u': {
                    if (p + 4 <= s.size()) {
                        r += (wchar_t)wcstol(s.substr(p, 4).c_str(), nullptr, 16);
                        p += 4;
                    }
                    break;
                }
                default: r += e; break;
            }
        } else {
            r += c;
        }
    }
    return r;
}

static long long ReadInt(const std::wstring& s, size_t& p) {
    SkipWS(s, p);
    size_t start = p;
    if (p < s.size() && s[p] == L'-') ++p;
    while (p < s.size() && s[p] >= L'0' && s[p] <= L'9') ++p;
    return start < p ? std::wcstoll(s.substr(start, p - start).c_str(), nullptr, 10) : 0;
}

static bool ReadBool(const std::wstring& s, size_t& p) {
    SkipWS(s, p);
    if (s.substr(p, 4) == L"true")  { p += 4; return true;  }
    if (s.substr(p, 5) == L"false") { p += 5; return false; }
    return false;
}

static void SkipValue(const std::wstring& s, size_t& p) {
    switch (Peek(s, p)) {
        case L'"':  ReadString(s, p); return;
        case L'{':
            Expect(s, p, L'{');
            while (Peek(s, p) != L'}') {
                if (Peek(s, p) == L'"') ReadString(s, p);
                Expect(s, p, L':');
                SkipValue(s, p);
                Expect(s, p, L',');
            }
            Expect(s, p, L'}');
            return;
        case L'[':
            Expect(s, p, L'[');
            while (Peek(s, p) != L']') {
                SkipValue(s, p);
                Expect(s, p, L',');
            }
            Expect(s, p, L']');
            return;
        case L't': case L'f': ReadBool(s, p); return;
        case L'n': p += 4; return;
        default:   ReadInt(s, p); return;
    }
}

// === Deserialize ===
static AppData Deserialize(const std::wstring& json) {
    AppData data;
    size_t p = 0;

    if (Next(json, p) != L'{') return data;

    while (Peek(json, p) != L'\0') {
        if (Peek(json, p) == L'}') break;

        std::wstring key = ReadString(json, p);
        Expect(json, p, L':');

        if (key == L"tasks") {
            Expect(json, p, L'[');
            while (Peek(json, p) != L']') {
                if (Peek(json, p) == L'{') {
                    Expect(json, p, L'{');
                    Task t;
                    while (Peek(json, p) != L'}') {
                        std::wstring k = ReadString(json, p);
                        Expect(json, p, L':');
                        if (k == L"text")         t.text = ReadString(json, p);
                        else if (k == L"done")    t.done = ReadBool(json, p);
                        else if (k == L"sort")    t.sort_order = (int)ReadInt(json, p);
                        else if (k == L"created") t.created_at = FromEpoch(ReadInt(json, p));
                        else if (k == L"completed") t.completed_at = FromEpoch(ReadInt(json, p));
                        else SkipValue(json, p);
                        Expect(json, p, L',');
                    }
                    Expect(json, p, L'}');
                    data.tasks.push_back(std::move(t));
                }
                Expect(json, p, L',');
            }
            Expect(json, p, L']');

        } else if (key == L"settings") {
            Expect(json, p, L'{');
            while (Peek(json, p) != L'}') {
                std::wstring k = ReadString(json, p);
                Expect(json, p, L':');
                if (k == L"idle_opacity")     data.settings.idle_opacity = (int)ReadInt(json, p);
                else if (k == L"auto_purge_days") data.settings.auto_purge_days = (int)ReadInt(json, p);
                else if (k == L"auto_start")  data.settings.auto_start = ReadBool(json, p);
                else if (k == L"show_completed") data.settings.show_completed = ReadBool(json, p);
                else if (k == L"window_x")    data.settings.window_x = (int)ReadInt(json, p);
                else if (k == L"window_y")    data.settings.window_y = (int)ReadInt(json, p);
                else if (k == L"expanded")    data.settings.expanded = ReadBool(json, p);
                else if (k == L"font_size")  data.settings.font_size = (int)ReadInt(json, p);
                else SkipValue(json, p);
                Expect(json, p, L',');
            }
            Expect(json, p, L'}');

        } else {
            SkipValue(json, p);
        }
        Expect(json, p, L',');
    }

    data.settings.ApplyDefaults();
    return data;
}

// === File I/O ===
std::wstring Storage::GetPath() {
    wchar_t path[MAX_PATH];
    SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, path);
    std::wstring dir = std::wstring(path) + L"\\TodoList";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\tasks.json";
}

bool Storage::Save(const AppData& data) {
    auto json = Serialize(data);
    std::wstring path = GetPath();

    // Write to temp first, then rename for atomicity
    std::wstring tmp = path + L".tmp";
    std::wofstream ofs(tmp.c_str(), std::ios::binary);
    if (!ofs.is_open()) return false;
    ofs.write(json.data(), (std::streamsize)json.size());
    ofs.close();
    return MoveFileW(tmp.c_str(), path.c_str()) != 0;
}

AppData Storage::Load() {
    std::wstring path = GetPath();
    std::wifstream ifs(path.c_str(), std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) return {};

    std::streamsize size = ifs.tellg();
    ifs.seekg(0, std::ios::beg);
    std::wstring content((size_t)size, L'\0');
    ifs.read(content.data(), size);
    ifs.close();

    return Deserialize(content);
}

// === Registry auto-start ===
static const wchar_t* REG_KEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* REG_NAME = L"TodoListApp";

bool AutoStart::IsEnabled() {
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_KEY, 0, KEY_READ, &hKey) != ERROR_SUCCESS)
        return false;
    wchar_t buf[MAX_PATH];
    DWORD size = sizeof(buf);
    LSTATUS ret = RegQueryValueExW(hKey, REG_NAME, nullptr, nullptr, (LPBYTE)buf, &size);
    RegCloseKey(hKey);
    return ret == ERROR_SUCCESS;
}

void AutoStart::SetEnabled(bool enable) {
    HKEY hKey;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, REG_KEY, 0, nullptr, 0,
                        KEY_WRITE, nullptr, &hKey, nullptr) != ERROR_SUCCESS)
        return;
    if (enable) {
        wchar_t exePath[MAX_PATH];
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        std::wstring path = L"\"" + std::wstring(exePath) + L"\"";
        RegSetValueExW(hKey, REG_NAME, 0, REG_SZ,
                       (const BYTE*)path.c_str(), (DWORD)((path.size() + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteValueW(hKey, REG_NAME);
    }
    RegCloseKey(hKey);
}
