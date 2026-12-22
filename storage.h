#include <array>
#include <charconv>
#include <map>
#include <sstream>
#include <atomic>
#include <memory>
#include <iomanip>
static string readBytes(const fs::path &path) {
    ifstream in(path, ios::binary | ios::ate);
    auto n = in.tellg();
    if (n < 0 || n > 64 * 1024 * 1024)
        throw runtime_error("size");
    string data(size_t(n), '\0');
    in.seekg(0);
    if (!in.read(data.data(), streamsize(data.size())))
        throw runtime_error("read");
    return data;
}
static wstring uniqueTag() {
    static atomic<unsigned> serial{0};
    return to_wstring(GetCurrentProcessId()) + L"-" + to_wstring(GetTickCount64()) + L"-" +
           to_wstring(++serial);
}
static void writeBytes(const fs::path &path, const string &data) {
    ofstream out(path, ios::binary | ios::trunc);
    out.write(data.data(), data.size());
    out.close();
    if (!out)
        throw runtime_error("write");
}
static void atomicWrite(const fs::path &path, const string &data) {
    auto stage = path;
    stage += L".tvbe-" + uniqueTag();
    try {
        writeBytes(stage, data);
        if (!MoveFileExW(stage.c_str(), path.c_str(),
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw runtime_error("commit");
    } catch (...) {
        error_code ec;
        fs::remove(stage, ec);
        throw;
    }
}
static string hashBytes(const string &data) {
    BCRYPT_ALG_HANDLE h{};
    unsigned char bytes[32];
    if (BCryptOpenAlgorithmProvider(&h, BCRYPT_SHA256_ALGORITHM, nullptr, 0))
        throw runtime_error("hash");
    auto rc = BCryptHash(h, nullptr, 0, (PUCHAR)data.data(), ULONG(data.size()), bytes, sizeof bytes);
    BCryptCloseAlgorithmProvider(h, 0);
    if (rc)
        throw runtime_error("hash");
    ostringstream out;
    for (auto b : bytes)
        out << hex << setfill('0') << setw(2) << unsigned(b);
    return out.str();
}
// Only TVBE's own numeric INI uses this writer. Preserve unrelated sections and comments.
static mutex profileWriteLock;
struct Update {
    struct Less {
        bool operator()(const string &a, const string &b) const {
            return _stricmp(a.c_str(), b.c_str()) < 0;
        }
    };
    using Fields = map<string, string, Less>;
    map<string, Fields, Less> edits;
    static string trimmed(const string &s) {
        auto a = s.find_first_not_of(" \t");
        return a == string::npos ? string() : s.substr(a, s.find_last_not_of(" \t") - a + 1);
    }
    static string ascii(const wstring &s) {
        string r;
        for (wchar_t c : s) {
            if (c > 127)
                throw runtime_error("key");
            r += char(c);
        }
        return r;
    }
    void set(wstring key, int value, wstring sec = L"TVBE") {
        edits[ascii(sec)][ascii(key)] = to_string(value);
    }
    void commit() {
        lock_guard guard(profileWriteLock);
        string old = fs::exists(ini) ? readBytes(ini) : string();
        if (old.find('\0') != string::npos)
            throw runtime_error("profile encoding");
        string head = old.compare(0, 3, "\xef\xbb\xbf") == 0 ? old.substr(0, 3) : "";
        istringstream in(old.substr(head.size()));
        ostringstream out;
        string line, sec;
        // Win32 reads the first match, ignoring case. Rewrite each edited key once.
        auto pending = edits;
        auto flush = [&]() {
            auto i = pending.find(sec);
            if (i == pending.end())
                return;
            for (auto &kv : i->second)
                out << kv.first << "=" << kv.second << "\r\n";
            pending.erase(i);
        };
        while (getline(in, line)) {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            auto clean = trimmed(line);
            if (clean.size() >= 2 && clean.front() == '[' && clean.back() == ']') {
                flush();
                sec = trimmed(clean.substr(1, clean.size() - 2));
                if (auto i = edits.find(sec); i != edits.end())
                    line = "[" + i->first + "]";
            } else if (auto pos = line.find('='); pos != string::npos) {
                auto i = edits.find(sec);
                if (i != edits.end()) {
                    auto k = i->second.find(trimmed(line.substr(0, pos)));
                    if (k != i->second.end()) {
                        auto p = pending.find(sec);
                        if (p == pending.end() || !p->second.erase(k->first))
                            continue;
                        line = k->first + "=" + k->second;
                    }
                }
            }
            out << line << "\r\n";
        }
        flush();
        while (!pending.empty()) {
            sec = pending.begin()->first;
            out << "[" << sec << "]\r\n";
            flush();
        }
        auto content = out.str();
        if (old != content)
            atomicWrite(ini, content);
    }
};
// Read one section per load, including a first section after a UTF-8 BOM.
// TVBE's section and key names are ASCII. Keep the first matching value.
struct ProfileSection {
    map<string, optional<int>, Update::Less> values;
    explicit ProfileSection(const wstring &section = L"TVBE") {
        string data;
        {
            // A reader can otherwise prevent the atomic replacement on Windows.
            lock_guard guard(profileWriteLock);
            if (!fs::exists(ini))
                return;
            data = readBytes(ini);
        }
        if (data.find('\0') != string::npos)
            throw runtime_error("profile encoding");
        istringstream in(data.substr(data.compare(0, 3, "\xef\xbb\xbf") == 0 ? 3 : 0));
        const string wanted = Update::ascii(section);
        string line;
        bool match = false;
        while (getline(in, line)) {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            auto clean = Update::trimmed(line);
            if (clean.size() >= 2 && clean.front() == '[' && clean.back() == ']') {
                auto name = Update::trimmed(clean.substr(1, clean.size()-2));
                match = !_stricmp(name.c_str(), wanted.c_str());
            } else if (match) {
                auto pos = clean.find('=');
                if (pos == string::npos)
                    continue;
                // Reserve even an invalid first entry so a stale duplicate
                // cannot become active (especially a pending restore).
                auto [item, inserted] = values.try_emplace(Update::trimmed(clean.substr(0, pos)));
                if (!inserted)
                    continue;
                const auto raw = Update::trimmed(clean.substr(pos + 1));
                int value;
                const auto end = raw.data() + raw.size();
                const auto parsed = from_chars(raw.data(), end, value);
                if (parsed.ec == errc{} && parsed.ptr == end)
                    item->second = value;
            }
        }
    }
    int get(const wstring &key, int fallback) const {
        auto item = values.find(Update::ascii(key));
        return item == values.end() ? fallback : item->second.value_or(fallback);
    }
};
static int pref(const wchar_t *key, int def) {
    return ProfileSection().get(key, def);
}
static bool restoreRequested() {
    return pref(L"Restore", 0) == 1;
}
static void setpref(const wchar_t *key, int value) {
    Update u;
    u.set(key, value);
    u.commit();
}
