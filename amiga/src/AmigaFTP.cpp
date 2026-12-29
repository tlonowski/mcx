#include "AmigaFTP.hpp"
#include "AmigaFS.hpp"

#include <proto/bsdsocket.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>

struct Library* SocketBase = nullptr;

namespace mcx {
namespace ftp {

namespace {

bool EnsureSocketBase(char* errOut, size_t errSize) {
    if (!SocketBase) {
        SocketBase = OpenLibrary(const_cast<STRPTR>("bsdsocket.library"), 4);
    }
    if (!SocketBase) {
        SafeCopy(errOut, errSize, "bsdsocket.library not available (start TCP/IP)");
        return false;
    }
    return true;
}

int ConnectTcp(const char* host, uint16_t port, char* errOut, size_t errSize) {
    struct hostent* he = gethostbyname(const_cast<STRPTR>(host));
    if (!he || !he->h_addr_list || !he->h_addr_list[0]) {
        SafeCopy(errOut, errSize, "DNS resolve failed");
        return -1;
    }

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        SafeCopy(errOut, errSize, "socket() failed");
        return -1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    memcpy(&addr.sin_addr, he->h_addr_list[0], 4);

    if (connect(sock, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
        CloseSocket(sock);
        SafeCopy(errOut, errSize, "TCP connect failed");
        return -1;
    }
    return sock;
}

bool SendStr(int sock, const char* s) {
    int len = static_cast<int>(strlen(s));
    int sent = 0;
    while (sent < len) {
        int n = send(sock, const_cast<char*>(s + sent), len - sent, 0);
        if (n <= 0) return false;
        sent += n;
    }
    return true;
}

int ReadReply(int sock, char* replyBuf, size_t replySize) {
    size_t pos = 0;
    char line[256];
    int lastCode = -1;

    while (true) {
        size_t lpos = 0;
        while (lpos + 1 < sizeof(line)) {
            char c = 0;
            int n = recv(sock, &c, 1, 0);
            if (n <= 0) break;
            line[lpos++] = c;
            if (c == '\n') break;
        }
        if (lpos == 0) break;
        line[lpos] = '\0';

        if (replyBuf && pos + lpos < replySize) {
            memcpy(replyBuf + pos, line, lpos);
            pos += lpos;
            replyBuf[pos] = '\0';
        }

        if (lpos >= 4 && line[0] >= '0' && line[0] <= '9' &&
            line[1] >= '0' && line[1] <= '9' && line[2] >= '0' && line[2] <= '9' &&
            line[3] == ' ') {
            lastCode = (line[0] - '0') * 100 + (line[1] - '0') * 10 + (line[2] - '0');
            break;
        }
    }
    return lastCode;
}

int SendCmd(int sock, const char* cmd, char* replyBuf, size_t replySize) {
    if (!SendStr(sock, cmd)) return -1;
    return ReadReply(sock, replyBuf, replySize);
}

bool OpenControlAndLogin(const FtpConfig& cfg, int& ctrlSockOut, char* errOut, size_t errSize) {
    if (!EnsureSocketBase(errOut, errSize)) return false;

    int sock = ConnectTcp(cfg.host, cfg.port, errOut, errSize);
    if (sock < 0) return false;

    char reply[512];
    int code = ReadReply(sock, reply, sizeof(reply));
    if (code < 200 || code >= 400) {
        CloseSocket(sock);
        SafeCopy(errOut, errSize, "FTP greeting failed");
        return false;
    }

    char cmd[320];
    const char* user = cfg.user[0] ? cfg.user : "anonymous";
    snprintf(cmd, sizeof(cmd), "USER %s\r\n", user);
    code = SendCmd(sock, cmd, reply, sizeof(reply));
    if (code == 331) {
        const char* pass = cfg.pass[0] ? cfg.pass : "mcx@amiga";
        snprintf(cmd, sizeof(cmd), "PASS %s\r\n", pass);
        code = SendCmd(sock, cmd, reply, sizeof(reply));
    }
    if (code < 200 || code >= 300) {
        CloseSocket(sock);
        SafeCopy(errOut, errSize, "FTP login rejected");
        return false;
    }

    if (cfg.path[0] && strcmp(cfg.path, "/") != 0) {
        snprintf(cmd, sizeof(cmd), "CWD %s\r\n", cfg.path);
        code = SendCmd(sock, cmd, reply, sizeof(reply));
        if (code < 200 || code >= 300) {
            CloseSocket(sock);
            SafeCopy(errOut, errSize, "FTP CWD failed");
            return false;
        }
    }

    ctrlSockOut = sock;
    return true;
}

int OpenPasvDataSocket(int ctrlSock, char* errOut, size_t errSize) {
    char reply[512];
    int code = SendCmd(ctrlSock, "PASV\r\n", reply, sizeof(reply));
    if (code != 227) {
        SafeCopy(errOut, errSize, "FTP PASV failed");
        return -1;
    }

    const char* p = strchr(reply, '(');
    if (!p) {
        SafeCopy(errOut, errSize, "Invalid PASV reply");
        return -1;
    }
    ++p;
    unsigned int nums[6] = {0};
    int idx = 0;
    while (*p && idx < 6) {
        if (*p >= '0' && *p <= '9') {
            unsigned int val = 0;
            while (*p >= '0' && *p <= '9') {
                val = val * 10 + static_cast<unsigned int>(*p - '0');
                ++p;
            }
            nums[idx++] = val;
        } else {
            ++p;
        }
    }
    if (idx != 6) {
        SafeCopy(errOut, errSize, "Malformed PASV address");
        return -1;
    }

    char ipBuf[32];
    snprintf(ipBuf, sizeof(ipBuf), "%u.%u.%u.%u", nums[0], nums[1], nums[2], nums[3]);
    uint16_t port = static_cast<uint16_t>((nums[4] << 8) | nums[5]);
    return ConnectTcp(ipBuf, port, errOut, errSize);
}

void CloseControl(int sock) {
    if (sock >= 0) {
        char tmp[128];
        SendCmd(sock, "QUIT\r\n", tmp, sizeof(tmp));
        CloseSocket(sock);
    }
}

void ParseLsLine(const char* line, Vec<FileEntry>& entries) {
    if (!line || !line[0]) return;
    if (strncmp(line, "total ", 6) == 0) return;

    char first = line[0];
    if (first != '-' && first != 'd' && first != 'l') return;

    const char* p = line;
    int col = 0;
    uint32_t fileSize = 0;
    while (*p && col < 8) {
        while (*p == ' ' || *p == '\t') ++p;
        if (!*p) break;
        const char* start = p;
        while (*p && *p != ' ' && *p != '\t') ++p;
        if (col == 4) {
            fileSize = static_cast<uint32_t>(strtoul(start, nullptr, 10));
        }
        ++col;
    }
    if (col < 8) return;
    while (*p == ' ' || *p == '\t') ++p;
    if (!*p) return;

    char name[112];
    SafeCopy(name, sizeof(name), p);
    if (first == 'l') {
        char* arrow = strstr(name, " -> ");
        if (arrow) *arrow = '\0';
    }
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) return;

    FileEntry fe;
    memset(&fe, 0, sizeof(fe));
    SafeCopy(fe.name, sizeof(fe.name), name);
    fe.isDir = (first == 'd');
    fe.size = fe.isDir ? 0 : fileSize;
    fe.sizeCalculated = !fe.isDir;
    fe.kind = fs::ClassifyEntry(fe.name, fe.isDir, 0);
    entries.PushBack(fe);
}

} // namespace

bool ParseUri(const char* uri, FtpConfig& out) {
    if (!uri) return false;
    if (StrCaseCmp(uri, "ftp://") == 0) return false;
    if (strncmp(uri, "ftp://", 6) != 0 && strncmp(uri, "FTP://", 6) != 0) return false;

    out.Clear();
    const char* p = uri + 6;
    const char* slash = strchr(p, '/');
    char auth[192];
    if (slash) {
        size_t alen = static_cast<size_t>(slash - p);
        if (alen >= sizeof(auth)) alen = sizeof(auth) - 1;
        memcpy(auth, p, alen);
        auth[alen] = '\0';
        SafeCopy(out.path, sizeof(out.path), slash);
    } else {
        SafeCopy(auth, sizeof(auth), p);
        SafeCopy(out.path, sizeof(out.path), "/");
    }

    char* at = strrchr(auth, '@');
    const char* hostPart = auth;
    if (at) {
        *at = '\0';
        char* colon = strchr(auth, ':');
        if (colon) {
            *colon = '\0';
            SafeCopy(out.user, sizeof(out.user), auth);
            SafeCopy(out.pass, sizeof(out.pass), colon + 1);
        } else {
            SafeCopy(out.user, sizeof(out.user), auth);
        }
        hostPart = at + 1;
    }

    char* portColon = strrchr(const_cast<char*>(hostPart), ':');
    if (portColon) {
        *portColon = '\0';
        int prt = atoi(portColon + 1);
        if (prt > 0 && prt <= 65535) out.port = static_cast<uint16_t>(prt);
    }
    SafeCopy(out.host, sizeof(out.host), hostPart);
    out.active = (out.host[0] != '\0');
    return out.active;
}

bool ListDirectory(const FtpConfig& cfg, Vec<FileEntry>& entries, char* errOut, size_t errSize) {
    entries.Clear();

    int ctrl = -1;
    if (!OpenControlAndLogin(cfg, ctrl, errOut, errSize)) return false;

    int data = OpenPasvDataSocket(ctrl, errOut, errSize);
    if (data < 0) {
        CloseControl(ctrl);
        return false;
    }

    char reply[256];
    int code = SendCmd(ctrl, "LIST\r\n", reply, sizeof(reply));
    if (code < 100 || code >= 300) {
        CloseSocket(data);
        CloseControl(ctrl);
        SafeCopy(errOut, errSize, "FTP LIST failed");
        return false;
    }

    FileEntry parent;
    memset(&parent, 0, sizeof(parent));
    SafeCopy(parent.name, sizeof(parent.name), "..");
    parent.isDir = true;
    parent.isParent = true;
    parent.kind = EntryKind::Parent;
    entries.PushBack(parent);

    char line[512];
    size_t lpos = 0;
    char buf[512];
    while (true) {
        int n = recv(data, buf, sizeof(buf), 0);
        if (n <= 0) break;
        for (int i = 0; i < n; ++i) {
            char c = buf[i];
            if (c == '\r') continue;
            if (c == '\n') {
                line[lpos] = '\0';
                ParseLsLine(line, entries);
                lpos = 0;
            } else if (lpos + 1 < sizeof(line)) {
                line[lpos++] = c;
            }
        }
    }
    if (lpos > 0) {
        line[lpos] = '\0';
        ParseLsLine(line, entries);
    }

    CloseSocket(data);
    ReadReply(ctrl, reply, sizeof(reply));
    CloseControl(ctrl);
    return true;
}

bool DownloadFile(const FtpConfig& cfg, const char* remoteName, const char* localPath, char* errOut, size_t errSize) {
    int ctrl = -1;
    if (!OpenControlAndLogin(cfg, ctrl, errOut, errSize)) return false;

    char reply[256];
    SendCmd(ctrl, "TYPE I\r\n", reply, sizeof(reply));

    int data = OpenPasvDataSocket(ctrl, errOut, errSize);
    if (data < 0) {
        CloseControl(ctrl);
        return false;
    }

    char cmd[320];
    snprintf(cmd, sizeof(cmd), "RETR %s\r\n", remoteName);
    int code = SendCmd(ctrl, cmd, reply, sizeof(reply));
    if (code < 100 || code >= 300) {
        CloseSocket(data);
        CloseControl(ctrl);
        SafeCopy(errOut, errSize, "FTP RETR failed");
        return false;
    }

    BPTR fh = Open(const_cast<STRPTR>(localPath), MODE_NEWFILE);
    if (!fh) {
        CloseSocket(data);
        CloseControl(ctrl);
        SafeCopy(errOut, errSize, "Cannot create local file");
        return false;
    }

    bool ok = true;
    char buf[4096];
    while (true) {
        int n = recv(data, buf, sizeof(buf), 0);
        if (n <= 0) break;
        if (Write(fh, buf, n) != n) {
            ok = false;
            SafeCopy(errOut, errSize, "Local disk write error");
            break;
        }
    }
    Close(fh);
    CloseSocket(data);
    ReadReply(ctrl, reply, sizeof(reply));
    CloseControl(ctrl);
    return ok;
}

bool UploadFile(const FtpConfig& cfg, const char* localPath, const char* remoteName, char* errOut, size_t errSize) {
    int ctrl = -1;
    if (!OpenControlAndLogin(cfg, ctrl, errOut, errSize)) return false;

    char reply[256];
    SendCmd(ctrl, "TYPE I\r\n", reply, sizeof(reply));

    int data = OpenPasvDataSocket(ctrl, errOut, errSize);
    if (data < 0) {
        CloseControl(ctrl);
        return false;
    }

    char cmd[320];
    snprintf(cmd, sizeof(cmd), "STOR %s\r\n", remoteName);
    int code = SendCmd(ctrl, cmd, reply, sizeof(reply));
    if (code < 100 || code >= 300) {
        CloseSocket(data);
        CloseControl(ctrl);
        SafeCopy(errOut, errSize, "FTP STOR failed");
        return false;
    }

    BPTR fh = Open(const_cast<STRPTR>(localPath), MODE_OLDFILE);
    if (!fh) {
        CloseSocket(data);
        CloseControl(ctrl);
        SafeCopy(errOut, errSize, "Cannot open local file");
        return false;
    }

    bool ok = true;
    char buf[4096];
    while (true) {
        LONG n = Read(fh, buf, sizeof(buf));
        if (n <= 0) break;
        int sent = 0;
        while (sent < n) {
            int s = send(data, buf + sent, n - sent, 0);
            if (s <= 0) {
                ok = false;
                SafeCopy(errOut, errSize, "FTP upload send error");
                break;
            }
            sent += s;
        }
        if (!ok) break;
    }
    Close(fh);
    CloseSocket(data);
    ReadReply(ctrl, reply, sizeof(reply));
    CloseControl(ctrl);
    return ok;
}

bool MakeDir(const FtpConfig& cfg, const char* dirName, char* errOut, size_t errSize) {
    int ctrl = -1;
    if (!OpenControlAndLogin(cfg, ctrl, errOut, errSize)) return false;
    char cmd[320], reply[256];
    snprintf(cmd, sizeof(cmd), "MKD %s\r\n", dirName);
    int code = SendCmd(ctrl, cmd, reply, sizeof(reply));
    CloseControl(ctrl);
    if (code < 200 || code >= 300) {
        SafeCopy(errOut, errSize, "FTP MKD failed");
        return false;
    }
    return true;
}

bool DeleteItem(const FtpConfig& cfg, const char* remoteName, bool isDir, char* errOut, size_t errSize) {
    int ctrl = -1;
    if (!OpenControlAndLogin(cfg, ctrl, errOut, errSize)) return false;
    char cmd[320], reply[256];
    snprintf(cmd, sizeof(cmd), "%s %s\r\n", isDir ? "RMD" : "DELE", remoteName);
    int code = SendCmd(ctrl, cmd, reply, sizeof(reply));
    CloseControl(ctrl);
    if (code < 200 || code >= 300) {
        SafeCopy(errOut, errSize, "FTP delete failed");
        return false;
    }
    return true;
}

bool RenameItem(const FtpConfig& cfg, const char* oldName, const char* newName, char* errOut, size_t errSize) {
    int ctrl = -1;
    if (!OpenControlAndLogin(cfg, ctrl, errOut, errSize)) return false;
    char cmd[320], reply[256];
    snprintf(cmd, sizeof(cmd), "RNFR %s\r\n", oldName);
    int code = SendCmd(ctrl, cmd, reply, sizeof(reply));
    if (code != 350) {
        CloseControl(ctrl);
        SafeCopy(errOut, errSize, "FTP RNFR failed");
        return false;
    }
    snprintf(cmd, sizeof(cmd), "RNTO %s\r\n", newName);
    code = SendCmd(ctrl, cmd, reply, sizeof(reply));
    CloseControl(ctrl);
    if (code < 200 || code >= 300) {
        SafeCopy(errOut, errSize, "FTP RNTO failed");
        return false;
    }
    return true;
}

} // namespace ftp
} // namespace mcx
