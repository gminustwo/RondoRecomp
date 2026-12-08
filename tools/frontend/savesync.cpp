// See savesync.h. The engine (recomp_saves_sync.h) reads and replaces the save through the two
// functions here, as the backup RAM is two files among others in the profile folder.
#include "savesync.h"

#include "recomp_saves_sync.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {
namespace fs = std::filesystem;
namespace rs = recomp_saves;

// the English patch's backup RAM, the Japanese original's (main.c, start_game)
const char* const kFiles[] = {"bram.bin", "bram-ja.bin"};
constexpr size_t kMaxLines = 300;

std::mutex g_mu;
std::string g_dir;   // the profile folder, ending in a separator
std::string g_note;  // where the player is
std::vector<std::string> g_lines;
size_t g_dropped = 0;
void (*g_log)(const char*) = nullptr;

// Backup RAM with a file in it: formatted ("HUBM") with its first unused byte past the header
// ($8010 when empty, runtime/pce/bram.c). A fresh or empty one is nothing worth keeping.
bool hasFiles(const std::string& b) {
    if (b.size() < 16 || b.compare(0, 4, "HUBM") != 0) return false;
    const unsigned used = unsigned(static_cast<unsigned char>(b[6])) | unsigned(static_cast<unsigned char>(b[7])) << 8;
    return used > 0x8010;
}

std::string stamp(time_t t, const char* fmt) {
    struct tm tm = {};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[32];
    strftime(buf, sizeof buf, fmt, &tm);
    return buf;
}

rs::LocalSave readLocal() {
    rs::LocalSave save;
    save.keep = false;
    time_t newest = 0;
    for (const char* name : kFiles) {
        const std::string path = g_dir + name;
        std::error_code ec;
        const fs::path p = fs::u8path(path);
        if (!fs::exists(p, ec)) {
            if (ec) save.readable = false;
            continue;
        }
        rs::BundleFile f;
        f.name = name;
        if (!rs::readFile(path, f.data)) {
            save.readable = false;  // (being written right now)
            return save;
        }
        if (hasFiles(f.data)) save.keep = true;
        const auto t = fs::last_write_time(p, ec);
        if (!ec) {
            using namespace std::chrono;
            const auto sys = time_point_cast<system_clock::duration>(t - fs::file_time_type::clock::now() + system_clock::now());
            newest = std::max(newest, system_clock::to_time_t(sys));
        }
        save.files.push_back(std::move(f));
    }
    if (newest) save.when = stamp(newest, "%Y-%m-%d %H:%M");
    return save;
}

// The server's backup RAM in place of this device's (the engine backed this one up first): a
// file the server's save lacks goes too. Nothing but the two files is ever written.
bool install(const std::vector<rs::BundleFile>& files, std::string& err) {
    const auto find = [&](const char* name) {
        return std::find_if(files.begin(), files.end(), [&](const rs::BundleFile& f) { return f.name == name; });
    };
    if (std::none_of(std::begin(kFiles), std::end(kFiles), [&](const char* name) { return find(name) != files.end(); })) {
        err = "the server's save has no backup RAM (bram.bin, bram-ja.bin)";
        return false;
    }
    for (const char* name : kFiles) {
        const std::string path = g_dir + name;
        const auto f = find(name);
        if (f != files.end()) {
            // (tried again for a moment: on Windows the file cannot be replaced while the game,
            // or a virus scanner, has it open for reading)
            bool ok = false;
            for (int attempt = 0; attempt < 20 && !(ok = rs::writeFileAtomic(path, f->data)); attempt++)
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            if (!ok) {
                err = "could not write " + path;
                return false;
            }
        } else {
            std::error_code ec;
            fs::remove(fs::u8path(path), ec);
        }
    }
    return true;
}

// the home folder as %USERPROFILE% (Windows) or ~, so the log can be shared as it is
std::string privateLine(std::string line) {
#ifdef _WIN32
    const char* home = getenv("USERPROFILE");
    const char* shown = "%USERPROFILE%";
#else
    const char* home = getenv("HOME");
    const char* shown = "~";
#endif
    if (!home || strlen(home) < 3) return line;
    std::string h = home;
    for (int pass = 0; pass < 2; pass++) {
        for (size_t at = line.find(h); at != std::string::npos; at = line.find(h, at + strlen(shown)))
            line.replace(at, h.size(), shown);
        std::replace(h.begin(), h.end(), '\\', '/');  // (and written with slashes)
    }
    return line;
}

void logLine(const std::string& raw) {
    const std::string line = privateLine(raw);
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (g_lines.size() < kMaxLines)
            g_lines.push_back(stamp(time(nullptr), "%H:%M:%S") + " " + line);
        else
            g_dropped++;
    }
    if (g_log) g_log(line.c_str());
}

std::string note() {
    std::lock_guard<std::mutex> lk(g_mu);
    return g_note;
}
}  // namespace

extern "C" {

int rondo_sync_start(const char* profile_dir, const char* version, void (*log)(const char* line)) {
    if (!profile_dir || !*profile_dir) return 0;
    g_dir = profile_dir;
    if (g_dir.back() != '/' && g_dir.back() != '\\') g_dir += '/';
    g_log = log;
    rs::SyncSetup s;
    s.game = "rondo";
    s.set = "saves";
    s.userDir = g_dir;
    s.portVersion = version ? version : "";
    s.readLocal = readLocal;
    s.install = install;
    s.note = note;
    s.log = logLine;
    return rs::start(s) ? 1 : 0;
}

void rondo_sync_note(const char* where) {
    std::lock_guard<std::mutex> lk(g_mu);
    g_note = where ? where : "";
}

void rondo_sync_write_log(FILE* f) {
    std::lock_guard<std::mutex> lk(g_mu);
    for (const std::string& line : g_lines) fprintf(f, "[sync] %s\n", line.c_str());
    if (g_dropped) fprintf(f, "[sync] (%lu more lines not kept)\n", static_cast<unsigned long>(g_dropped));
}

}  // extern "C"
