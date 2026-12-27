/*
 * plat_fs_sdl2.cpp: Cross-platform C++26 <filesystem> + stdio IFileSystem
 *                   implementation for macOS, Windows, and Linux.
 */
#include "plat_sdl2.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

namespace fs = std::filesystem;

namespace stronghold {

namespace {

char ascii_lower(unsigned char c) noexcept
{
    if (c >= 'A' && c <= 'Z') {
        return static_cast<char>(c + ('a' - 'A'));
    }
    return static_cast<char>(c);
}

bool ascii_iequals(const std::string &a, const std::string &b) noexcept
{
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0U; i < a.size(); i++) {
        if (ascii_lower(static_cast<unsigned char>(a[i])) !=
            ascii_lower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

bool ascii_istarts_with(const std::string &s, const char *prefix) noexcept
{
    const size_t n = std::strlen(prefix);
    if (s.size() < n) {
        return false;
    }
    for (size_t i = 0U; i < n; i++) {
        if (ascii_lower(static_cast<unsigned char>(s[i])) !=
            ascii_lower(static_cast<unsigned char>(prefix[i]))) {
            return false;
        }
    }
    return true;
}

} // namespace

SdlFileSystem::~SdlFileSystem()
{
    for (std::FILE *fp : fds_) {
        if (fp != nullptr) {
            std::fclose(fp);
        }
    }
    fds_.clear();
}

void SdlFileSystem::configure(std::vector<fs::path> read_roots, fs::path save_root)
{
    read_roots_ = std::move(read_roots);
    save_root_  = std::move(save_root);
}

bool SdlFileSystem::is_directory_writable(const fs::path &dir)
{
    std::error_code ec;
    if (dir.empty()) {
        return false;
    }
    if (!fs::exists(dir, ec)) {
        fs::create_directories(dir, ec);
        if (ec) {
            return false;
        }
    }
    if (!fs::is_directory(dir, ec)) {
        return false;
    }
    const fs::path probe = dir / ".stronghold_write_probe";
    std::FILE *fp = std::fopen(probe.string().c_str(), "wb");
    if (fp == nullptr) {
        return false;
    }
    std::fclose(fp);
    fs::remove(probe, ec);
    return true;
}

std::string SdlFileSystem::normalize_rel_path(const char *in_path)
{
    if (in_path == nullptr) {
        return {};
    }
    std::string s(in_path);
    for (char &ch : s) {
        if (ch == '\\') {
            ch = '/';
        }
    }
    while (s.size() >= 2U && s[0] == '.' && s[1] == '/') {
        s.erase(0U, 2U);
    }
    while (!s.empty() && s.front() == '/') {
        s.erase(s.begin());
    }
    return s;
}

bool SdlFileSystem::is_save_subpath(const std::string &norm, std::string &sub_rel)
{
    if (ascii_iequals(norm, "strong.sav")) {
        sub_rel.clear();
        return true;
    }
    if (ascii_istarts_with(norm, "strong.sav/")) {
        sub_rel = norm.substr(11U);
        return true;
    }
    return false;
}

fs::path SdlFileSystem::resolve_case_insensitive(const fs::path &root, const std::string &rel_norm)
{
    fs::path cur = root;
    std::error_code ec;

    size_t pos = 0U;
    while (pos < rel_norm.size()) {
        while (pos < rel_norm.size() && rel_norm[pos] == '/') {
            pos++;
        }
        if (pos >= rel_norm.size()) {
            break;
        }
        size_t end = rel_norm.find('/', pos);
        if (end == std::string::npos) {
            end = rel_norm.size();
        }
        const std::string comp = rel_norm.substr(pos, end - pos);
        pos = end;

        if (comp == "." || comp.empty()) {
            continue;
        }
        if (comp == "..") {
            cur = cur.parent_path();
            continue;
        }

        const fs::path exact = cur / comp;
        if (fs::exists(exact, ec)) {
            cur = exact;
            continue;
        }

        bool found = false;
        if (fs::is_directory(cur, ec)) {
            for (const auto &ent : fs::directory_iterator(cur, ec)) {
                if (ec) {
                    break;
                }
                const std::string name = ent.path().filename().string();
                if (ascii_iequals(name, comp)) {
                    cur = ent.path();
                    found = true;
                    break;
                }
            }
        }
        if (!found) {
            cur = exact;
        }
    }
    return cur;
}

bool SdlFileSystem::find_file_in_roots(const std::string &rel_path, fs::path &out_path) const
{
    const std::string norm = normalize_rel_path(rel_path.c_str());
    if (norm.empty()) {
        return false;
    }
    std::error_code ec;
    for (const fs::path &root : read_roots_) {
        if (root.empty()) {
            continue;
        }
        const fs::path candidate = resolve_case_insensitive(root, norm);
        if (fs::is_regular_file(candidate, ec)) {
            out_path = candidate;
            return true;
        }
    }
    return false;
}

std::vector<fs::path> SdlFileSystem::standard_install_dirs()
{
    std::vector<fs::path> dirs;
    auto push_with_subdirs = [&dirs](const fs::path &base) {
        if (base.empty()) {
            return;
        }
        dirs.push_back(base);
        dirs.push_back(base / "game");
        dirs.push_back(base / "data");
        dirs.push_back(base / "STRONG");
    };

#if defined(_WIN32)
    static constexpr const char *kWinNames[] = {
        "Stronghold",
        "Dungeons & Dragons Stronghold",
        "Dungeons & Dragons - Stronghold Kingdom Simulator",
        "Stronghold Kingdom Simulator",
        "Dungeons & Dragons Stronghold Kingdom Simulator"
    };
    for (const char *name : kWinNames) {
        push_with_subdirs(fs::path("C:\\GOG Games") / name);
    }
    if (const char *pf86 = std::getenv("ProgramFiles(x86)")) {
        for (const char *name : kWinNames) {
            push_with_subdirs(fs::path(pf86) / "GOG Galaxy" / "Games" / name);
            push_with_subdirs(fs::path(pf86) / "Steam" / "steamapps" / "common" / name);
        }
    }
    if (const char *pf = std::getenv("ProgramFiles")) {
        for (const char *name : kWinNames) {
            push_with_subdirs(fs::path(pf) / "GOG Galaxy" / "Games" / name);
        }
    }
#elif defined(__APPLE__)
    static constexpr const char *kMacAppNames[] = {
        "Stronghold.app",
        "Dungeons & Dragons - Stronghold.app",
        "Dungeons & Dragons Stronghold.app",
        "Stronghold - Kingdom Simulator.app"
    };
    static constexpr const char *kMacFolderNames[] = {
        "Stronghold",
        "Dungeons & Dragons Stronghold",
        "Dungeons & Dragons - Stronghold Kingdom Simulator",
        "Dungeons & Dragons Stronghold Kingdom Simulator",
        "Stronghold Kingdom Simulator"
    };
    for (const char *app : kMacAppNames) {
        push_with_subdirs(fs::path("/Applications") / app / "Contents" / "Resources");
        push_with_subdirs(fs::path("/Applications") / app / "Contents" / "Resources" / "game");
    }
    if (const char *home = std::getenv("HOME")) {
        const fs::path h(home);
        for (const char *app : kMacAppNames) {
            push_with_subdirs(h / "Applications" / app / "Contents" / "Resources");
            push_with_subdirs(h / "Applications" / app / "Contents" / "Resources" / "game");
        }
        for (const char *name : kMacFolderNames) {
            push_with_subdirs(h / "GOG Games" / name);
            push_with_subdirs(h / "Games" / name);
            push_with_subdirs(h / "Library" / "Application Support" / "Steam" / "steamapps" / "common" / name);
        }
    }
#else
    static constexpr const char *kLinuxNames[] = {
        "Stronghold",
        "stronghold",
        "Dungeons & Dragons Stronghold",
        "Dungeons & Dragons - Stronghold Kingdom Simulator",
        "Dungeons & Dragons Stronghold Kingdom Simulator",
        "Stronghold Kingdom Simulator"
    };
    if (const char *home = std::getenv("HOME")) {
        const fs::path h(home);
        for (const char *name : kLinuxNames) {
            push_with_subdirs(h / "GOG Games" / name);
            push_with_subdirs(h / "Games" / "Heroic" / name);
            push_with_subdirs(h / "Games" / "gog" / name);
            push_with_subdirs(h / ".local" / "share" / "Steam" / "steamapps" / "common" / name);
            push_with_subdirs(h / ".steam" / "steam" / "steamapps" / "common" / name);
        }
    }
    push_with_subdirs(fs::path("/opt/gog/stronghold"));
    push_with_subdirs(fs::path("/usr/local/games/stronghold"));
#endif
    return dirs;
}

bool SdlFileSystem::has_strong_dat(fs::path *out_path) const
{
    fs::path found;
    if (find_file_in_roots("STRONG.DAT", found)) {
        if (out_path != nullptr) {
            *out_path = found;
        }
        return true;
    }
    return false;
}

bool SdlFileSystem::resolve_read_path(const char *path, fs::path &out) const
{
    if (path == nullptr || path[0] == '\0') {
        return false;
    }

    const std::string norm = normalize_rel_path(path);
    std::string sub_rel;
    std::error_code ec;

    if (is_save_subpath(norm, sub_rel)) {
        if (!save_root_.empty()) {
            const fs::path cand = resolve_case_insensitive(save_root_, sub_rel);
            if (fs::exists(cand, ec)) {
                out = cand;
                return true;
            }
        }
        /* Fall back to read_roots_ (e.g. bundled read-only initial STRONG.SAV) */
        for (const fs::path &root : read_roots_) {
            const fs::path cand = resolve_case_insensitive(root, norm);
            if (fs::exists(cand, ec)) {
                out = cand;
                return true;
            }
        }
        return false;
    }

    if (find_file_in_roots(norm, out)) {
        return true;
    }

    /* Direct absolute path fallback (if caller passed a full native path) */
    const fs::path direct(path);
    if (direct.is_absolute() && fs::exists(direct, ec)) {
        out = direct;
        return true;
    }
    return false;
}

bool SdlFileSystem::resolve_write_path(const char *path, fs::path &out) const
{
    if (path == nullptr || path[0] == '\0') {
        return false;
    }

    const std::string norm = normalize_rel_path(path);
    std::string sub_rel;
    std::error_code ec;

    if (is_save_subpath(norm, sub_rel)) {
        if (save_root_.empty()) {
            return false;
        }
        fs::create_directories(save_root_, ec);
        out = resolve_case_insensitive(save_root_, sub_rel);
        if (out.has_parent_path()) {
            fs::create_directories(out.parent_path(), ec);
        }
        return true;
    }

    if (!save_root_.empty()) {
        fs::create_directories(save_root_, ec);
        out = resolve_case_insensitive(save_root_, norm);
        if (out.has_parent_path()) {
            fs::create_directories(out.parent_path(), ec);
        }
        return true;
    }
    return false;
}

int SdlFileSystem::register_file(std::FILE *fp)
{
    if (fp == nullptr) {
        return -1;
    }
    for (size_t i = 0U; i < fds_.size(); i++) {
        if (fds_[i] == nullptr) {
            fds_[i] = fp;
            return static_cast<int>(i);
        }
    }
    fds_.push_back(fp);
    return static_cast<int>(fds_.size() - 1U);
}

int SdlFileSystem::open_read(const char *path)
{
    fs::path resolved;
    if (!resolve_read_path(path, resolved)) {
        return -1;
    }
    std::FILE *fp = std::fopen(resolved.string().c_str(), "rb");
    return register_file(fp);
}

int SdlFileSystem::open_write(const char *path)
{
    fs::path resolved;
    if (!resolve_write_path(path, resolved)) {
        return -1;
    }
    std::FILE *fp = std::fopen(resolved.string().c_str(), "wb");
    return register_file(fp);
}

i32 SdlFileSystem::read(int fd, void *dst, u32 len)
{
    if (fd < 0 || static_cast<size_t>(fd) >= fds_.size() || fds_[static_cast<size_t>(fd)] == nullptr || dst == nullptr) {
        return -1;
    }
    if (len == 0U) {
        return 0;
    }
    const size_t n = std::fread(dst, 1U, static_cast<size_t>(len), fds_[static_cast<size_t>(fd)]);
    if (n == 0U && std::ferror(fds_[static_cast<size_t>(fd)]) != 0) {
        return -1;
    }
    return static_cast<i32>(n);
}

i32 SdlFileSystem::write(int fd, const void *src, u32 len)
{
    if (fd < 0 || static_cast<size_t>(fd) >= fds_.size() || fds_[static_cast<size_t>(fd)] == nullptr || src == nullptr) {
        return -1;
    }
    if (len == 0U) {
        return 0;
    }
    const size_t n = std::fwrite(src, 1U, static_cast<size_t>(len), fds_[static_cast<size_t>(fd)]);
    if (n == 0U && std::ferror(fds_[static_cast<size_t>(fd)]) != 0) {
        return -1;
    }
    return static_cast<i32>(n);
}

i32 SdlFileSystem::seek(int fd, i32 offset, int whence)
{
    if (fd < 0 || static_cast<size_t>(fd) >= fds_.size() || fds_[static_cast<size_t>(fd)] == nullptr) {
        return -1;
    }
    int std_whence = SEEK_SET;
    if (whence == 1) {
        std_whence = SEEK_CUR;
    } else if (whence == 2) {
        std_whence = SEEK_END;
    }
    std::FILE *fp = fds_[static_cast<size_t>(fd)];
    if (std::fseek(fp, static_cast<long>(offset), std_whence) != 0) {
        return -1;
    }
    const long pos = std::ftell(fp);
    return (pos < 0L) ? -1 : static_cast<i32>(pos);
}

i32 SdlFileSystem::size(int fd)
{
    if (fd < 0 || static_cast<size_t>(fd) >= fds_.size() || fds_[static_cast<size_t>(fd)] == nullptr) {
        return -1;
    }
    std::FILE *fp = fds_[static_cast<size_t>(fd)];
    const long cur = std::ftell(fp);
    if (cur < 0L) {
        return -1;
    }
    if (std::fseek(fp, 0L, SEEK_END) != 0) {
        return -1;
    }
    const long end = std::ftell(fp);
    (void)std::fseek(fp, cur, SEEK_SET);
    return (end < 0L) ? -1 : static_cast<i32>(end);
}

void SdlFileSystem::close(int fd)
{
    if (fd < 0 || static_cast<size_t>(fd) >= fds_.size()) {
        return;
    }
    if (fds_[static_cast<size_t>(fd)] != nullptr) {
        std::fclose(fds_[static_cast<size_t>(fd)]);
        fds_[static_cast<size_t>(fd)] = nullptr;
    }
}

bool SdlFileSystem::remove(const char *path)
{
    fs::path resolved;
    if (!resolve_write_path(path, resolved)) {
        return false;
    }
    std::error_code ec;
    return fs::remove(resolved, ec);
}

bool SdlFileSystem::mkdir(const char *path)
{
    fs::path resolved;
    if (!resolve_write_path(path, resolved)) {
        return false;
    }
    std::error_code ec;
    if (fs::is_directory(resolved, ec)) {
        return true;
    }
    return fs::create_directories(resolved, ec);
}

bool SdlFileSystem::getcwd(char *buf, u32 size)
{
    if (buf == nullptr || size < 2U) {
        return false;
    }
    /* Return virtual root "." so AppBootstrap::setup_dirs() forms ".\\strong.sav\\"
     * safely within fixed 80/128-byte EngineConfig path buffers regardless of OS path length. */
    buf[0] = '.';
    buf[1] = '\0';
    return true;
}

} // namespace stronghold
