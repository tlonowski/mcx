#pragma once

#include "Models.hpp"

#include <string>
#include <vector>

namespace mc {

class AmigaAdf {
public:
    static bool isAdfOrAdzPath(const std::string& path);
    static std::string describeDiskSync(const std::string& archivePath);
    static std::vector<FileItem> listEntriesSync(
        const std::string& archivePath,
        const std::string& subdir,
        std::string& errorOut
    );
    static bool extractEntriesSync(
        const std::string& archivePath,
        const std::vector<std::string>& internalPaths,
        const std::string& destinationDirectory,
        std::string& errorOut
    );
};

} // namespace mc
