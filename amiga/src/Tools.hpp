#pragma once

#include "Models.hpp"

namespace mcx {
namespace tools {

struct ViewerState {
    char filePath[512];
    uint8_t* data;
    uint32_t size;
    bool hexMode;
    bool wrapMode;
    int scrollLine;
    int totalLines;
    Vec<uint32_t> lineOffsets;
    char searchQuery[64];
    int matchLine;

    void Init();
    void Free();
    bool Load(const char* path, char* errOut, size_t errSize);
    void RebuildLines(int maxCols);
    void SearchNext();
};

struct EditorLine {
    char* text;
    int len;
    int cap;
};

struct EditorState {
    char filePath[512];
    Vec<EditorLine> lines;
    int cursorRow;
    int cursorCol;
    int scrollRow;
    int scrollCol;
    bool modified;

    void Init();
    void Free();
    bool Load(const char* path, char* errOut, size_t errSize);
    bool Save(char* errOut, size_t errSize);
    void InsertChar(char ch);
    void Backspace();
    void DeleteChar();
    void NewLine();
};

// Multi-rename pattern: [N] name, [E] ext, [C] counter
void FormatMultiRename(const char* origName, const char* pattern, int counter,
                       char* outName, size_t outSize);

} // namespace tools
} // namespace mcx
