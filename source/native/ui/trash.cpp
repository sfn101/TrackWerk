#include "ui/trash.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace pt::ui {
namespace {

constexpr const char* TRASH = ".trash";
constexpr int64_t     KEEP_SECONDS = 30 * 24 * 60 * 60;
// A handheld with no clock stamps 1970: such an item's age is unknown, so it is never purged.
constexpr int64_t     CLOCK_SET = 1735689600;   // 2025-01-01

std::string leaf_of(const std::string& path) { return path.substr(path.find_last_of("/\\") + 1); }

std::string trash_directory(FileSystem& fs) { return fs.make_app_folder(TRASH); }

// A `from` file is read off disk: a relative path with plain components only.
bool safe_relative(const std::string& rel) {
    if (rel.empty() || rel.find(':') != std::string::npos || rel.find('\\') != std::string::npos) return false;
    for (size_t at = 0;;) {
        const size_t slash = rel.find('/', at);
        const std::string part = rel.substr(at, slash == std::string::npos ? std::string::npos : slash - at);
        if (part.empty() || part == "." || part == "..") return false;
        if (slash == std::string::npos) return true;
        at = slash + 1;
    }
}

}  // namespace

std::string compare_path(std::string path) {
    for (char& c : path) {
        if (c == '\\') c = '/';
#if defined(_WIN32)
        else c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
#endif
    }
    while (!path.empty() && path.back() == '/') path.pop_back();
    return path;
}

bool path_inside(const std::string& root, const std::string& path) {
    const std::string r = compare_path(root), p = compare_path(path);
    if (r.empty() || p.size() <= r.size() + 1 || p.compare(0, r.size(), r) != 0 || p[r.size()] != '/') return false;
    return safe_relative(p.substr(r.size() + 1));
}

std::string home_directory(FileSystem& fs) { return fs.parent_path(trash_directory(fs)); }

std::string size_label(int64_t bytes) {
    char out[32];
    if (bytes >= 1024 * 1024)
        std::snprintf(out, sizeof(out), "%lld MB", static_cast<long long>((bytes + 512 * 1024) / (1024 * 1024)));
    else
        std::snprintf(out, sizeof(out), "%lld KB", static_cast<long long>((bytes + 1023) / 1024));
    return out;
}

std::vector<FileInfo> walk_files(FileSystem& fs, const std::string& folder, int depth) {
    std::vector<FileInfo> out;
    if (depth <= 0) return out;   // a link that loops
    for (const FileInfo& e : fs.list_files(folder)) {
        if (e.isAction || e.isRoot) continue;
        if (!e.isDirectory) { out.push_back(e); continue; }
        const std::vector<FileInfo> below = walk_files(fs, e.path, depth - 1);
        out.insert(out.end(), below.begin(), below.end());
    }
    return out;
}

bool trash_takes(FileSystem& fs, const std::string& path) {
    const std::string home = home_directory(fs);
    if (!path_inside(home, path)) return false;
    const std::string trash = trash_directory(fs);
    return compare_path(path) != compare_path(trash) && !path_inside(trash, path);
}

bool move_to_trash(FileSystem& fs, const std::string& path, int64_t now) {
    if (!trash_takes(fs, path) || !fs.file_exists(path)) return false;
    std::string rel = path.substr(compare_path(home_directory(fs)).size() + 1);
    for (char& c : rel)
        if (c == '\\') c = '/';
    while (!rel.empty() && rel.back() == '/') rel.pop_back();
    if (!safe_relative(rel)) return false;

    const std::string trash = trash_directory(fs);
    std::string name;
    for (int n = 1; n < 100000 && name.empty(); ++n) {
        const std::string candidate = std::to_string(now) + "_" + std::to_string(n);
        if (!fs.file_exists(trash + "/" + candidate)) name = candidate;
    }
    if (name.empty()) return false;

    const std::string item = fs.make_app_folder(std::string(TRASH) + "/" + name + "/item");
    const std::string batch = trash + "/" + name;
    const std::string target = item + "/" + leaf_of(rel);
    if (!fs.write_file(batch + "/from", rel)) { fs.delete_path(batch); return false; }
    if (fs.move_file(path, target)) return true;
    // ⚠️ A half-done move can leave the only whole copy in the batch: drop it only when nothing landed.
    if (!fs.file_exists(target)) fs.delete_path(batch);
    return false;
}

bool trash_or_delete(FileSystem& fs, const std::string& path, int64_t now) {
    return trash_takes(fs, path) ? move_to_trash(fs, path, now) : fs.delete_path(path);
}

std::vector<TrashItem> list_trash(FileSystem& fs) {
    std::vector<TrashItem> out;
    for (const FileInfo& batch : fs.list_files(trash_directory(fs))) {
        if (!batch.isDirectory) continue;
        TrashItem t;
        t.batch = batch.path;
        if (!fs.read_file(batch.path + "/from", t.rel) || !safe_relative(t.rel)) continue;
        t.path = batch.path + "/item/" + leaf_of(t.rel);
        if (!fs.file_exists(t.path)) continue;
        t.when = std::strtoll(batch.name.c_str(), nullptr, 10);
        if (fs.is_directory(t.path)) {
            for (const FileInfo& f : walk_files(fs, t.path)) { ++t.files; t.size += f.size; }
        } else {
            for (const FileInfo& f : fs.list_files(batch.path + "/item"))
                if (f.name == leaf_of(t.rel)) { t.files = 1; t.size = f.size; }
        }
        out.push_back(std::move(t));
    }
    std::sort(out.begin(), out.end(), [](const TrashItem& a, const TrashItem& b) {
        return a.when != b.when ? a.when > b.when : a.rel < b.rel;
    });
    return out;
}

std::string restore_trash(FileSystem& fs, const TrashItem& item) {
    if (!safe_relative(item.rel) || !path_inside(trash_directory(fs), item.path) || !fs.file_exists(item.path))
        return "";
    const size_t      slash  = item.rel.find_last_of('/');
    const std::string parent = slash == std::string::npos ? std::string() : item.rel.substr(0, slash);
    const std::string leaf   = leaf_of(item.rel);
    const std::string folder = parent.empty() ? home_directory(fs) : fs.make_app_folder(parent);
    const size_t      dot    = fs.is_directory(item.path) ? std::string::npos : leaf.find_last_of('.');
    const std::string stem   = dot == std::string::npos || dot == 0 ? leaf : leaf.substr(0, dot);
    const std::string ext    = dot == std::string::npos || dot == 0 ? "" : leaf.substr(dot);

    std::string target = folder + "/" + leaf;
    for (int n = 2; n < 100000 && fs.file_exists(target); ++n)
        target = folder + "/" + stem + "_" + std::to_string(n) + ext;
    if (fs.file_exists(target) || !fs.move_file(item.path, target)) return "";
    fs.delete_path(item.batch);   // only `from` and an empty folder are left
    return target;
}

bool delete_trash_item(FileSystem& fs, const TrashItem& item) {
    return path_inside(trash_directory(fs), item.batch) && fs.delete_path(item.batch);
}

int purge_trash(FileSystem& fs, int64_t now) {
    int gone = 0;
    for (const TrashItem& t : list_trash(fs))
        if (t.when >= CLOCK_SET && now - t.when > KEEP_SECONDS && delete_trash_item(fs, t)) gone += t.files;
    return gone;
}

}  // namespace pt::ui
