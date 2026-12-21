#include "roms_import.h"

#include <cstring>
#include <filesystem>
#include <fstream>

#define STB_IMAGE_IMPLEMENTATION   // only its zlib inflate is used (the app's own copy is in the shell, not in pt-ui)
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "vendor/stb_image/stb_image.h"

#include "studio/folder_synth.h"
#include "studio/rom_set.h"

namespace fs = std::filesystem;

namespace lab {
namespace {

constexpr uintmax_t kMaxFile = 2u << 20;          // the biggest ROM file any loader reads
constexpr size_t kMaxFiles = 256, kMaxEntries = 8192;
constexpr size_t kMaxTotal = 64u << 20;

struct Pool {
    std::vector<studio::RomCandidate> files;
    size_t total = 0;
    int ignored = 0;
    std::vector<std::string> notes;
    bool add(std::string name, std::vector<uint8_t> data) {
        if (files.size() >= kMaxFiles || total + data.size() > kMaxTotal) { notes.push_back("too many files: stopped at " + name); return false; }
        total += data.size();
        files.push_back({std::move(name), std::move(data)});
        return true;
    }
};

uint32_t le16(const uint8_t* p) { return p[0] | p[1] << 8; }
uint32_t le32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; }

std::string base_name(const std::string& n) {
    const size_t k = n.find_last_of("/\\");
    return k == std::string::npos ? n : n.substr(k + 1);
}

void read_zip(const fs::path& zip, Pool& pool) {
    std::ifstream f(zip, std::ios::binary);
    std::error_code ec;
    const uintmax_t size = fs::file_size(zip, ec);
    const std::string label = zip.filename().u8string();
    if (!f || ec || size < 22) { pool.notes.push_back(label + ": cannot read"); return; }
    auto read_at = [&](uintmax_t off, size_t n, std::vector<uint8_t>& out) {
        if (off > size || n > size - off) return false;
        out.resize(n);
        f.clear();
        f.seekg(static_cast<std::streamoff>(off));
        f.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(n));
        return static_cast<size_t>(f.gcount()) == n;
    };
    std::vector<uint8_t> tail;
    const size_t tn = static_cast<size_t>(std::min<uintmax_t>(size, 22 + 65535));
    if (!read_at(size - tn, tn, tail)) { pool.notes.push_back(label + ": cannot read"); return; }
    size_t e = std::string::npos;
    for (size_t i = tn - 22 + 1; i-- > 0;)
        if (le32(&tail[i]) == 0x06054b50) { e = i; break; }
    if (e == std::string::npos) { pool.notes.push_back(label + ": not a zip file"); return; }
    const uint32_t entries = le16(&tail[e + 10]), cdSize = le32(&tail[e + 12]), cdOff = le32(&tail[e + 16]);
    if (entries == 0xFFFF || cdSize == 0xFFFFFFFFu || cdOff == 0xFFFFFFFFu || entries > kMaxEntries || cdSize > (8u << 20)) {
        pool.notes.push_back(label + ": zip64 or too many entries, not supported");
        return;
    }
    std::vector<uint8_t> cd;
    if (!read_at(cdOff, cdSize, cd)) { pool.notes.push_back(label + ": damaged zip"); return; }
    size_t p = 0;
    for (uint32_t k = 0; k < entries; ++k) {
        if (cd.size() - p < 46 || le32(&cd[p]) != 0x02014b50) break;
        const uint32_t flags = le16(&cd[p + 8]), method = le16(&cd[p + 10]), comp = le32(&cd[p + 20]), unc = le32(&cd[p + 24]);
        const uint32_t nl = le16(&cd[p + 28]), xl = le16(&cd[p + 30]), cl = le16(&cd[p + 32]), lho = le32(&cd[p + 42]);
        if (cd.size() - p - 46 < size_t(nl) + xl + cl) break;
        const std::string name(reinterpret_cast<const char*>(&cd[p + 46]), nl);
        p += 46 + size_t(nl) + xl + cl;
        const std::string bare = base_name(name);
        if (bare.empty() || unc == 0 || unc > kMaxFile || comp > kMaxFile) { if (!bare.empty()) ++pool.ignored; continue; }
        if ((flags & 1) || (method != 0 && method != 8)) { pool.notes.push_back(name + ": encrypted or unsupported compression, skipped"); continue; }
        std::vector<uint8_t> lh, raw;
        if (!read_at(lho, 30, lh) || le32(lh.data()) != 0x04034b50) continue;
        const uintmax_t dataOff = uintmax_t(lho) + 30 + le16(&lh[26]) + le16(&lh[28]);
        if (!read_at(dataOff, comp, raw)) continue;
        std::vector<uint8_t> out;
        if (method == 0) {
            if (comp != unc) continue;
            out = std::move(raw);
        } else {
            out.resize(unc);
            // A fixed output buffer: a zip that inflates past its declared size fails instead of growing.
            const int n = stbi_zlib_decode_noheader_buffer(reinterpret_cast<char*>(out.data()), static_cast<int>(unc),
                                                           reinterpret_cast<const char*>(raw.data()), static_cast<int>(comp));
            if (n != static_cast<int>(unc)) { pool.notes.push_back(name + ": damaged, skipped"); continue; }
        }
        if (!pool.add(bare, std::move(out))) return;
    }
}

void read_path(const fs::path& p, int depth, Pool& pool) {
    std::error_code ec;
    if (fs::is_directory(p, ec)) {
        if (depth > 3) return;
        for (fs::directory_iterator it(p, ec), end; !ec && it != end; it.increment(ec)) read_path(it->path(), depth + 1, pool);
        return;
    }
    if (!fs::is_regular_file(p, ec)) return;
    std::string ext = studio::rom::lower(p.extension().u8string());
    if (ext == ".zip") { read_zip(p, pool); return; }
    std::vector<uint8_t> d;
    if (studio::rom::read(p, d, 1, kMaxFile)) pool.add(p.filename().u8string(), std::move(d));
    else ++pool.ignored;
}

bool same_bytes(const fs::path& p, const std::vector<uint8_t>& d) {
    std::vector<uint8_t> have;
    return studio::rom::read(p, have, d.size(), d.size()) && have == d;
}

}  // namespace

RomImport import_roms(const std::vector<std::string>& sources, const std::string& root) {
    RomImport r;
    Pool pool;
    for (const std::string& s : sources) read_path(fs::u8path(s), 0, pool);
    r.notes = pool.notes;
    if (pool.files.empty()) { r.error = "no files found to read"; return r; }
    std::vector<char> used(pool.files.size(), 0);
    for (int i = 0; i < studio::folder_built_count(); ++i) {
        const auto* fi = studio::folder_synth(studio::folder_built_model(i));
        if (!fi || !fi->rom || !fi->rom->recognise) continue;
        std::vector<char> keep(pool.files.size(), 0);
        fi->rom->recognise(pool.files, keep);
        const fs::path dir = studio::rom::path(root + "/" + fi->rom->folder);
        std::error_code ec;
        fs::create_directories(dir, ec);
        for (size_t k = 0; k < keep.size(); ++k) {
            if (!keep[k]) continue;
            used[k] = 1;
            const std::string& name = pool.files[k].name;
            const auto& data = pool.files[k].data;
            // The name comes from the source: only a plain file name is used, never a path.
            if (name.empty() || name == "." || name == ".." || name.find_first_of("<>:\"|?*/\\") != std::string::npos) {
                r.notes.push_back(name + ": unusable file name, skipped");
                continue;
            }
            fs::path to = dir / fs::u8path(name);
            if (fs::exists(to, ec)) {
                if (same_bytes(to, data)) { ++r.present; continue; }
                const fs::path stem = to.stem(), ext = to.extension();   // another file of that name is the user's: keep both
                for (int n = 2; n < 100 && fs::exists(to, ec); ++n) to = dir / (stem.u8string() + "-" + std::to_string(n) + ext.u8string());
            }
            std::ofstream o(to, std::ios::binary);
            o.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
            o.close();
            if (!o) { r.notes.push_back(name + ": could not write it to " + fi->rom->folder); fs::remove(to, ec); continue; }
            ++r.copied;
            r.notes.push_back(std::string(fi->rom->folder) + ": copied " + to.filename().u8string());
        }
    }
    for (char u : used) if (!u) ++r.ignored;
    r.ignored += pool.ignored;
    return r;
}

}  // namespace lab
