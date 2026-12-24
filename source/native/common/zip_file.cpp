#include "zip_file.h"

#include "byte_source.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

// Inflate comes from the vendored stb_image, static here: the shell's skin/image.cpp has its own copy.
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#elif defined(_MSC_VER)
#pragma warning(push, 0)
#pragma warning(disable : 4505)
#endif
#include "../vendor/stb_image/stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop)
#endif

namespace pt {
namespace {

struct File {
    std::FILE* f;
    File(const std::string& path, const char* mode) : f(pt_fopen(path.c_str(), mode)) {}
    ~File() { if (f) std::fclose(f); }
};

bool seek(std::FILE* f, uint64_t at, int whence = SEEK_SET) {
#ifdef _WIN32
    return _fseeki64(f, static_cast<int64_t>(at), whence) == 0;
#else
    return fseeko(f, static_cast<off_t>(at), whence) == 0;
#endif
}

int64_t tell(std::FILE* f) {
#ifdef _WIN32
    return _ftelli64(f);
#else
    return ftello(f);
#endif
}

bool read_at(std::FILE* f, uint64_t at, void* out, size_t n) {
    return seek(f, at) && std::fread(out, 1, n, f) == n;
}

uint32_t get16(const unsigned char* p) { return p[0] | (p[1] << 8); }
uint32_t get32(const unsigned char* p) { return get16(p) | (get16(p + 2) << 16); }
void put16(std::string& s, uint32_t v) { s += static_cast<char>(v & 0xFF); s += static_cast<char>((v >> 8) & 0xFF); }
void put32(std::string& s, uint32_t v) { put16(s, v & 0xFFFF); put16(s, v >> 16); }

uint32_t crc32_add(uint32_t crc, const void* data, size_t n) {
    static const std::vector<uint32_t> table = [] {
        std::vector<uint32_t> t(256);
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    const unsigned char* p = static_cast<const unsigned char*>(data);
    crc ^= 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) crc = table[(crc ^ p[i]) & 0xFF] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

// Safe to create under a folder on every platform we build for.
bool safe_name(const std::string& name) {
    if (name.empty() || name.size() > 512 || name.front() == '/') return false;
    for (size_t at = 0; at < name.size();) {
        size_t end = name.find('/', at);
        if (end == std::string::npos) end = name.size();
        const std::string part = name.substr(at, end - at);
        at = end + 1;
        // Catches "", "." and "..": Windows also drops a trailing dot or space.
        if (part.empty() || part.size() > 255 || part.back() == '.' || part.back() == ' ') return false;
        for (const char c : part)
            if (static_cast<unsigned char>(c) < 32 || std::strchr("<>:\"\\|?*", c)) return false;
        std::string stem = part.substr(0, part.find('.'));
        for (char& c : stem)
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        const bool port = stem.size() == 4 && (stem.compare(0, 3, "COM") == 0 || stem.compare(0, 3, "LPT") == 0) &&
                          stem[3] >= '0' && stem[3] <= '9';
        if (port || stem == "CON" || stem == "PRN" || stem == "AUX" || stem == "NUL") return false;
    }
    return true;
}

}  // namespace

std::string zip_list(const std::string& zip, std::vector<ZipEntry>& out, std::string* id) {
    out.clear();
    File file(zip, "rb");
    if (!file.f || !seek(file.f, 0, SEEK_END)) return "CANNOT READ";
    const int64_t length = tell(file.f);
    if (length < 22) return "NOT A ZIP";

    // The end record, behind at most a 64 KB comment.
    std::vector<unsigned char> tail(static_cast<size_t>(std::min<int64_t>(length, 65535 + 22)));
    if (!read_at(file.f, length - tail.size(), tail.data(), tail.size())) return "CANNOT READ";
    size_t end = tail.size() - 22;
    while (get32(&tail[end]) != 0x06054b50u) {
        if (end == 0) return "NOT A ZIP";
        --end;
    }
    const uint32_t count  = get16(&tail[end + 10]);
    const uint32_t cdSize = get32(&tail[end + 12]);
    const uint32_t cdAt   = get32(&tail[end + 16]);
    if (count == 0xFFFF || cdSize == 0xFFFFFFFFu || cdAt == 0xFFFFFFFFu) return "TOO BIG";
    if (count > ZIP_MAX_ENTRIES) return "TOO MANY FILES";
    if (cdSize > (16u << 20) || static_cast<uint64_t>(cdAt) + cdSize > static_cast<uint64_t>(length))
        return "DAMAGED";

    std::vector<unsigned char> cd(cdSize);
    if (cdSize && !read_at(file.f, cdAt, cd.data(), cdSize)) return "CANNOT READ";

    uint64_t total = 0;
    size_t   at    = 0;
    for (uint32_t i = 0; i < count; ++i) {
        if (at + 46 > cd.size() || get32(&cd[at]) != 0x02014b50u) return "DAMAGED";
        const unsigned char* r = &cd[at];
        const uint32_t nameLen = get16(r + 28);
        const size_t   next    = at + 46 + nameLen + get16(r + 30) + get16(r + 32);
        if (next > cd.size()) return "DAMAGED";

        ZipEntry e;
        e.method = static_cast<uint16_t>(get16(r + 10));
        e.crc    = get32(r + 16);
        e.packed = get32(r + 20);
        e.size   = get32(r + 24);
        e.offset = get32(r + 42);
        e.name.assign(reinterpret_cast<const char*>(r + 46), nameLen);
        std::replace(e.name.begin(), e.name.end(), '\\', '/');
        at = next;

        if (get16(r + 8) & 1) return "ENCRYPTED";
        const bool folder = !e.name.empty() && e.name.back() == '/';
        if (!safe_name(folder ? e.name.substr(0, e.name.size() - 1) : e.name)) return "BAD FILE NAME";
        if (e.packed == 0xFFFFFFFFu || e.size == 0xFFFFFFFFu) return "TOO BIG";
        if (folder) continue;
        if (e.method != 0 && e.method != 8) return "UNKNOWN COMPRESSION";
        if (e.method == 0 && e.packed != e.size) return "DAMAGED";
        if (e.size > static_cast<uint64_t>(e.packed) * ZIP_MAX_RATIO) return "UNPACKS TOO BIG";
        if (e.method == 8 && (e.size > ZIP_MAX_DEFLATED || e.packed > ZIP_MAX_DEFLATED)) return "TOO BIG";
        total += e.size;
        if (total > ZIP_MAX_UNPACKED) return "TOO BIG";
        out.push_back(std::move(e));
    }

    if (id) {   // FNV-1a
        uint64_t h = 1469598103934665603ull ^ static_cast<uint64_t>(length);
        for (const unsigned char c : cd) h = (h ^ c) * 1099511628211ull;
        char text[17];
        std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(h));
        *id = text;
    }
    return std::string();
}

std::string zip_unpack(const std::string& zip, const std::vector<ZipEntry>& entries, const std::string& destSub,
                       const ZipMakeDir& makeDir, const ZipProgress& progress) {
    File in(zip, "rb");
    if (!in.f) return "CANNOT READ";

    uint64_t total = 0, done = 0;
    for (const ZipEntry& e : entries) total += e.size;

    std::vector<unsigned char> buf(256 * 1024);
    for (const ZipEntry& e : entries) {
        unsigned char local[30];
        if (!read_at(in.f, e.offset, local, sizeof local) || get32(local) != 0x04034b50u) return "DAMAGED";
        const uint64_t data = static_cast<uint64_t>(e.offset) + 30 + get16(local + 26) + get16(local + 28);

        const size_t slash = e.name.find_last_of('/');
        const std::string dir = makeDir(slash == std::string::npos ? destSub : destSub + "/" + e.name.substr(0, slash));
        if (dir.empty()) return "CANNOT WRITE";
        File out(dir + "/" + e.name.substr(slash + 1), "wb");   // npos + 1 is 0: the whole name
        if (!out.f) return "CANNOT WRITE";

        uint32_t crc = 0;
        const auto write = [&](const unsigned char* p, size_t n) {
            crc = crc32_add(crc, p, n);
            done += n;
            return std::fwrite(p, 1, n, out.f) == n;
        };
        const auto tick = [&] { return !progress || progress(total ? static_cast<float>(done) / total : 1.0f); };

        if (!seek(in.f, data)) return "DAMAGED";
        if (e.method == 0) {
            for (uint32_t left = e.size; left > 0;) {
                const size_t n = std::min<size_t>(left, buf.size());
                if (std::fread(buf.data(), 1, n, in.f) != n) return "DAMAGED";
                if (!write(buf.data(), n)) return "CANNOT WRITE";
                left -= static_cast<uint32_t>(n);
                if (!tick()) return "CANCELLED";
            }
        } else {
            std::vector<char> packed(e.packed), plain(e.size);
            if (std::fread(packed.data(), 1, packed.size(), in.f) != packed.size()) return "DAMAGED";
            // The output buffer is exactly the declared size: more than that is an error, not a write.
            if (e.size &&
                stbi_zlib_decode_noheader_buffer(plain.data(), static_cast<int>(plain.size()), packed.data(),
                                                 static_cast<int>(packed.size())) != static_cast<int>(e.size))
                return "DAMAGED";
            if (!write(reinterpret_cast<const unsigned char*>(plain.data()), plain.size())) return "CANNOT WRITE";
            if (!tick()) return "CANCELLED";
        }
        if (crc != e.crc) return "DAMAGED";
        const bool flushed = std::fclose(out.f) == 0;   // a full card shows up here
        out.f = nullptr;
        if (!flushed) return "CANNOT WRITE";
    }
    return std::string();
}

bool zip_write(const std::string& zip, const std::vector<ZipSource>& files, const ZipProgress& progress) {
    if (files.size() > static_cast<size_t>(ZIP_MAX_ENTRIES)) return false;
    uint64_t total = 0, done = 0;
    for (const ZipSource& s : files) {
        File in(s.path, "rb");
        if (!in.f || !seek(in.f, 0, SEEK_END)) return false;
        total += static_cast<uint64_t>(tell(in.f));
    }
    if (total > ZIP_MAX_UNPACKED) return false;   // LOAD would refuse it

    const std::string tmp = zip + ".tmp";
    bool ok = true;
    {
        File out(tmp, "wb");
        if (!out.f) return false;
        const auto write = [&](const void* p, size_t n) { ok = ok && std::fwrite(p, 1, n, out.f) == n; };

        std::string directory;
        std::vector<char> buf(256 * 1024);
        for (const ZipSource& s : files) {
            File in(s.path, "rb");
            if (!in.f) { ok = false; break; }
            const uint32_t at = static_cast<uint32_t>(tell(out.f));
            // version 20, UTF-8 names, stored, 1980-01-01; CRC and sizes are patched after the data.
            std::string head;
            put32(head, 0x04034b50u); put16(head, 20); put16(head, 0x800); put16(head, 0);
            put16(head, 0); put16(head, 0x21);
            put32(head, 0); put32(head, 0); put32(head, 0);
            put16(head, static_cast<uint32_t>(s.name.size())); put16(head, 0);
            head += s.name;
            write(head.data(), head.size());

            uint32_t crc = 0, size = 0;
            for (;;) {
                const size_t n = std::fread(buf.data(), 1, buf.size(), in.f);
                if (n == 0) break;
                crc = crc32_add(crc, buf.data(), n);
                size += static_cast<uint32_t>(n);
                done += n;
                write(buf.data(), n);
                if (progress && total && !progress(static_cast<float>(done) / total)) ok = false;
                if (!ok) break;
            }
            ok = ok && !std::ferror(in.f);

            std::string patch;
            put32(patch, crc); put32(patch, size); put32(patch, size);
            const int64_t end = tell(out.f);
            ok = ok && seek(out.f, at + 14);
            write(patch.data(), patch.size());
            ok = ok && seek(out.f, static_cast<uint64_t>(end));

            put32(directory, 0x02014b50u); put16(directory, 20); put16(directory, 20); put16(directory, 0x800);
            put16(directory, 0); put16(directory, 0); put16(directory, 0x21);
            directory += patch;
            put16(directory, static_cast<uint32_t>(s.name.size()));
            put16(directory, 0); put16(directory, 0); put16(directory, 0); put16(directory, 0);
            put32(directory, 0);
            put32(directory, at);
            directory += s.name;
            if (!ok) break;
        }

        const uint32_t cdAt = static_cast<uint32_t>(tell(out.f));
        write(directory.data(), directory.size());
        std::string end;
        put32(end, 0x06054b50u); put16(end, 0); put16(end, 0);
        put16(end, static_cast<uint32_t>(files.size())); put16(end, static_cast<uint32_t>(files.size()));
        put32(end, static_cast<uint32_t>(directory.size())); put32(end, cdAt); put16(end, 0);
        write(end.data(), end.size());

        const bool flushed = std::fclose(out.f) == 0;
        out.f = nullptr;
        ok = ok && flushed;
    }
    if (ok) ok = pt_rename(tmp.c_str(), zip.c_str()) == 0;
    if (!ok) pt_remove(tmp.c_str());
    return ok;
}

}  // namespace pt
