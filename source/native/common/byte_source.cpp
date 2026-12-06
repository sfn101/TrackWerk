// Native 32-bit opens must accept large seekable WAVs too; FILE remains opaque.
#if !defined(_WIN32) && !defined(_FILE_OFFSET_BITS)
#define _FILE_OFFSET_BITS 64
#endif
#include "byte_source.h"

#include <cstring>

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>  // OpenProcess
#include <io.h>       // _fdopen, _close
#else
#include <cerrno>
#include <signal.h>   // kill
#include <unistd.h>   // close
#endif

namespace {

// Written once at boot, before any file is opened; never read from the audio thread.
PtFileHooks g_hooks;

FILE* fdopen_portable(int fd, const char* mode) {
#if defined(_WIN32)
    return _fdopen(fd, mode);
#else
    return fdopen(fd, mode);
#endif
}

void close_portable(int fd) {
#if defined(_WIN32)
    _close(fd);
#else
    close(fd);
#endif
}

}  // namespace

void pt_set_file_hooks(const PtFileHooks& hooks) { g_hooks = hooks; }

const PtFileHooks& pt_file_hooks() { return g_hooks; }

bool pt_path_is_uri(const char* path) {
    if (!path) return false;
    // RFC 3986: scheme = ALPHA *( ALPHA / DIGIT / "+" / "-" / "." ), then "://".
    if (!((path[0] >= 'a' && path[0] <= 'z') || (path[0] >= 'A' && path[0] <= 'Z'))) return false;
    size_t i = 1;
    for (; path[i]; i++) {
        const char c = path[i];
        const bool schemeChar = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                                (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.';
        if (!schemeChar) break;
    }
    return i >= 1 && std::strncmp(path + i, "://", 3) == 0;
}

FILE* pt_fopen(const char* path, const char* mode) {
    if (!path || !*path || !mode) return nullptr;
    if (!pt_path_is_uri(path)) return std::fopen(path, mode);

    if (!g_hooks.open) return nullptr;
    const int fd = g_hooks.open(path, mode);
    if (fd < 0) return nullptr;

    FILE* f = fdopen_portable(fd, mode);
    // The hook has let go of the descriptor, so a failed fdopen must close it here.
    if (!f) close_portable(fd);
    return f;
}

bool pt_read_file(const char* path, std::string& out) {
    FILE* f = pt_fopen(path, "rb");
    if (!f) return false;

    out.clear();
    char buf[64 * 1024];
    size_t got;
    while ((got = std::fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, got);

    // ⚠️ `ferror`, not the byte count: a short read and the end look alike, and a truncated project
    // must not parse as far as it got.
    const bool ok = std::ferror(f) == 0;
    std::fclose(f);
    if (!ok) out.clear();
    return ok;
}

int pt_remove(const char* path) {
    if (!path || !*path) return -1;
    if (!pt_path_is_uri(path)) return std::remove(path);
    if (!g_hooks.remove) return -1;
    return g_hooks.remove(path);
}

int pt_rename(const char* from, const char* to) {
    if (!from || !*from || !to || !*to) return -1;

    const bool fromUri = pt_path_is_uri(from);
    const bool toUri   = pt_path_is_uri(to);
    if (!fromUri && !toUri) {
#if defined(_WIN32)
        // Windows' rename refuses a taken name; this replaces it, and a failure leaves `to` as it was.
        return MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) ? 0 : -1;
#else
        return std::rename(from, to);   // POSIX replaces a taken name in one step
#endif
    }

    // Both callers rename `<path>.tmp` onto `<path>`; a mixed pair is a bug somewhere, not a copy.
    if (fromUri != toUri) return -1;
    if (!g_hooks.rename) return -1;
    return g_hooks.rename(from, to);
}

bool pt_seek64(FILE* f, int64_t pos) {
    if (!f || pos < 0) return false;
#if defined(_WIN32)
    return _fseeki64(f, pos, SEEK_SET) == 0;
#else
    return fseeko(f, static_cast<off_t>(pos), SEEK_SET) == 0;
#endif
}

bool pt_process_gone(long pid) {
#if defined(_WIN32)
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
    if (h) { CloseHandle(h); return false; }                  // alive (or its exit not yet reaped)
    return GetLastError() == ERROR_INVALID_PARAMETER;          // no such process; access denied = alive
#else
    return ::kill(static_cast<pid_t>(pid), 0) != 0 && errno == ESRCH;
#endif
}

int64_t pt_file_size64(FILE* f) {
    if (!f) return -1;
#if defined(_WIN32)
    return _fseeki64(f, 0, SEEK_END) == 0 ? _ftelli64(f) : -1;
#else
    return fseeko(f, 0, SEEK_END) == 0 ? static_cast<int64_t>(ftello(f)) : -1;
#endif
}
