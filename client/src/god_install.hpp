#pragma once

#include "update/common.hpp"
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <functional>
#include <set>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

// GOD's game: is a read-only disc. Only this dedicated external directory is
// managed here; settings, account files, history and other installed data stay.
namespace god_install {
using std::string;
using Progress = std::function<bool(const string& phase, const string& path, size_t done, size_t total)>;
struct Options {
    string sourceRoot, manifestSha256;
    std::vector<string> deviceRoots; // Preference order; all valid installs are searched first.
    Progress progress;              // Returning false cancels before the next file operation.
};
struct Result {
    bool ok = false, reused = false;
    string directory, executable, error;
};
inline constexpr size_t maxFile = 64u * 1024 * 1024, maxTotal = 256u * 1024 * 1024;
inline constexpr const char* installDirectory = "Apps/Tube360GOD";
inline constexpr const char* stampName = ".tube360-god-installed.json";
inline constexpr const char* stageName = ".tube360-god-stage";
inline constexpr const char* backupName = ".tube360-god-backup";
inline constexpr const char* journalName = ".tube360-god-transaction.json";

namespace detail {
struct File { string path, hash; size_t size = 0; };
struct Manifest { string raw; std::vector<File> files; };
struct Change { string path; bool existed = false; };
inline string join(const string& a, const string& b) {
    return a + (a.empty() || a.back() == '/' || a.back() == '\\' ? "" : "/") + b;
}
inline string folded(string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return s;
}
inline bool hex(const string& s, size_t low, size_t high) {
    return s.size() >= low && s.size() <= high && s.find_first_not_of("0123456789abcdef") == string::npos;
}
inline bool path(const string& s) {
    if (s.empty() || s.size() > 180 || s.front() == '/' || s.back() == '/' ||
        s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-. /") != string::npos) return false;
    size_t at = 0; unsigned components = 0;
    while (at < s.size()) {
        size_t end = s.find('/', at); if (end == string::npos) end = s.size();
        string part = s.substr(at, end - at);
        if (++components > 8 || part.empty() || part.size() > 64 || part == "." || part == ".." || part.back() == '.' ||
            part.back() == ' ' || part.front() == ' ' || folded(part).rfind(".tube360-god-", 0) == 0) return false;
        at = end + 1;
    }
    // These are runtime data, never bootstrap payload. Examples remain bundled.
    const string name = folded(s);
    for (const char* reserved : {"settings.txt", "nest.txt", "local-library.json", "youtube-account.json",
         "session.txt", "tube360.log", "launcher.log", "boot-app.log", "error-report.json",
         "error-report.sent", "update-app-state.json", "tube360.next.xex", "tube360.previous.xex", "tube360.failed.xex"})
        if (name == reserved) return false;
    return true;
}
inline bool info(const string& p, struct stat& s) {
#ifdef __XSDK__
    // FATX has no filesystem symlinks; the SDK's symlink() is ENOSYS.
    return ::stat(p.c_str(), &s) == 0;
#else
    return ::lstat(p.c_str(), &s) == 0;
#endif
}
inline bool directory(const string& p) { struct stat s{}; return info(p, s) && S_ISDIR(s.st_mode); }
inline bool regular(const string& p, size_t size) {
    struct stat s{}; return info(p, s) && S_ISREG(s.st_mode) && s.st_size >= 0 && size_t(s.st_size) == size;
}
inline string document(const string& p, size_t limit = 64 * 1024) {
    struct stat s{};
    if (!info(p, s) || !S_ISREG(s.st_mode) || s.st_size <= 0 || uint64_t(s.st_size) > limit) return {};
    return updates::read(p, limit);
}
inline bool present(const string& p) { struct stat s{}; return info(p, s); }
inline bool mkdirOne(const string& p) {
    return directory(p) || (::mkdir(p.c_str(), 0700) == 0 && directory(p));
}
inline bool parents(const string& base, const string& relative) {
    size_t at = 0;
    while ((at = relative.find('/', at)) != string::npos) {
        if (!mkdirOne(join(base, relative.substr(0, at)))) return false;
        ++at;
    }
    return true;
}
inline bool safeParents(const string& base, const string& relative) {
    size_t at = 0;
    while ((at = relative.find('/', at)) != string::npos) {
        const auto p = join(base, relative.substr(0, at));
        struct stat s{};
        if (info(p, s) && !S_ISDIR(s.st_mode)) return false;
        ++at;
    }
    return true;
}
inline bool removeTree(const string& p, unsigned depth = 0) {
    struct stat s{};
    if (!info(p, s)) return errno == ENOENT;
    if (!S_ISDIR(s.st_mode)) return std::remove(p.c_str()) == 0;
    if (depth > 8) return false;
    DIR* d = ::opendir(p.c_str()); if (!d) return false;
    bool ok = true; unsigned count = 0;
    while (auto* e = ::readdir(d)) {
        if (!std::strcmp(e->d_name, ".") || !std::strcmp(e->d_name, "..")) continue;
        if (++count > 512 || !removeTree(join(p, e->d_name), depth + 1)) { ok = false; break; }
    }
    ::closedir(d);
    // xsdk implements directory deletion through unlinkat, while newlib's
    // rmdir stub is ENOSYS. This also prevents following a directory symlink.
    return ok && ::unlinkat(AT_FDCWD, p.c_str(), AT_REMOVEDIR) == 0;
}
inline bool notify(const Options& o, const string& phase, const string& p, size_t n, size_t total) {
    return !o.progress || o.progress(phase, p, n, total);
}
inline bool decode(const string& raw, Manifest& m) {
    updates::J j;
    if (raw.empty() || raw.size() > 64 * 1024 || !updates::parse(raw, j) ||
        !updates::fields(j, {"schema", "version", "source_commit", "files"}) ||
        updates::number(updates::get(j, "schema"), 1, 1) != 1 ||
        !updates::ascii(updates::text(j, "version"), 80) ||
        !hex(updates::text(j, "source_commit"), 7, 40) || !updates::get(j, "files").is<updates::A>()) return false;
    const auto& filesValue = updates::get(j, "files");
    const auto& files = filesValue.get<updates::A>();
    if (files.empty() || files.size() > 128) return false;
    Manifest out; out.raw = raw; std::set<string> names; size_t total = 0;
    for (const auto& f : files) {
        if (!updates::fields(f, {"path", "size", "sha256"})) return false;
        File v; v.path = updates::text(f, "path"); v.hash = updates::text(f, "sha256");
        int size = updates::number(updates::get(f, "size"), 0, int(maxFile));
        if (size < 0 || !path(v.path) || !hex(v.hash, 64, 64) || !names.insert(folded(v.path)).second) return false;
        v.size = size_t(size); total += v.size; if (total > maxTotal) return false;
        out.files.push_back(v);
    }
    // A payload file cannot also be another payload file's directory.
    for (const auto& f : out.files) {
        size_t at = 0;
        while ((at = f.path.find('/', at)) != string::npos) {
            if (names.count(folded(f.path.substr(0, at)))) return false;
            ++at;
        }
    }
    bool launcher = false, app = false;
    for (const auto& f : out.files) {
        if (f.path == "default.xex" && f.size >= 4) launcher = true;
        if (f.path == "tube360.xex" && f.size >= 4) app = true;
    }
    if (!launcher || !app) return false;
    m = std::move(out); return true;
}
inline bool xex(const string& p) {
    struct stat s{};
    if (!info(p, s) || !S_ISREG(s.st_mode) || s.st_size < 4 || uint64_t(s.st_size) > maxFile) return false;
    FILE* f = std::fopen(p.c_str(), "rb"); if (!f) return false;
    char magic[4]; const bool ok = std::fread(magic, 1, 4, f) == 4 && !std::memcmp(magic, "XEX2", 4);
    std::fclose(f); return ok;
}
inline bool matches(const string& base, const File& f) {
    return safeParents(base, f.path) && regular(join(base, f.path), f.size) && updates::fileHash(join(base, f.path)) == f.hash;
}
inline bool atomicWrite(const string& p, const string& bytes) {
    const string tmp = p + ".tmp";
    int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600); if (fd < 0) return false;
    bool ok = true; size_t at = 0;
    while (at < bytes.size()) {
        auto n = ::write(fd, bytes.data() + at, bytes.size() - at);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { ok = false; break; }
        at += size_t(n);
    }
    if (ok && ::fsync(fd)) ok = false;
    if (::close(fd)) ok = false;
    if (ok) ok = std::rename(tmp.c_str(), p.c_str()) == 0;
    if (!ok) std::remove(tmp.c_str());
    return ok;
}
inline bool copy(const string& source, const string& target, const File& f) {
    if (!regular(source, f.size)) return false;
    int in = ::open(source.c_str(), O_RDONLY); if (in < 0) return false;
    const string tmp = target + ".tmp";
    int out = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (out < 0) { ::close(in); return false; }
    bool ok = true; size_t total = 0; char bytes[32768];
    while (total < f.size) {
        auto n = ::read(in, bytes, std::min(sizeof bytes, f.size - total));
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { ok = false; break; }
        size_t at = 0;
        while (at < size_t(n)) {
            auto wrote = ::write(out, bytes + at, size_t(n) - at);
            if (wrote < 0 && errno == EINTR) continue;
            if (wrote <= 0) { ok = false; break; }
            at += size_t(wrote);
        }
        if (!ok) break;
        total += size_t(n);
    }
    char extra;
    if (ok && ::read(in, &extra, 1) != 0) ok = false;
    if (::close(in)) ok = false;
    if (ok && ::fsync(out)) ok = false;
    if (::close(out)) ok = false;
    if (ok) ok = regular(tmp, f.size) && updates::fileHash(tmp) == f.hash;
    if (ok && (f.path == "default.xex" || f.path == "tube360.xex")) ok = xex(tmp);
    if (ok) ok = std::rename(tmp.c_str(), target.c_str()) == 0;
    if (!ok) std::remove(tmp.c_str());
    return ok;
}
inline bool decodeJournal(const string& raw, std::vector<Change>& changes) {
    updates::J j;
    if (!updates::parse(raw, j) || !updates::fields(j, {"schema", "manifest_sha256", "manifest", "files"}) ||
        updates::number(updates::get(j, "schema"), 1, 1) != 1 ||
        !updates::get(j, "files").is<updates::A>()) return false;
    // Local recovery metadata is self-contained, so a newer GOD can roll back
    // an interrupted older installation before upgrading in the same folder.
    const string manifest = updates::text(j, "manifest"), hash = updates::text(j, "manifest_sha256");
    Manifest m;
    if (!hex(hash, 64, 64) || updates::sha256(manifest) != hash || !decode(manifest, m)) return false;
    const auto& filesValue = updates::get(j, "files");
    const auto& a = filesValue.get<updates::A>();
    if (a.empty() || a.size() > m.files.size() + 1) return false;
    std::set<string> permitted{stampName}, seen;
    for (const auto& f : m.files) permitted.insert(f.path);
    for (const auto& v : a) {
        const string p = updates::text(v, "path");
        if (!updates::fields(v, {"path", "existed"}) || !updates::get(v, "existed").is<bool>() ||
            !permitted.count(p) || !seen.insert(p).second) return false;
        changes.push_back({p, updates::get(v, "existed").get<bool>()});
    }
    return true;
}
inline bool rollback(const string& dir, const std::vector<Change>& changes) {
    const string stage = join(dir, stageName), backup = join(dir, backupName);
    for (auto i = changes.rbegin(); i != changes.rend(); ++i) {
        const string target = join(dir, i->path), saved = join(backup, i->path), pending = join(stage, i->path);
        if (!safeParents(dir, i->path) || !safeParents(backup, i->path) || !safeParents(stage, i->path)) return false;
        if (present(saved)) {
            struct stat s{}; if (!info(saved, s) || !S_ISREG(s.st_mode)) return false;
            if (std::rename(saved.c_str(), target.c_str())) return false;
        } else if (!i->existed && !present(pending) && present(target)) {
            struct stat s{}; if (!info(target, s) || !S_ISREG(s.st_mode) || std::remove(target.c_str())) return false;
        }
    }
    return true;
}
inline bool recover(const string& dir) {
    const string journal = join(dir, journalName);
    struct stat s{};
    if (!info(journal, s)) return errno == ENOENT;
    std::vector<Change> changes;
    if (!decodeJournal(document(journal, 256 * 1024), changes) || !rollback(dir, changes)) return false;
    return std::remove(journal.c_str()) == 0 && removeTree(join(dir, stageName)) && removeTree(join(dir, backupName));
}
inline bool sameRuntime(const string& dir, const Manifest& m) {
    return directory(dir) && !present(join(dir, journalName)) &&
        document(join(dir, stampName)) == m.raw && xex(join(dir, "default.xex")) && xex(join(dir, "tube360.xex"));
}
inline bool installedRuntime(const string& dir) {
    Manifest previous;
    return directory(dir) && !present(join(dir, journalName)) && decode(document(join(dir, stampName)), previous) &&
        xex(join(dir, "default.xex")) && xex(join(dir, "tube360.xex"));
}
inline bool occupied(const string& dir, unsigned depth = 0, unsigned* visited = nullptr) {
    unsigned local = 0; if (!visited) visited = &local;
    if (++*visited > 2048 || depth > 8) return true; // Uninspectable is not an empty new install.
    struct stat s{};
    if (!info(dir, s)) return errno != ENOENT;
    if (!S_ISDIR(s.st_mode)) return true;
    DIR* d = ::opendir(dir.c_str()); if (!d) return true;
    bool any = false;
    while (auto* e = ::readdir(d)) {
        if (!std::strcmp(e->d_name, ".") || !std::strcmp(e->d_name, "..")) continue;
        // Unpublished scratch alone does not establish a user-data location.
        if (depth == 0 && (!std::strcmp(e->d_name, stageName) || !std::strcmp(e->d_name, backupName))) continue;
        if (occupied(join(dir, e->d_name), depth + 1, visited)) { any = true; break; }
    }
    ::closedir(d); return any;
}
inline bool writable(const string& dir) {
    const string probe = join(dir, ".tube360-god-writable.tmp");
    struct stat s{};
    if (info(probe, s) && (!S_ISREG(s.st_mode) || std::remove(probe.c_str()))) return false;
    int fd = ::open(probe.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600); if (fd < 0) return false;
    bool ok = ::write(fd, "1", 1) == 1 && ::fsync(fd) == 0;
    if (::close(fd)) ok = false;
    if (std::remove(probe.c_str())) ok = false;
    return ok;
}
inline std::vector<File> needed(const string& dir, const Manifest& m, bool keepRuntime) {
    std::vector<File> out;
    for (const auto& f : m.files) {
        if (keepRuntime && (f.path == "default.xex" || f.path == "tube360.xex")) continue;
        if (!keepRuntime || !matches(dir, f)) out.push_back(f);
    }
    return out;
}
inline Result success(const Options& o, const string& dir, bool reused) {
    // Completion is observable, but a cancellation cannot invalidate a committed install.
    notify(o, reused ? "reuse" : "ready", dir, 1, 1);
    return {true, reused, dir + "/", join(dir, "default.xex"), {}};
}
inline bool transaction(const Options& o, const Manifest& m, const string& dir, const std::vector<File>& plan, string& error) {
    const string stage = join(dir, stageName), backup = join(dir, backupName), journal = join(dir, journalName);
    if (!removeTree(stage) || !removeTree(backup) || !mkdirOne(stage) || !mkdirOne(backup)) { error = "stage_directory"; return false; }
    auto failStage = [&](const string& why) { error = why; removeTree(stage); removeTree(backup); return false; };
    for (size_t i = 0; i < plan.size(); ++i) {
        const auto& f = plan[i];
        if (!notify(o, "stage", f.path, i, plan.size())) return failStage("cancelled");
        if (!safeParents(dir, f.path) || !parents(stage, f.path) ||
            !copy(join(join(o.sourceRoot, "payload"), f.path), join(stage, f.path), f)) return failStage("copy:" + f.path);
    }
    if (!atomicWrite(join(stage, stampName), m.raw)) return failStage("stage_stamp");
    std::vector<Change> changes;
    for (const auto& f : plan) changes.push_back({f.path, false});
    changes.push_back({stampName, false});
    updates::A entries;
    for (auto& c : changes) {
        const string target = join(dir, c.path); struct stat s{};
        if (info(target, s)) {
            if (!S_ISREG(s.st_mode)) return failStage("target_type:" + c.path);
            c.existed = true;
        } else if (errno != ENOENT) return failStage("target_stat:" + c.path);
        if (!parents(dir, c.path) || !parents(backup, c.path)) return failStage("target_directory:" + c.path);
        entries.emplace_back(updates::O{{"path", updates::J(c.path)}, {"existed", updates::J(c.existed)}});
    }
    string state = updates::J(updates::O{{"schema", updates::J(1.0)}, {"manifest_sha256", updates::J(o.manifestSha256)},
                                      {"manifest", updates::J(m.raw)},
                                      {"files", updates::J(entries)}}).serialize();
    if (!atomicWrite(journal, state)) return failStage("journal_write");
    auto failPublish = [&](const string& why) {
        error = why;
        if (!rollback(dir, changes)) { error += ":rollback_pending"; return false; }
        if (std::remove(journal.c_str())) { error += ":journal_pending"; return false; }
        removeTree(stage); removeTree(backup); return false;
    };
    for (size_t i = 0; i < changes.size(); ++i) {
        const auto& c = changes[i];
        if (!notify(o, "publish", c.path, i, changes.size())) return failPublish("cancelled");
        const string target = join(dir, c.path);
        if (!safeParents(dir, c.path)) return failPublish("target_directory:" + c.path);
        if (c.existed && std::rename(target.c_str(), join(backup, c.path).c_str())) return failPublish("backup:" + c.path);
        if (std::rename(join(stage, c.path).c_str(), target.c_str())) return failPublish("publish:" + c.path);
    }
    for (const auto& f : plan) if (!matches(dir, f)) return failPublish("installed_hash:" + f.path);
    if (!xex(join(dir, "default.xex")) || !xex(join(dir, "tube360.xex")) || document(join(dir, stampName)) != m.raw)
        return failPublish("installed_runtime");
    if (std::remove(journal.c_str())) return failPublish("commit_journal");
    // The stamp is final and the journal gone: obsolete backups are owned scratch.
    removeTree(stage); removeTree(backup); return true;
}
} // namespace detail

inline Result install(const Options& o) {
    using namespace detail;
    Result failure;
    if (!hex(o.manifestSha256, 64, 64) || o.deviceRoots.empty() || o.deviceRoots.size() > 16) { failure.error = "options"; return failure; }
    const string raw = document(join(o.sourceRoot, "god-payload.json"));
    Manifest m;
    if (updates::sha256(raw) != o.manifestSha256 || !decode(raw, m)) { failure.error = "manifest"; return failure; }
    std::vector<string> dirs;
    // Existing installs win over a new HDD install, so moving a GOD package does
    // not silently switch the user's settings/history to an empty installation.
    for (const auto& root : o.deviceRoots) {
        const string dir = join(root, installDirectory);
        if (!directory(root) || !safeParents(root, installDirectory)) continue;
        dirs.push_back(dir);
    }
    // The installed stamp may belong to an older GOD. Upgrade that same folder
    // rather than creating a fresh HDD profile when the user's install is USB.
    string established;
    for (const auto& dir : dirs) if (installedRuntime(dir)) { established = dir; break; }
    // Even a damaged stamp/journal or partial core must not silently move user
    // data to a different device. Lock recovery to its occupied install folder.
    if (established.empty()) for (const auto& dir : dirs) if (occupied(dir)) { established = dir; break; }
    const bool fixed = !established.empty();
    if (fixed) {
        dirs = {established};
        if (sameRuntime(established, m) && needed(established, m, true).empty()) {
            if (!writable(established)) { failure.error = "install_readonly"; return failure; }
            return success(o, established, true);
        }
    }
    // Check the immutable disc before making or changing an install directory.
    for (size_t i = 0; i < m.files.size(); ++i) {
        const auto& f = m.files[i];
        if (!notify(o, "verify", f.path, i, m.files.size())) { failure.error = "cancelled"; return failure; }
        if (!matches(join(o.sourceRoot, "payload"), f) ||
            ((f.path == "default.xex" || f.path == "tube360.xex") && !xex(join(join(o.sourceRoot, "payload"), f.path)))) {
            failure.error = "payload:" + f.path; return failure;
        }
    }
    for (const auto& dir : dirs) {
        const auto slash = dir.rfind('/');
        const string apps = dir.substr(0, slash);
        if (!mkdirOne(apps) || !mkdirOne(dir)) { failure.error = "install_directory"; if (fixed) return failure; continue; }
        if (!recover(dir)) { failure.error = "recovery_pending"; if (fixed) return failure; continue; }
        const bool keep = sameRuntime(dir, m);
        auto plan = needed(dir, m, keep);
        if (keep && plan.empty()) {
            if (!writable(dir)) { failure.error = "install_readonly"; return failure; }
            return success(o, dir, true);
        }
        string error;
        if (transaction(o, m, dir, plan, error)) return success(o, dir, false);
        failure.error = error;
        if (fixed || error.rfind("cancelled", 0) == 0 || error.find("rollback_pending") != string::npos || error.find("journal_pending") != string::npos) return failure;
    }
    if (failure.error.empty()) failure.error = "no_writable_device";
    return failure;
}
} // namespace god_install
