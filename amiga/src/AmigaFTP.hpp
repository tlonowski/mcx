#pragma once

#include "Models.hpp"

namespace mcx {

struct FtpConfig {
    bool active;
    char host[128];
    uint16_t port;
    char user[64];
    char pass[64];
    char path[256];

    void Clear() {
        active = false;
        host[0] = '\0';
        port = 21;
        user[0] = '\0';
        pass[0] = '\0';
        SafeCopy(path, sizeof(path), "/");
    }

    void FormatUri(char* out, size_t outSize) const {
        if (user[0]) {
            if (port != 21) {
                snprintf(out, outSize, "ftp://%s@%s:%u%s", user, host, static_cast<unsigned>(port), path);
            } else {
                snprintf(out, outSize, "ftp://%s@%s%s", user, host, path);
            }
        } else {
            if (port != 21) {
                snprintf(out, outSize, "ftp://%s:%u%s", host, static_cast<unsigned>(port), path);
            } else {
                snprintf(out, outSize, "ftp://%s%s", host, path);
            }
        }
    }
};

namespace ftp {

bool ParseUri(const char* uri, FtpConfig& out);
bool ListDirectory(const FtpConfig& cfg, Vec<FileEntry>& entries, char* errOut, size_t errSize);
bool DownloadFile(const FtpConfig& cfg, const char* remoteName, const char* localPath, char* errOut, size_t errSize);
bool UploadFile(const FtpConfig& cfg, const char* localPath, const char* remoteName, char* errOut, size_t errSize);
bool MakeDir(const FtpConfig& cfg, const char* dirName, char* errOut, size_t errSize);
bool DeleteItem(const FtpConfig& cfg, const char* remoteName, bool isDir, char* errOut, size_t errSize);
bool RenameItem(const FtpConfig& cfg, const char* oldName, const char* newName, char* errOut, size_t errSize);

} // namespace ftp
} // namespace mcx
