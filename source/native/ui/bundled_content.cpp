#include "ui/bundled_content.h"

#include "ui/filesystem.h"

#include <sstream>

namespace pt::ui {

namespace {

// "Projects/Demos/NAME.ptp" → ("Projects", "Demos", "NAME.ptp"); false for anything else, so a damaged
// manifest can never write outside the two data folders.
bool split(const std::string& rel, std::string& top, std::string& folder, std::string& name) {
    const size_t a = rel.find('/');
    const size_t b = a == std::string::npos ? std::string::npos : rel.find('/', a + 1);
    if (b == std::string::npos || rel.find('/', b + 1) != std::string::npos) return false;
    top = rel.substr(0, a);
    folder = rel.substr(a + 1, b - a - 1);
    name = rel.substr(b + 1);
    auto plain = [](const std::string& s) {
        return !s.empty() && s != "." && s != ".." && s.find('\\') == std::string::npos && s.find(':') == std::string::npos;
    };
    return (top == "Projects" || top == "Samples") && plain(folder) && plain(name);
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
    while (std::getline(lines, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string top, folder, name;
        if (line.empty() || !split(line, top, folder, name)) continue;
        const std::string parent = top == "Projects" ? fs.projects_directory() : fs.samples_directory();
        const std::string dir = parent + "/" + folder;
        if (!fs.is_directory(dir) && fs.create_folder(parent, folder).empty()) continue;   // "" also when it exists
        const std::string target = dir + "/" + name;
        if (fs.file_exists(target)) continue;   // never over the user's file
        std::string bytes;
        if (read(line, bytes) && fs.write_bytes(target, bytes.data(), bytes.size())) ++written;
    }
    seenVersion = version;
    return written;
}

}  // namespace pt::ui
