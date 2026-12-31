#pragma once

#include "AmigaCompat.hpp"
#include <new>

namespace mcx {

// Lightweight dynamic array without libstdc++ bloat
template <typename T>
class Vec {
public:
    Vec() : data_(nullptr), size_(0), cap_(0) {}
    ~Vec() { Clear(); if (data_) free(data_); }

    Vec(const Vec&) = delete;
    Vec& operator=(const Vec&) = delete;

    void Clear() {
        for (size_t i = 0; i < size_; ++i) data_[i].~T();
        size_ = 0;
    }

    bool Reserve(size_t newCap) {
        if (newCap <= cap_) return true;
        size_t allocCap = (cap_ == 0) ? 16 : cap_;
        while (allocCap < newCap) allocCap *= 2;
        T* mem = static_cast<T*>(realloc(data_, allocCap * sizeof(T)));
        if (!mem) return false;
        data_ = mem;
        cap_ = allocCap;
        return true;
    }

    bool PushBack(const T& item) {
        if (!Reserve(size_ + 1)) return false;
        new (&data_[size_]) T(item);
        ++size_;
        return true;
    }

    void Erase(size_t idx) {
        if (idx >= size_) return;
        data_[idx].~T();
        for (size_t i = idx; i + 1 < size_; ++i) {
            new (&data_[i]) T(data_[i + 1]);
            data_[i + 1].~T();
        }
        --size_;
    }

    size_t Size() const { return size_; }
    bool Empty() const { return size_ == 0; }
    T& operator[](size_t i) { return data_[i]; }
    const T& operator[](size_t i) const { return data_[i]; }
    T* Data() { return data_; }
    const T* Data() const { return data_; }

private:
    T* data_;
    size_t size_;
    size_t cap_;
};

enum class EntryKind : uint8_t {
    Parent = 0,
    Volume,
    Directory,
    Executable,
    Archive,
    Text,
    Regular
};

struct FileEntry {
    char name[112];
    uint32_t size;
    LONG protection;
    struct DateStamp date;
    bool isDir;
    bool isParent;
    bool isVolume;
    bool selected;
    bool sizeCalculated;
    EntryKind kind;

    const char* Extension() const {
        if (isDir || isParent || isVolume) return "";
        const char* dot = strrchr(name, '.');
        return (dot && dot != name) ? (dot + 1) : "";
    }
};

enum class SortMode : uint8_t {
    Name = 0,
    Extension,
    Size,
    Date
};

enum class PanelViewMode : uint8_t {
    Normal = 0,
    Info,
    QuickView
};

struct PanelState {
    char path[512];
    Vec<FileEntry> entries;
    int cursor;
    int scroll;
    SortMode sortMode;
    bool sortAsc;
    bool diskUsageMode;
    bool briefMode;
    bool hideInfoFiles;
    PanelViewMode viewMode;
    char filterMask[64];

    // Volume stats cache
    char volumeName[64];
    uint32_t volumeTotalBytes;
    uint32_t volumeFreeBytes;
    bool hasVolumeInfo;

    // FTP VFS state
    bool ftpActive;
    char ftpHost[128];
    uint16_t ftpPort;
    char ftpUser[64];
    char ftpPass[64];
    char ftpPath[256];
    char ftpReturnPath[512];

    // LHA VFS state
    bool lhaActive;
    char lhaArchivePath[512];
    char lhaReturnPath[512];
    char lhaSubPath[256];

    void Init(const char* initialPath) {
        SafeCopy(path, sizeof(path), initialPath);
        cursor = 0;
        scroll = 0;
        sortMode = SortMode::Name;
        sortAsc = true;
        diskUsageMode = false;
        briefMode = false;
        hideInfoFiles = false;
        viewMode = PanelViewMode::Normal;
        SafeCopy(filterMask, sizeof(filterMask), "*");
        volumeName[0] = '\0';
        volumeTotalBytes = 0;
        volumeFreeBytes = 0;
        hasVolumeInfo = false;
        ftpActive = false;
        ftpHost[0] = '\0';
        ftpPort = 21;
        ftpUser[0] = '\0';
        ftpPass[0] = '\0';
        SafeCopy(ftpPath, sizeof(ftpPath), "/");
        SafeCopy(ftpReturnPath, sizeof(ftpReturnPath), initialPath);
        lhaActive = false;
        lhaArchivePath[0] = '\0';
        lhaReturnPath[0] = '\0';
        lhaSubPath[0] = '\0';
    }

    int SelectedCount() const {
        int count = 0;
        for (size_t i = 0; i < entries.Size(); ++i) {
            if (entries[i].selected) ++count;
        }
        return count;
    }

    uint32_t SelectedBytes() const {
        uint32_t total = 0;
        for (size_t i = 0; i < entries.Size(); ++i) {
            if (entries[i].selected) total += entries[i].size;
        }
        return total;
    }

    const FileEntry* CurrentEntry() const {
        if (cursor < 0 || static_cast<size_t>(cursor) >= entries.Size()) return nullptr;
        return &entries[static_cast<size_t>(cursor)];
    }

    FileEntry* CurrentEntryMut() {
        if (cursor < 0 || static_cast<size_t>(cursor) >= entries.Size()) return nullptr;
        return &entries[static_cast<size_t>(cursor)];
    }
};

struct SearchResult {
    char fullPath[512];
    uint32_t size;
    bool isDir;
};

struct AppState {
    PanelState panels[2];
    int activePanel; // 0 = left, 1 = right
    char commandLine[256];
    int cmdCursor;
    char statusMsg[128];
    bool running;

    // Hotlist paths
    static constexpr int kMaxHotlist = 10;
    char hotlist[kMaxHotlist][256];
    int hotlistCount;

    // Command line history
    static constexpr int kMaxCmdHist = 16;
    char cmdHistory[kMaxCmdHist][256];
    int cmdHistCount;
    int cmdHistPos;

    void AddCmdHistory(const char* cmd) {
        if (!cmd || !*cmd) return;
        if (cmdHistCount > 0 && strcmp(cmdHistory[cmdHistCount - 1], cmd) == 0) {
            cmdHistPos = cmdHistCount;
            return;
        }
        if (cmdHistCount < kMaxCmdHist) {
            SafeCopy(cmdHistory[cmdHistCount++], 256, cmd);
        } else {
            for (int i = 1; i < kMaxCmdHist; ++i) {
                SafeCopy(cmdHistory[i - 1], 256, cmdHistory[i]);
            }
            SafeCopy(cmdHistory[kMaxCmdHist - 1], 256, cmd);
        }
        cmdHistPos = cmdHistCount;
    }

    PanelState& Active() { return panels[activePanel]; }
    PanelState& Inactive() { return panels[1 - activePanel]; }
    const PanelState& Active() const { return panels[activePanel]; }
    const PanelState& Inactive() const { return panels[1 - activePanel]; }
};

} // namespace mcx
