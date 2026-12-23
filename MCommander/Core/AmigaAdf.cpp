#include "AmigaAdf.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <zlib.h>

namespace fs = std::filesystem;

namespace mc {

namespace {

constexpr size_t kSectorSize = 512;
constexpr size_t kDdSize = 1760 * kSectorSize; // 901120
constexpr size_t kHdSize = 3520 * kSectorSize; // 1802240

uint32_t readBE32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

int32_t readBE32S(const uint8_t* p) {
    return static_cast<int32_t>(readBE32(p));
}

bool loadAdfImage(const std::string& path, std::vector<uint8_t>& imageOut, bool& isFfsOut, std::string& errorOut) {
    std::string lower = toLowerASCII(path);
    if (lower.ends_with(".adz")) {
        gzFile gz = gzopen(path.c_str(), "rb");
        if (!gz) {
            errorOut = "Nie udało się otworzyć skompresowanego obrazu .adz";
            return false;
        }
        uint8_t buf[16384];
        int n = 0;
        while ((n = gzread(gz, buf, sizeof(buf))) > 0) {
            imageOut.insert(imageOut.end(), buf, buf + n);
            if (imageOut.size() > kHdSize * 2) break;
        }
        gzclose(gz);
    } else {
        std::ifstream in(path, std::ios::binary);
        if (!in) {
            errorOut = "Nie udało się otworzyć obrazu .adf";
            return false;
        }
        in.seekg(0, std::ios::end);
        std::streamoff sz = in.tellg();
        in.seekg(0, std::ios::beg);
        if (sz <= 0 || sz > static_cast<std::streamoff>(kHdSize * 2)) {
            errorOut = "Nieprawidłowy rozmiar obrazu .adf";
            return false;
        }
        imageOut.resize(static_cast<size_t>(sz));
        in.read(reinterpret_cast<char*>(imageOut.data()), sz);
    }

    if (imageOut.size() < kDdSize) {
        errorOut = "Plik jest za mały na dyskietkę Amiga ADF";
        return false;
    }
    if (imageOut[0] != 'D' || imageOut[1] != 'O' || imageOut[2] != 'S') {
        errorOut = "Nieznany format dyskietki (brak nagłówka AmigaDOS 'DOS\\0..7')";
        return false;
    }
    uint8_t flags = imageOut[3];
    isFfsOut = (flags & 1) != 0;
    return true;
}

std::string readBString(const uint8_t* sector, size_t offset, size_t maxLen = 30) {
    uint8_t len = std::min<uint8_t>(sector[offset], static_cast<uint8_t>(maxLen));
    return std::string(reinterpret_cast<const char*>(sector + offset + 1), len);
}

std::time_t amigaDateToTimeT(const uint8_t* sector, size_t offset) {
    int32_t days = readBE32S(sector + offset);
    int32_t mins = readBE32S(sector + offset + 4);
    int32_t ticks = readBE32S(sector + offset + 8);
    // Amiga epoch: 1978-01-01 00:00:00 UTC -> Unix epoch offset = 2922 days
    constexpr int64_t kAmigaEpochUnix = 2922LL * 86400LL;
    return static_cast<std::time_t>(kAmigaEpochUnix + static_cast<int64_t>(days) * 86400LL +
                                    static_cast<int64_t>(mins) * 60LL + static_cast<int64_t>(ticks) / 50LL);
}

struct AdfEntry {
    std::string name;
    std::string fullInternalPath;
    bool isDirectory = false;
    uint32_t sector = 0;
    uint32_t byteSize = 0;
    std::time_t modTime = 0;
};

const uint8_t* sectorPtr(const std::vector<uint8_t>& img, uint32_t sector) {
    size_t totalSectors = img.size() / kSectorSize;
    if (sector >= totalSectors) return nullptr;
    return img.data() + static_cast<size_t>(sector) * kSectorSize;
}

std::vector<AdfEntry> readDirEntries(const std::vector<uint8_t>& img, uint32_t dirSector, const std::string& parentPrefix) {
    std::vector<AdfEntry> out;
    const uint8_t* sec = sectorPtr(img, dirSector);
    if (!sec) return out;

    size_t totalSectors = img.size() / kSectorSize;
    std::vector<bool> visited(totalSectors, false);

    for (size_t h = 0; h < 72; ++h) {
        uint32_t entrySec = readBE32(sec + 24 + h * 4);
        while (entrySec > 0 && entrySec < totalSectors && !visited[entrySec]) {
            visited[entrySec] = true;
            const uint8_t* es = sectorPtr(img, entrySec);
            if (!es) break;

            int32_t type = readBE32S(es + 0);
            int32_t secType = readBE32S(es + 508);
            if (type == 2 && (secType == 2 || secType == -3)) {
                AdfEntry e;
                e.name = readBString(es, 432, 30);
                if (!e.name.empty()) {
                    e.fullInternalPath = parentPrefix.empty() ? e.name : (parentPrefix + "/" + e.name);
                    e.isDirectory = (secType == 2);
                    e.sector = entrySec;
                    e.byteSize = e.isDirectory ? 0 : readBE32(es + 324);
                    e.modTime = amigaDateToTimeT(es, 420);
                    out.push_back(std::move(e));
                }
            }
            entrySec = readBE32(es + 496); // hash_chain
        }
    }
    return out;
}

uint32_t resolveSubdirSector(const std::vector<uint8_t>& img, const std::string& subdir) {
    uint32_t rootSector = static_cast<uint32_t>((img.size() / kSectorSize) / 2);
    if (subdir.empty()) return rootSector;

    std::string clean = subdir;
    while (!clean.empty() && clean.front() == '/') clean.erase(clean.begin());
    while (!clean.empty() && clean.back() == '/') clean.pop_back();
    if (clean.empty()) return rootSector;

    uint32_t cur = rootSector;
    std::istringstream iss(clean);
    std::string part;
    while (std::getline(iss, part, '/')) {
        if (part.empty()) continue;
        auto entries = readDirEntries(img, cur, "");
        bool found = false;
        for (const auto& e : entries) {
            if (e.isDirectory && e.name == part) {
                cur = e.sector;
                found = true;
                break;
            }
        }
        if (!found) return 0;
    }
    return cur;
}

bool extractFileSector(const std::vector<uint8_t>& img, bool isFfs, uint32_t headerSector, const fs::path& destFile, std::string& errorOut) {
    const uint8_t* hdr = sectorPtr(img, headerSector);
    if (!hdr) return false;
    uint32_t remaining = readBE32(hdr + 324);

    std::ofstream out(destFile, std::ios::binary | std::ios::trunc);
    if (!out) {
        errorOut = "Nie udało się zapisać pliku: " + destFile.string();
        return false;
    }

    if (isFfs) {
        uint32_t curExt = headerSector;
        size_t totalSectors = img.size() / kSectorSize;
        std::vector<bool> visited(totalSectors, false);
        while (curExt > 0 && curExt < totalSectors && remaining > 0 && !visited[curExt]) {
            visited[curExt] = true;
            const uint8_t* blk = sectorPtr(img, curExt);
            if (!blk) break;
            uint32_t highSeq = std::min<uint32_t>(72, readBE32(blk + 8));
            for (uint32_t i = 0; i < highSeq && remaining > 0; ++i) {
                uint32_t dataSec = readBE32(blk + 308 - i * 4);
                const uint8_t* ds = sectorPtr(img, dataSec);
                if (!ds) break;
                uint32_t toWrite = std::min<uint32_t>(remaining, static_cast<uint32_t>(kSectorSize));
                out.write(reinterpret_cast<const char*>(ds), toWrite);
                remaining -= toWrite;
            }
            curExt = readBE32(blk + 504); // extension block
        }
    } else {
        // OFS: linked list of data sectors starting at first_data (offset 16)
        uint32_t dataSec = readBE32(hdr + 16);
        size_t totalSectors = img.size() / kSectorSize;
        std::vector<bool> visited(totalSectors, false);
        while (dataSec > 0 && dataSec < totalSectors && remaining > 0 && !visited[dataSec]) {
            visited[dataSec] = true;
            const uint8_t* ds = sectorPtr(img, dataSec);
            if (!ds) break;
            uint32_t dataSize = std::min<uint32_t>(488, readBE32(ds + 12));
            uint32_t toWrite = std::min<uint32_t>(remaining, dataSize);
            out.write(reinterpret_cast<const char*>(ds + 24), toWrite);
            remaining -= toWrite;
            dataSec = readBE32(ds + 16);
        }
    }
    return true;
}

bool extractDirRecursive(const std::vector<uint8_t>& img, bool isFfs, uint32_t dirSector, const fs::path& destDir, std::string& errorOut) {
    std::error_code ec;
    fs::create_directories(destDir, ec);
    auto entries = readDirEntries(img, dirSector, "");
    for (const auto& e : entries) {
        if (e.isDirectory) {
            if (!extractDirRecursive(img, isFfs, e.sector, destDir / e.name, errorOut)) return false;
        } else {
            if (!extractFileSector(img, isFfs, e.sector, destDir / e.name, errorOut)) return false;
        }
    }
    return true;
}

} // namespace

bool AmigaAdf::isAdfOrAdzPath(const std::string& path) {
    std::string lower = toLowerASCII(path);
    return lower.ends_with(".adf") || lower.ends_with(".adz");
}

std::string AmigaAdf::describeDiskSync(const std::string& archivePath) {
    std::vector<uint8_t> img;
    bool isFfs = false;
    std::string err;
    if (!loadAdfImage(archivePath, img, isFfs, err)) {
        return err;
    }
    uint32_t rootSec = static_cast<uint32_t>((img.size() / kSectorSize) / 2);
    const uint8_t* root = sectorPtr(img, rootSec);
    std::string volName = root ? readBString(root, 432, 30) : "AmigaDisk";
    auto entries = readDirEntries(img, rootSec, "");

    std::ostringstream ss;
    ss << "AmigaDOS Dyskietka: " << volName
       << " (" << (isFfs ? "FFS" : "OFS") << ", " << (img.size() / 1024) << " KB)\n"
       << "--------------------------------------------------\n";
    for (const auto& e : entries) {
        ss << (e.isDirectory ? "<DIR>     " : "          ")
           << (e.isDirectory ? "" : (formatExactBytes(e.byteSize) + " B  "))
           << e.name << "\n";
    }
    return ss.str();
}

std::vector<FileItem> AmigaAdf::listEntriesSync(
    const std::string& archivePath,
    const std::string& subdir,
    std::string& errorOut
) {
    std::vector<FileItem> items;
    std::vector<uint8_t> img;
    bool isFfs = false;
    if (!loadAdfImage(archivePath, img, isFfs, errorOut)) {
        return items;
    }

    uint32_t dirSec = resolveSubdirSector(img, subdir);
    if (dirSec == 0) {
        errorOut = "Nie znaleziono katalogu w obrazie ADF: " + subdir;
        return items;
    }

    FileItem up;
    up.path = "__MC_PARENT_ENTRY__";
    up.name = "..";
    up.displayStem = "..";
    up.posixPermissions = "drwxr-xr-x";
    up.typeDescription = subdir.empty() ? "Wyjdź z dyskietki ADF" : "Katalog nadrzędny";
    up.isParentEntry = true;
    up.isDirectory = true;
    items.push_back(std::move(up));

    std::string prefix = subdir;
    while (!prefix.empty() && prefix.front() == '/') prefix.erase(prefix.begin());
    while (!prefix.empty() && prefix.back() == '/') prefix.pop_back();

    for (const auto& e : readDirEntries(img, dirSec, prefix)) {
        FileItem item;
        item.name = e.name;
        item.path = e.fullInternalPath;
        item.isDirectory = e.isDirectory;
        item.modificationTime = e.modTime;
        item.posixPermissions = e.isDirectory ? "drwxr-xr-x" : "-rw-r--r--";
        if (e.isDirectory) {
            item.displayStem = e.name;
            item.typeDescription = "Folder (AmigaADF)";
        } else {
            item.size = static_cast<int64_t>(e.byteSize);
            auto dot = e.name.rfind('.');
            if (dot != std::string::npos && dot > 0 && dot + 1 < e.name.size()) {
                item.displayStem = e.name.substr(0, dot);
                item.fileExtension = e.name.substr(dot + 1);
            } else {
                item.displayStem = e.name;
            }
            item.typeDescription = isFfs ? "Plik (Amiga FFS)" : "Plik (Amiga OFS)";
        }
        items.push_back(std::move(item));
    }
    return items;
}

bool AmigaAdf::extractEntriesSync(
    const std::string& archivePath,
    const std::vector<std::string>& internalPaths,
    const std::string& destinationDirectory,
    std::string& errorOut
) {
    std::vector<uint8_t> img;
    bool isFfs = false;
    if (!loadAdfImage(archivePath, img, isFfs, errorOut)) {
        return false;
    }

    for (const auto& ip : internalPaths) {
        std::string clean = ip;
        while (!clean.empty() && clean.front() == '/') clean.erase(clean.begin());
        if (clean.empty()) continue;

        auto slash = clean.rfind('/');
        std::string parentSubdir = (slash == std::string::npos) ? "" : clean.substr(0, slash);
        std::string name = (slash == std::string::npos) ? clean : clean.substr(slash + 1);
        uint32_t parentSec = resolveSubdirSector(img, parentSubdir);
        if (parentSec == 0) continue;

        for (const auto& e : readDirEntries(img, parentSec, parentSubdir)) {
            if (e.name == name) {
                if (e.isDirectory) {
                    if (!extractDirRecursive(img, isFfs, e.sector, fs::path(destinationDirectory) / e.name, errorOut)) {
                        return false;
                    }
                } else {
                    if (!extractFileSector(img, isFfs, e.sector, fs::path(destinationDirectory) / e.name, errorOut)) {
                        return false;
                    }
                }
                break;
            }
        }
    }
    return true;
}

} // namespace mc
