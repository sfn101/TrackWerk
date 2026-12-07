#include "ui/bundled_content.h"

#include "ui/filesystem.h"

#include <sstream>
#include <vector>

namespace pt::ui {

namespace {

// "Projects/Demos/NAME.ptp" or "Projects/Demos/Song/NAME.wav" → top, one or two folders, the file name;
// false for anything else, so a damaged manifest can never write outside the two data folders.
bool split(const std::string& rel, std::string& top, std::vector<std::string>& folders, std::string& name) {
    std::vector<std::string> parts;
    size_t from = 0;
    for (size_t at; (at = rel.find('/', from)) != std::string::npos; from = at + 1) parts.push_back(rel.substr(from, at - from));
    parts.push_back(rel.substr(from));
    if (parts.size() < 3 || parts.size() > 4) return false;
    auto plain = [](const std::string& x) {
        return !x.empty() && x != "." && x != ".." && x.find('\\') == std::string::npos && x.find(':') == std::string::npos;
    };
    for (const auto& x : parts)
        if (!plain(x)) return false;
    top = parts.front();
    name = parts.back();
    folders.assign(parts.begin() + 1, parts.end() - 1);
    return top == "Projects" || top == "Samples";
}

}  // namespace

int seed_bundled_content(FileSystem& fs, int& seenVersion,
                         const std::function<bool(const std::string&, std::string&)>& read) {
    std::string manifest;
    if (!read("MANIFEST.txt", manifest)) return 0;
    std::istringstream lines(manifest);
    std::string line;
    int version = 0;
    if (!std::getline(lines, line) || line.rfind("version ", 0) != 0) return 0;
    try { version = std::stoi(line.substr(8)); } catch (...) { return 0; }
    if (version <= seenVersion) return 0;

    int written = 0;
    bool complete = true;   // a refused folder or write (no storage granted yet) retries next time
    while (std::getline(lines, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string top, name;
        std::vector<std::string> folders;
        if (line.empty() || !split(line, top, folders, name)) continue;
        std::string dir = top == "Projects" ? fs.projects_directory() : fs.samples_directory();
        bool ok = true;
        for (const auto& folder : folders) {
            const std::string next = dir + "/" + folder;
            if (!fs.is_directory(next) && fs.create_folder(dir, folder).empty()) { ok = false; break; }   // "" also when it exists
            dir = next;
        }
        if (!ok) { complete = false; continue; }
        const std::string target = dir + "/" + name;
        if (fs.file_exists(target)) continue;   // never over the user's file
        std::string bytes;
        if (read(line, bytes) && fs.write_bytes(target, bytes.data(), bytes.size())) ++written;
        else complete = false;
    }
    if (complete) seenVersion = version;
    return written;
}

}  // namespace pt::ui
