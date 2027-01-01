#pragma once
#include <QtGlobal>
#include <QByteArray>
#if defined(__GLIBC__)
#include <malloc.h>
#endif

// glibc can raise its mmap threshold after freeing a large buffer. Parallel
// decoders then leave scratch space in each worker's heap. These switches
// are process-wide. Only the GUI thread changes them, before starting work.
namespace DecoderMemory {
enum class Work { RasterGrid, Video, FrameCopies };
inline int copyPlayers = 0;
inline Work requested = Work::FrameCopies;

inline void update() {
#if defined(__GLIBC__)
    static const bool custom = qgetenv("GLIBC_TUNABLES").contains("glibc.malloc.") ||
                               qEnvironmentVariableIsSet("MALLOC_MMAP_THRESHOLD_") ||
                               qEnvironmentVariableIsSet("MALLOC_MMAP_MAX_") ||
                               qEnvironmentVariableIsSet("MALLOC_TRIM_THRESHOLD_") ||
                               qEnvironmentVariableIsSet("MALLOC_TOP_PAD_");
    if (custom)
        return;
    // Leave the adaptive allocator alone for automatic playback. If Portiko
    // already changed the cutoff, allow reuse of full-size frame copies.
    // Mapping every frame separately makes 4K copy-back expensive.
    static Work current = Work::FrameCopies;
    const auto work = copyPlayers ? Work::FrameCopies : requested;
    if (current == work)
        return;
    constexpr int MiB = 1024 * 1024;
    const bool copies = work == Work::FrameCopies;
    const int threshold = copies ? 32 * MiB : work == Work::Video ? MiB : MiB / 4;
    if (mallopt(M_MMAP_THRESHOLD, threshold)) {
        mallopt(M_TRIM_THRESHOLD, copies ? 32 * MiB : 128 * 1024);
        current = work;
    }
#endif
}

inline void prepare(Work work) {
    requested = work;
    update();
}

// A thumbnail in a second pane must not change policy mid-playback.
// Restore the last requested cutoff when the last copy-back player exits.
struct FrameCopies {
    FrameCopies() {
        ++copyPlayers;
        update();
    }
    FrameCopies(const FrameCopies &) = delete;
    FrameCopies &operator=(const FrameCopies &) = delete;
    ~FrameCopies() {
        --copyPlayers;
        update();
    }
};
} // namespace DecoderMemory
