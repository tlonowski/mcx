#include "AmigaFS.hpp"

namespace mcx {
namespace fs {

static void BstrToCstr(BSTR bstr, char* out, size_t outSize) {
    if (!bstr || outSize == 0) {
        if (outSize > 0) out[0] = '\0';
        return;
    }
    const unsigned char* p = reinterpret_cast<const unsigned char*>(BADDR(bstr));
    if (!p) {
        out[0] = '\0';
        return;
    }
    size_t len = p[0];
    if (len >= outSize) len = outSize - 1;
    memcpy(out, p + 1, len);
    out[len] = '\0';
}

bool IsVolumesView(const char* path) {
    return !path || path[0] == '\0';
}

bool IsRootPath(const char* path) {
    if (!path || !*path) return false;
    size_t len = strlen(path);
    return path[len - 1] == ':';
}

bool PathExists(const char* path) {
    if (!path || !*path) return false;
    BPTR lock = Lock(path, ACCESS_READ);
    if (!lock) return false;
    UnLock(lock);
    return true;
}

void JoinPath(const char* base, const char* name, char* out, size_t outSize) {
    if (!base || !*base) {
        SafeCopy(out, outSize, name);
        return;
    }
    size_t blen = strlen(base);
    if (base[blen - 1] == ':' || base[blen - 1] == '/') {
        snprintf(out, outSize, "%s%s", base, name);
    } else {
        snprintf(out, outSize, "%s/%s", base, name);
    }
}

void ParentPath(const char* path, char* out, size_t outSize) {
    if (!path || !*path) {
        if (outSize > 0) out[0] = '\0';
        return;
    }
    SafeCopy(out, outSize, path);
    size_t len = strlen(out);
    if (len > 1 && out[len - 1] == '/') {
        out[len - 1] = '\0';
        --len;
    }
    char* slash = strrchr(out, '/');
    if (slash) {
        *slash = '\0';
        return;
    }
    char* colon = strchr(out, ':');
    if (colon) {
        if (colon[1] != '\0') {
            colon[1] = '\0';
        } else {
            // Already at volume root -> go to volumes list
            out[0] = '\0';
        }
        return;
    }
    out[0] = '\0';
}

void BaseName(const char* path, char* out, size_t outSize) {
    if (!path || !*path) {
        if (outSize > 0) out[0] = '\0';
        return;
    }
    const char* slash = strrchr(path, '/');
    const char* colon = strrchr(path, ':');
    const char* sep = (slash > colon) ? slash : colon;
    SafeCopy(out, outSize, sep ? (sep + 1) : path);
}

void DirName(const char* path, char* out, size_t outSize) {
    ParentPath(path, out, outSize);
}

void ResolveCopyMoveDest(const char* baseDir, const char* dstInput, const char* srcName,
                         char* outDir, size_t outDirSize,
                         char* outName, size_t outNameSize) {
    if (!dstInput || !*dstInput) {
        SafeCopy(outDir, outDirSize, baseDir);
        SafeCopy(outName, outNameSize, srcName);
        return;
    }

    size_t len = strlen(dstInput);
    if (dstInput[len - 1] == ':' || dstInput[len - 1] == '/') {
        if (strchr(dstInput, ':')) {
            SafeCopy(outDir, outDirSize, dstInput);
        } else {
            JoinPath(baseDir, dstInput, outDir, outDirSize);
        }
        SafeCopy(outName, outNameSize, srcName);
        return;
    }

    char candidate[512];
    if (strchr(dstInput, ':')) {
        SafeCopy(candidate, sizeof(candidate), dstInput);
    } else {
        JoinPath(baseDir, dstInput, candidate, sizeof(candidate));
    }

    bool isExistingDir = false;
    BPTR lock = Lock(candidate, ACCESS_READ);
    if (lock) {
        struct FileInfoBlock* fib = static_cast<struct FileInfoBlock*>(AllocDosObject(DOS_FIB, nullptr));
        if (fib) {
            if (Examine(lock, fib) && fib->fib_DirEntryType > 0) {
                isExistingDir = true;
            }
            FreeDosObject(DOS_FIB, fib);
        }
        UnLock(lock);
    }

    if (isExistingDir) {
        SafeCopy(outDir, outDirSize, candidate);
        SafeCopy(outName, outNameSize, srcName);
    } else {
        DirName(candidate, outDir, outDirSize);
        BaseName(candidate, outName, outNameSize);
    }
}

static bool HasExt(const char* name, const char* ext) {
    const char* dot = strrchr(name, '.');
    if (!dot) return false;
    return StrCaseCmp(dot + 1, ext) == 0;
}

EntryKind ClassifyEntry(const char* name, bool isDir, LONG protection) {
    if (isDir) return EntryKind::Directory;
    if (HasExt(name, "lha") || HasExt(name, "lzx") || HasExt(name, "zip") ||
        HasExt(name, "gz") || HasExt(name, "tar") || HasExt(name, "dms") ||
        HasExt(name, "adf")) {
        return EntryKind::Archive;
    }
    if (HasExt(name, "txt") || HasExt(name, "doc") || HasExt(name, "md") ||
        HasExt(name, "c") || HasExt(name, "cpp") || HasExt(name, "h") ||
        HasExt(name, "hpp") || HasExt(name, "s") || HasExt(name, "asm") ||
        HasExt(name, "readme") || StrCaseCmp(name, "Startup-Sequence") == 0) {
        return EntryKind::Text;
    }
    if ((protection & FIBF_EXECUTE) == 0 && (protection & FIBF_SCRIPT)) {
        return EntryKind::Executable;
    }
    // Check if no extension or executable bit set (active low in AmigaDOS)
    if ((protection & FIBF_EXECUTE) == 0 && !strchr(name, '.')) {
        return EntryKind::Executable;
    }
    return EntryKind::Regular;
}

static int CompareEntries(const FileEntry& a, const FileEntry& b, SortMode mode, bool asc) {
    if (a.isParent != b.isParent) return a.isParent ? -1 : 1;
    if (a.isVolume != b.isVolume) return a.isVolume ? -1 : 1;
    if (a.isDir != b.isDir) return a.isDir ? -1 : 1;

    int cmp = 0;
    switch (mode) {
        case SortMode::Name:
            cmp = StrCaseCmp(a.name, b.name);
            break;
        case SortMode::Extension:
            cmp = StrCaseCmp(a.Extension(), b.Extension());
            if (cmp == 0) cmp = StrCaseCmp(a.name, b.name);
            break;
        case SortMode::Size:
            if (a.size < b.size) cmp = -1;
            else if (a.size > b.size) cmp = 1;
            else cmp = StrCaseCmp(a.name, b.name);
            break;
        case SortMode::Date: {
            if (a.date.ds_Days != b.date.ds_Days)
                cmp = (a.date.ds_Days < b.date.ds_Days) ? -1 : 1;
            else if (a.date.ds_Minute != b.date.ds_Minute)
                cmp = (a.date.ds_Minute < b.date.ds_Minute) ? -1 : 1;
            else if (a.date.ds_Tick != b.date.ds_Tick)
                cmp = (a.date.ds_Tick < b.date.ds_Tick) ? -1 : 1;
            else
                cmp = StrCaseCmp(a.name, b.name);
            break;
        }
    }
    return asc ? cmp : -cmp;
}

void SortEntries(PanelState& panel) {
    size_t n = panel.entries.Size();
    if (n <= 1) return;
    // Simple insertion sort — fast for Amiga directory sizes and zero stack recursion
    for (size_t i = 1; i < n; ++i) {
        FileEntry key = panel.entries[i];
        size_t j = i;
        while (j > 0 && CompareEntries(key, panel.entries[j - 1], panel.sortMode, panel.sortAsc) < 0) {
            panel.entries[j] = panel.entries[j - 1];
            --j;
        }
        panel.entries[j] = key;
    }
}

static bool ReadVolumes(PanelState& panel) {
    panel.entries.Clear();
    panel.hasVolumeInfo = false;
    SafeCopy(panel.volumeName, sizeof(panel.volumeName), "Volumes & Assigns");

    struct DosList* dl = LockDosList(LDF_VOLUMES | LDF_ASSIGNS | LDF_READ);
    if (!dl) return false;

    struct DosList* cur = dl;
    while ((cur = NextDosEntry(cur, LDF_VOLUMES | LDF_ASSIGNS)) != nullptr) {
        char vname[108];
        BstrToCstr(cur->dol_Name, vname, sizeof(vname));
        if (!vname[0]) continue;

        FileEntry fe{};
        snprintf(fe.name, sizeof(fe.name), "%s:", vname);
        fe.isDir = true;
        fe.isVolume = true;
        fe.kind = EntryKind::Volume;
        panel.entries.PushBack(fe);
    }
    UnLockDosList(LDF_VOLUMES | LDF_ASSIGNS | LDF_READ);
    SortEntries(panel);
    panel.cursor = 0;
    panel.scroll = 0;
    return true;
}

bool QueryVolumeInfo(const char* path, char* volNameOut, size_t volNameSize,
                     uint32_t& totalBytesOut, uint32_t& freeBytesOut) {
    if (IsVolumesView(path)) return false;
    BPTR lock = Lock(path, ACCESS_READ);
    if (!lock) return false;

    struct InfoData* id = static_cast<struct InfoData*>(AllocVec(sizeof(struct InfoData), MEMF_CLEAR));
    bool ok = false;
    if (id) {
        if (Info(lock, id)) {
            uint32_t bpb = static_cast<uint32_t>(id->id_BytesPerBlock);
            uint32_t totalBlk = static_cast<uint32_t>(id->id_NumBlocks);
            uint32_t usedBlk = static_cast<uint32_t>(id->id_NumBlocksUsed);
            totalBytesOut = totalBlk * bpb;
            freeBytesOut = (totalBlk >= usedBlk) ? (totalBlk - usedBlk) * bpb : 0;
            if (id->id_VolumeNode) {
                struct DosList* vol = static_cast<struct DosList*>(BADDR(id->id_VolumeNode));
                BstrToCstr(vol->dol_Name, volNameOut, volNameSize);
            } else {
                SafeCopy(volNameOut, volNameSize, "AmigaDOS");
            }
            ok = true;
        }
        FreeVec(id);
    }
    UnLock(lock);
    return ok;
}

bool ReadDirectory(PanelState& panel, char* errOut, size_t errSize) {
    if (IsVolumesView(panel.path)) {
        return ReadVolumes(panel);
    }

    BPTR lock = Lock(panel.path, ACCESS_READ);
    if (!lock) {
        snprintf(errOut, errSize, "Cannot open: %s (err %ld)", panel.path, static_cast<long>(IoErr()));
        return false;
    }

    struct FileInfoBlock* fib = static_cast<struct FileInfoBlock*>(AllocDosObject(DOS_FIB, nullptr));
    if (!fib) {
        UnLock(lock);
        SafeCopy(errOut, errSize, "Out of memory (FIB)");
        return false;
    }

    if (!Examine(lock, fib)) {
        snprintf(errOut, errSize, "Examine failed (err %ld)", static_cast<long>(IoErr()));
        FreeDosObject(DOS_FIB, fib);
        UnLock(lock);
        return false;
    }

    if (fib->fib_DirEntryType < 0) {
        FreeDosObject(DOS_FIB, fib);
        UnLock(lock);
        SafeCopy(errOut, errSize, "Not a directory");
        return false;
    }

    panel.entries.Clear();

    // Always add ".." entry (at root, ".." goes to Volumes list)
    {
        FileEntry parent{};
        SafeCopy(parent.name, sizeof(parent.name), "..");
        parent.isDir = true;
        parent.isParent = true;
        parent.kind = EntryKind::Parent;
        panel.entries.PushBack(parent);
    }

    while (ExNext(lock, fib)) {
        FileEntry fe{};
        SafeCopy(fe.name, sizeof(fe.name), fib->fib_FileName);
        fe.isDir = (fib->fib_DirEntryType > 0);
        fe.size = fe.isDir ? 0 : static_cast<uint32_t>(fib->fib_Size);
        fe.protection = fib->fib_Protection;
        fe.date = fib->fib_Date;
        fe.selected = false;
        fe.sizeCalculated = !fe.isDir;
        fe.kind = ClassifyEntry(fe.name, fe.isDir, fe.protection);

        if (panel.hideInfoFiles) {
            size_t nlen = strlen(fe.name);
            if (nlen >= 5 && StrCaseCmp(fe.name + nlen - 5, ".info") == 0) continue;
        }
        if (panel.filterMask[0] && strcmp(panel.filterMask, "*") != 0 && !fe.isDir) {
            if (!WildMatch(panel.filterMask, fe.name)) continue;
        }
        panel.entries.PushBack(fe);
    }

    FreeDosObject(DOS_FIB, fib);
    UnLock(lock);

    SortEntries(panel);
    panel.cursor = Clamp(panel.cursor, 0, Max(0, static_cast<int>(panel.entries.Size()) - 1));
    panel.scroll = 0;

    panel.hasVolumeInfo = QueryVolumeInfo(panel.path, panel.volumeName, sizeof(panel.volumeName),
                                          panel.volumeTotalBytes, panel.volumeFreeBytes);
    return true;
}

bool CopyFile(const char* srcPath, const char* dstPath, char* errOut, size_t errSize,
              ProgressCallback cb, void* cbData) {
    if (StrCaseCmp(srcPath, dstPath) == 0) {
        SafeCopy(errOut, errSize, "Source and destination are identical");
        return false;
    }
    BPTR inFh = Open(srcPath, MODE_OLDFILE);
    if (!inFh) {
        snprintf(errOut, errSize, "Cannot open source (err %ld)", static_cast<long>(IoErr()));
        return false;
    }

    BPTR outFh = Open(dstPath, MODE_NEWFILE);
    if (!outFh) {
        snprintf(errOut, errSize, "Cannot create dest (err %ld)", static_cast<long>(IoErr()));
        Close(inFh);
        return false;
    }

    constexpr ULONG kBufSize = 16384;
    UBYTE* buf = static_cast<UBYTE*>(AllocVec(kBufSize, MEMF_ANY));
    if (!buf) {
        Close(outFh);
        Close(inFh);
        SafeCopy(errOut, errSize, "Out of memory");
        return false;
    }

    uint32_t totalDone = 0;
    bool ok = true;
    while (true) {
        LONG bytesRead = Read(inFh, buf, kBufSize);
        if (bytesRead < 0) {
            snprintf(errOut, errSize, "Read error (%ld)", static_cast<long>(IoErr()));
            ok = false;
            break;
        }
        if (bytesRead == 0) break;

        LONG bytesWritten = Write(outFh, buf, bytesRead);
        if (bytesWritten != bytesRead) {
            snprintf(errOut, errSize, "Write error (%ld)", static_cast<long>(IoErr()));
            ok = false;
            break;
        }
        totalDone += static_cast<uint32_t>(bytesWritten);
        if (cb) cb(srcPath, totalDone, totalDone, cbData);
    }

    FreeVec(buf);
    Close(outFh);
    Close(inFh);

    // Preserve protection bits
    if (ok) {
        BPTR lock = Lock(srcPath, ACCESS_READ);
        if (lock) {
            struct FileInfoBlock* fib = static_cast<struct FileInfoBlock*>(AllocDosObject(DOS_FIB, nullptr));
            if (fib) {
                if (Examine(lock, fib)) {
                    SetProtection(dstPath, fib->fib_Protection);
                }
                FreeDosObject(DOS_FIB, fib);
            }
            UnLock(lock);
        }
    }
    return ok;
}

bool CopyRecursive(const char* srcPath, const char* dstDir, const char* dstName,
                   char* errOut, size_t errSize,
                   ProgressCallback cb, void* cbData) {
    char dstPath[512];
    JoinPath(dstDir, dstName, dstPath, sizeof(dstPath));

    BPTR lock = Lock(srcPath, ACCESS_READ);
    if (!lock) {
        snprintf(errOut, errSize, "Not found: %s", srcPath);
        return false;
    }

    struct FileInfoBlock* fib = static_cast<struct FileInfoBlock*>(AllocDosObject(DOS_FIB, nullptr));
    if (!fib) {
        UnLock(lock);
        SafeCopy(errOut, errSize, "Out of memory");
        return false;
    }

    if (!Examine(lock, fib)) {
        FreeDosObject(DOS_FIB, fib);
        UnLock(lock);
        SafeCopy(errOut, errSize, "Examine failed");
        return false;
    }

    bool isDir = (fib->fib_DirEntryType > 0);
    if (!isDir) {
        FreeDosObject(DOS_FIB, fib);
        UnLock(lock);
        return CopyFile(srcPath, dstPath, errOut, errSize, cb, cbData);
    }

    // Create destination directory (ignore if already exists)
    BPTR newDir = CreateDir(dstPath);
    if (newDir) {
        UnLock(newDir);
    } else if (IoErr() != ERROR_OBJECT_EXISTS) {
        snprintf(errOut, errSize, "MkDir failed (err %ld)", static_cast<long>(IoErr()));
        FreeDosObject(DOS_FIB, fib);
        UnLock(lock);
        return false;
    }

    // Collect children first to avoid holding too many locks simultaneously
    Vec<FileEntry> children;
    while (ExNext(lock, fib)) {
        FileEntry fe{};
        SafeCopy(fe.name, sizeof(fe.name), fib->fib_FileName);
        children.PushBack(fe);
    }
    FreeDosObject(DOS_FIB, fib);
    UnLock(lock);

    for (size_t i = 0; i < children.Size(); ++i) {
        char childSrc[512];
        JoinPath(srcPath, children[i].name, childSrc, sizeof(childSrc));
        if (!CopyRecursive(childSrc, dstPath, children[i].name, errOut, errSize, cb, cbData)) {
            return false;
        }
    }
    return true;
}

bool DeleteRecursive(const char* path, char* errOut, size_t errSize) {
    BPTR lock = Lock(path, ACCESS_READ);
    if (!lock) {
        snprintf(errOut, errSize, "Cannot lock: %s", path);
        return false;
    }

    struct FileInfoBlock* fib = static_cast<struct FileInfoBlock*>(AllocDosObject(DOS_FIB, nullptr));
    if (!fib) {
        UnLock(lock);
        SafeCopy(errOut, errSize, "Out of memory");
        return false;
    }

    if (!Examine(lock, fib)) {
        FreeDosObject(DOS_FIB, fib);
        UnLock(lock);
        return false;
    }

    bool isDir = (fib->fib_DirEntryType > 0);
    Vec<FileEntry> children;
    if (isDir) {
        while (ExNext(lock, fib)) {
            FileEntry fe{};
            SafeCopy(fe.name, sizeof(fe.name), fib->fib_FileName);
            children.PushBack(fe);
        }
    }
    FreeDosObject(DOS_FIB, fib);
    UnLock(lock);

    for (size_t i = 0; i < children.Size(); ++i) {
        char childPath[512];
        JoinPath(path, children[i].name, childPath, sizeof(childPath));
        if (!DeleteRecursive(childPath, errOut, errSize)) return false;
    }

    if (!DeleteFile(path)) {
        // If delete-protected, try clearing FIBF_DELETE? No, respect protection unless user wants it,
        // or report the exact AmigaDOS error.
        snprintf(errOut, errSize, "Delete failed (err %ld)", static_cast<long>(IoErr()));
        return false;
    }
    return true;
}

bool MoveItem(const char* srcPath, const char* dstDir, const char* dstName,
              char* errOut, size_t errSize,
              ProgressCallback cb, void* cbData) {
    char dstPath[512];
    JoinPath(dstDir, dstName, dstPath, sizeof(dstPath));

    // Fast rename if on same volume
    if (Rename(srcPath, dstPath)) {
        return true;
    }

    // Cross-volume move: copy then delete
    if (!CopyRecursive(srcPath, dstDir, dstName, errOut, errSize, cb, cbData)) {
        return false;
    }
    return DeleteRecursive(srcPath, errOut, errSize);
}

bool RenameItem(const char* srcPath, const char* newName, char* errOut, size_t errSize) {
    char parent[512];
    DirName(srcPath, parent, sizeof(parent));
    char dstPath[512];
    JoinPath(parent, newName, dstPath, sizeof(dstPath));
    if (!Rename(srcPath, dstPath)) {
        snprintf(errOut, errSize, "Rename failed (err %ld)", static_cast<long>(IoErr()));
        return false;
    }
    return true;
}

bool MakeDir(const char* parentPath, const char* dirName, char* errOut, size_t errSize) {
    char fullPath[512];
    JoinPath(parentPath, dirName, fullPath, sizeof(fullPath));
    BPTR lock = CreateDir(fullPath);
    if (!lock) {
        snprintf(errOut, errSize, "MkDir failed (err %ld)", static_cast<long>(IoErr()));
        return false;
    }
    UnLock(lock);
    return true;
}

bool SetFileProtection(const char* path, LONG prot, char* errOut, size_t errSize) {
    if (!SetProtection(path, prot)) {
        snprintf(errOut, errSize, "SetProtection failed (err %ld)", static_cast<long>(IoErr()));
        return false;
    }
    return true;
}

void CalculateDirSize(const char* path, uint32_t& totalBytes, uint32_t& fileCount, uint32_t& dirCount) {
    BPTR lock = Lock(path, ACCESS_READ);
    if (!lock) return;

    struct FileInfoBlock* fib = static_cast<struct FileInfoBlock*>(AllocDosObject(DOS_FIB, nullptr));
    if (!fib) {
        UnLock(lock);
        return;
    }

    Vec<FileEntry> subdirs;
    if (Examine(lock, fib) && fib->fib_DirEntryType > 0) {
        while (ExNext(lock, fib)) {
            if (fib->fib_DirEntryType > 0) {
                ++dirCount;
                FileEntry fe{};
                SafeCopy(fe.name, sizeof(fe.name), fib->fib_FileName);
                subdirs.PushBack(fe);
            } else {
                ++fileCount;
                totalBytes += static_cast<uint32_t>(fib->fib_Size);
            }
        }
    }
    FreeDosObject(DOS_FIB, fib);
    UnLock(lock);

    for (size_t i = 0; i < subdirs.Size(); ++i) {
        char sub[512];
        JoinPath(path, subdirs[i].name, sub, sizeof(sub));
        CalculateDirSize(sub, totalBytes, fileCount, dirCount);
    }
}

static bool FileContainsText(const char* path, const char* query) {
    BPTR fh = Open(path, MODE_OLDFILE);
    if (!fh) return false;

    constexpr size_t kChunk = 4096;
    char* buf = static_cast<char*>(AllocVec(kChunk + 1, MEMF_ANY));
    if (!buf) {
        Close(fh);
        return false;
    }

    bool found = false;
    LONG n = 0;
    while ((n = Read(fh, buf, kChunk)) > 0) {
        buf[n] = '\0';
        if (StrCaseStr(buf, query)) {
            found = true;
            break;
        }
    }
    FreeVec(buf);
    Close(fh);
    return found;
}

void SearchFiles(const char* rootPath, const char* nameMask, const char* contentQuery,
                 Vec<SearchResult>& results, int maxResults) {
    if (static_cast<int>(results.Size()) >= maxResults) return;
    if (IsVolumesView(rootPath)) return;

    BPTR lock = Lock(rootPath, ACCESS_READ);
    if (!lock) return;

    struct FileInfoBlock* fib = static_cast<struct FileInfoBlock*>(AllocDosObject(DOS_FIB, nullptr));
    if (!fib) {
        UnLock(lock);
        return;
    }

    Vec<FileEntry> subdirs;
    if (Examine(lock, fib) && fib->fib_DirEntryType > 0) {
        while (ExNext(lock, fib)) {
            if (static_cast<int>(results.Size()) >= maxResults) break;
            bool isDir = (fib->fib_DirEntryType > 0);
            char full[512];
            JoinPath(rootPath, fib->fib_FileName, full, sizeof(full));

            bool nameOk = (!nameMask || !*nameMask || WildMatch(nameMask, fib->fib_FileName));
            if (nameOk) {
                bool contentOk = true;
                if (contentQuery && *contentQuery) {
                    contentOk = !isDir && FileContainsText(full, contentQuery);
                }
                if (contentOk) {
                    SearchResult sr{};
                    SafeCopy(sr.fullPath, sizeof(sr.fullPath), full);
                    sr.size = isDir ? 0 : static_cast<uint32_t>(fib->fib_Size);
                    sr.isDir = isDir;
                    results.PushBack(sr);
                }
            }
            if (isDir) {
                FileEntry fe{};
                SafeCopy(fe.name, sizeof(fe.name), fib->fib_FileName);
                subdirs.PushBack(fe);
            }
        }
    }

    FreeDosObject(DOS_FIB, fib);
    UnLock(lock);

    for (size_t i = 0; i < subdirs.Size(); ++i) {
        if (static_cast<int>(results.Size()) >= maxResults) break;
        char sub[512];
        JoinPath(rootPath, subdirs[i].name, sub, sizeof(sub));
        SearchFiles(sub, nameMask, contentQuery, results, maxResults);
    }
}

bool RunAmigaCommand(const char* cmd, const char* currentDir, char* errOut, size_t errSize) {
    BPTR dirLock = 0;
    BPTR oldDir = 0;
    if (currentDir && *currentDir) {
        dirLock = Lock(currentDir, ACCESS_READ);
        if (dirLock) oldDir = CurrentDir(dirLock);
    }

    BPTR con = Open("CON:20/20/600/200/mcx Output/CLOSE/WAIT", MODE_NEWFILE);
    struct TagItem tags[4];
    tags[0].ti_Tag = SYS_Input;
    tags[0].ti_Data = con ? static_cast<ULONG>(con) : 0;
    tags[1].ti_Tag = SYS_Output;
    tags[1].ti_Data = 0;
    tags[2].ti_Tag = SYS_Asynch;
    tags[2].ti_Data = FALSE;
    tags[3].ti_Tag = TAG_DONE;
    tags[3].ti_Data = 0;

    LONG rc = SystemTagList(cmd, con ? tags : nullptr);
    if (con) Close(con);

    if (dirLock) {
        CurrentDir(oldDir);
        UnLock(dirLock);
    }
    if (rc < 0) {
        snprintf(errOut, errSize, "Command failed (%ld)", static_cast<long>(rc));
        return false;
    }
    return true;
}

bool OpenAmigaShell(const char* currentDir) {
    BPTR dirLock = 0;
    BPTR oldDir = 0;
    if (currentDir && *currentDir) {
        dirLock = Lock(currentDir, ACCESS_READ);
        if (dirLock) oldDir = CurrentDir(dirLock);
    }

    BPTR con = Open("CON:0/0/640/256/mcx AmigaShell (type endcli to return)/CLOSE", MODE_NEWFILE);
    if (con) {
        struct TagItem tags[3];
        tags[0].ti_Tag = SYS_Input;
        tags[0].ti_Data = static_cast<ULONG>(con);
        tags[1].ti_Tag = SYS_Output;
        tags[1].ti_Data = 0;
        tags[2].ti_Tag = TAG_DONE;
        tags[2].ti_Data = 0;
        SystemTagList("NewShell", tags);
        Close(con);
    }

    if (dirLock) {
        CurrentDir(oldDir);
        UnLock(dirLock);
    }
    return con != 0;
}

bool ListLhaDirectory(const char* archivePath, const char* subPath,
                      Vec<FileEntry>& entries, char* errOut, size_t errSize) {
    entries.Clear();
    FileEntry up;
    memset(&up, 0, sizeof(up));
    SafeCopy(up.name, sizeof(up.name), "..");
    up.isDir = true;
    up.isParent = true;
    up.kind = EntryKind::Directory;
    entries.PushBack(up);

    const char* listFile = "T:mcx_lha_list";
    DeleteFile(listFile);

    char cmd[640];
    snprintf(cmd, sizeof(cmd), "lha lq \"%s\" >%s", archivePath, listFile);
    if (!RunAmigaCommand(cmd, nullptr, errOut, errSize)) {
        return false;
    }

    BPTR fh = Open(listFile, MODE_OLDFILE);
    if (!fh) {
        SafeCopy(errOut, errSize, "Cannot read lha listing");
        return false;
    }

    size_t subLen = subPath ? strlen(subPath) : 0;
    char line[512];
    while (FGets(fh, line, sizeof(line)) != nullptr) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r' || line[len - 1] == ' ')) {
            line[--len] = '\0';
        }
        if (len == 0) continue;
        if (line[0] == '-' || StrNCaseCmp(line, "Original", 8) == 0 ||
            StrNCaseCmp(line, "Listing", 7) == 0 || StrCaseStr(line, "files") != nullptr) {
            // Check if it looks like summary line ("12 files ...")
            if (line[0] == '-' || StrNCaseCmp(line, "Original", 8) == 0 || StrNCaseCmp(line, "Listing", 7) == 0) {
                continue;
            }
        }

        // Parse size at start of line
        const char* p = line;
        while (*p == ' ') ++p;
        if (*p < '0' || *p > '9') continue;
        char* afterSize = nullptr;
        uint32_t fsize = static_cast<uint32_t>(strtoul(p, &afterSize, 10));
        if (!afterSize || afterSize == p) continue;

        // Find time token HH:MM:SS or HH:MM and take filename after it
        const char* nameStart = nullptr;
        const char* colon = strchr(afterSize, ':');
        if (colon && colon > afterSize && colon[-1] >= '0' && colon[-1] <= '9') {
            const char* sp = strchr(colon, ' ');
            if (sp) {
                while (*sp == ' ') ++sp;
                if (*sp) nameStart = sp;
            }
        }
        if (!nameStart) continue;

        char rel[256];
        SafeCopy(rel, sizeof(rel), nameStart);
        // Strip leading "./" or "/"
        const char* rp = rel;
        while (rp[0] == '.' && rp[1] == '/') rp += 2;
        while (rp[0] == '/') ++rp;

        if (subLen > 0) {
            if (StrNCaseCmp(rp, subPath, subLen) != 0) continue;
            rp += subLen;
        }
        if (!*rp) continue;

        const char* slash = strchr(rp, '/');
        if (slash) {
            char dirName[112];
            size_t dlen = Min<size_t>(sizeof(dirName) - 1, static_cast<size_t>(slash - rp));
            memcpy(dirName, rp, dlen);
            dirName[dlen] = '\0';
            if (!dirName[0]) continue;
            bool exists = false;
            for (size_t i = 0; i < entries.Size(); ++i) {
                if (entries[i].isDir && StrCaseCmp(entries[i].name, dirName) == 0) {
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                FileEntry de;
                memset(&de, 0, sizeof(de));
                SafeCopy(de.name, sizeof(de.name), dirName);
                de.isDir = true;
                de.kind = EntryKind::Directory;
                entries.PushBack(de);
            }
        } else {
            FileEntry fe;
            memset(&fe, 0, sizeof(fe));
            SafeCopy(fe.name, sizeof(fe.name), rp);
            fe.size = fsize;
            fe.sizeCalculated = true;
            fe.kind = ClassifyEntry(fe.name, false, 0);
            entries.PushBack(fe);
        }
    }

    Close(fh);
    DeleteFile(listFile);
    return true;
}

bool ExtractLhaSingle(const char* archivePath, const char* internalPath,
                      const char* dstDir, char* errOut, size_t errSize) {
    char cmd[768];
    snprintf(cmd, sizeof(cmd), "lha -q x \"%s\" \"%s\" \"%s\"", archivePath, internalPath, dstDir);
    return RunAmigaCommand(cmd, dstDir, errOut, errSize);
}

void LoadPrefs(AppState& app) {
    BPTR fh = Open("ENVARC:mcx.prefs", MODE_OLDFILE);
    if (!fh) return;
    char line[560];
    while (FGets(fh, line, sizeof(line)) != nullptr) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const char* k = line;
        const char* v = eq + 1;
        if (strcmp(k, "path0") == 0) SafeCopy(app.panels[0].path, sizeof(app.panels[0].path), v);
        else if (strcmp(k, "path1") == 0) SafeCopy(app.panels[1].path, sizeof(app.panels[1].path), v);
        else if (strcmp(k, "brief0") == 0) app.panels[0].briefMode = (atoi(v) != 0);
        else if (strcmp(k, "brief1") == 0) app.panels[1].briefMode = (atoi(v) != 0);
        else if (strcmp(k, "hideinfo0") == 0) app.panels[0].hideInfoFiles = (atoi(v) != 0);
        else if (strcmp(k, "hideinfo1") == 0) app.panels[1].hideInfoFiles = (atoi(v) != 0);
        else if (strcmp(k, "sort0") == 0) app.panels[0].sortMode = static_cast<SortMode>(Clamp(atoi(v), 0, 3));
        else if (strcmp(k, "sort1") == 0) app.panels[1].sortMode = static_cast<SortMode>(Clamp(atoi(v), 0, 3));
        else if (strcmp(k, "asc0") == 0) app.panels[0].sortAsc = (atoi(v) != 0);
        else if (strcmp(k, "asc1") == 0) app.panels[1].sortAsc = (atoi(v) != 0);
    }
    Close(fh);
}

void SavePrefs(const AppState& app) {
    BPTR fh = Open("ENVARC:mcx.prefs", MODE_NEWFILE);
    if (!fh) return;
    char line[560];
    snprintf(line, sizeof(line), "path0=%s\n", app.panels[0].path); FPuts(fh, line);
    snprintf(line, sizeof(line), "path1=%s\n", app.panels[1].path); FPuts(fh, line);
    snprintf(line, sizeof(line), "brief0=%d\n", app.panels[0].briefMode ? 1 : 0); FPuts(fh, line);
    snprintf(line, sizeof(line), "brief1=%d\n", app.panels[1].briefMode ? 1 : 0); FPuts(fh, line);
    snprintf(line, sizeof(line), "hideinfo0=%d\n", app.panels[0].hideInfoFiles ? 1 : 0); FPuts(fh, line);
    snprintf(line, sizeof(line), "hideinfo1=%d\n", app.panels[1].hideInfoFiles ? 1 : 0); FPuts(fh, line);
    snprintf(line, sizeof(line), "sort0=%d\n", static_cast<int>(app.panels[0].sortMode)); FPuts(fh, line);
    snprintf(line, sizeof(line), "sort1=%d\n", static_cast<int>(app.panels[1].sortMode)); FPuts(fh, line);
    snprintf(line, sizeof(line), "asc0=%d\n", app.panels[0].sortAsc ? 1 : 0); FPuts(fh, line);
    snprintf(line, sizeof(line), "asc1=%d\n", app.panels[1].sortAsc ? 1 : 0); FPuts(fh, line);
    Close(fh);
}

} // namespace fs
} // namespace mcx
