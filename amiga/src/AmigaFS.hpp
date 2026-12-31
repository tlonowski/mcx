#pragma once

#include "Models.hpp"

namespace mcx {

using ProgressCallback = void (*)(const char* currentFile, uint32_t doneBytes, uint32_t totalBytes, void* userData);

namespace fs {

bool IsVolumesView(const char* path);
bool IsRootPath(const char* path);
bool PathExists(const char* path);
void JoinPath(const char* base, const char* name, char* out, size_t outSize);
void ParentPath(const char* path, char* out, size_t outSize);
void BaseName(const char* path, char* out, size_t outSize);
void DirName(const char* path, char* out, size_t outSize);
void ResolveCopyMoveDest(const char* baseDir, const char* dstInput, const char* srcName,
                         char* outDir, size_t outDirSize,
                         char* outName, size_t outNameSize);

EntryKind ClassifyEntry(const char* name, bool isDir, LONG protection);

bool ReadDirectory(PanelState& panel, char* errOut, size_t errSize);
void SortEntries(PanelState& panel);

bool QueryVolumeInfo(const char* path, char* volNameOut, size_t volNameSize,
                     uint32_t& totalBytesOut, uint32_t& freeBytesOut);

bool CopyFile(const char* srcPath, const char* dstPath, char* errOut, size_t errSize,
              ProgressCallback cb = nullptr, void* cbData = nullptr);

bool CopyRecursive(const char* srcPath, const char* dstDir, const char* dstName,
                   char* errOut, size_t errSize,
                   ProgressCallback cb = nullptr, void* cbData = nullptr);

bool DeleteRecursive(const char* path, char* errOut, size_t errSize);

bool MoveItem(const char* srcPath, const char* dstDir, const char* dstName,
              char* errOut, size_t errSize,
              ProgressCallback cb = nullptr, void* cbData = nullptr);

bool RenameItem(const char* srcPath, const char* newName, char* errOut, size_t errSize);
bool MakeDir(const char* parentPath, const char* dirName, char* errOut, size_t errSize);
bool SetFileProtection(const char* path, LONG prot, char* errOut, size_t errSize);

void CalculateDirSize(const char* path, uint32_t& totalBytes, uint32_t& fileCount, uint32_t& dirCount);

void SearchFiles(const char* rootPath, const char* nameMask, const char* contentQuery,
                 Vec<SearchResult>& results, int maxResults = 200);

bool RunAmigaCommand(const char* cmd, const char* currentDir, char* errOut, size_t errSize);
bool OpenAmigaShell(const char* currentDir);

bool ListLhaDirectory(const char* archivePath, const char* subPath,
                      Vec<FileEntry>& entries, char* errOut, size_t errSize);
bool ExtractLhaSingle(const char* archivePath, const char* internalPath,
                      const char* dstDir, char* errOut, size_t errSize);

void LoadPrefs(AppState& app);
void SavePrefs(const AppState& app);

} // namespace fs
} // namespace mcx
