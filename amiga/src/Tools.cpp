#include "Tools.hpp"

namespace mcx {
namespace tools {

void ViewerState::Init() {
    filePath[0] = '\0';
    data = nullptr;
    size = 0;
    hexMode = false;
    wrapMode = true;
    scrollLine = 0;
    totalLines = 0;
    searchQuery[0] = '\0';
    matchLine = -1;
}

void ViewerState::Free() {
    if (data) {
        FreeVec(data);
        data = nullptr;
    }
    size = 0;
    lineOffsets.Clear();
}

bool ViewerState::Load(const char* path, char* errOut, size_t errSize) {
    Free();
    SafeCopy(filePath, sizeof(filePath), path);

    BPTR fh = Open(path, MODE_OLDFILE);
    if (!fh) {
        snprintf(errOut, errSize, "Cannot open file (err %ld)", static_cast<long>(IoErr()));
        return false;
    }

    // Determine size via Seek
    Seek(fh, 0, OFFSET_END);
    LONG fileSize = Seek(fh, 0, OFFSET_BEGINNING);
    if (fileSize < 0) fileSize = 0;

    // Cap at 256 KB so stock 512KB/1MB Amigas don't run out of RAM
    constexpr LONG kMaxViewSize = 262144;
    if (fileSize > kMaxViewSize) fileSize = kMaxViewSize;

    data = static_cast<uint8_t*>(AllocVec(static_cast<ULONG>(fileSize + 1), MEMF_ANY));
    if (!data) {
        Close(fh);
        SafeCopy(errOut, errSize, "Out of memory for viewer");
        return false;
    }

    LONG rd = (fileSize > 0) ? Read(fh, data, fileSize) : 0;
    Close(fh);
    if (rd < 0) {
        Free();
        SafeCopy(errOut, errSize, "Read error");
        return false;
    }
    size = static_cast<uint32_t>(rd);
    data[size] = '\0';

    // Auto-detect binary -> HEX mode
    hexMode = false;
    uint32_t probe = Min<uint32_t>(size, 256);
    for (uint32_t i = 0; i < probe; ++i) {
        uint8_t c = data[i];
        if (c == 0 || (c < 9) || (c > 13 && c < 32)) {
            hexMode = true;
            break;
        }
    }

    scrollLine = 0;
    matchLine = -1;
    RebuildLines(78);
    return true;
}

void ViewerState::RebuildLines(int maxCols) {
    lineOffsets.Clear();
    if (hexMode) {
        totalLines = static_cast<int>((size + 15) / 16);
        if (totalLines == 0) totalLines = 1;
        return;
    }

    lineOffsets.PushBack(0);
    int col = 0;
    for (uint32_t i = 0; i < size; ++i) {
        uint8_t c = data[i];
        if (c == '\n') {
            if (i + 1 < size) lineOffsets.PushBack(i + 1);
            col = 0;
        } else if (c != '\r') {
            ++col;
            if (wrapMode && col >= maxCols && i + 1 < size && data[i + 1] != '\n') {
                lineOffsets.PushBack(i + 1);
                col = 0;
            }
        }
    }
    totalLines = static_cast<int>(lineOffsets.Size());
    if (totalLines == 0) totalLines = 1;
}

void ViewerState::SearchNext() {
    if (!searchQuery[0] || !data || size == 0) return;
    int start = (matchLine >= 0) ? (matchLine + 1) : scrollLine;
    if (hexMode) {
        uint32_t qlen = static_cast<uint32_t>(strlen(searchQuery));
        for (int line = start; line < totalLines; ++line) {
            uint32_t off = static_cast<uint32_t>(line) * 16;
            uint32_t end = Min(off + 16 + qlen, size);
            for (uint32_t p = off; p + qlen <= end; ++p) {
                if (StrNCaseCmp(reinterpret_cast<const char*>(data + p), searchQuery, qlen) == 0) {
                    matchLine = line;
                    scrollLine = line;
                    return;
                }
            }
        }
    } else {
        for (int line = start; line < totalLines; ++line) {
            uint32_t off = lineOffsets[static_cast<size_t>(line)];
            uint32_t end = (static_cast<size_t>(line + 1) < lineOffsets.Size())
                               ? lineOffsets[static_cast<size_t>(line + 1)]
                               : size;
            uint32_t len = end - off;
            uint32_t qlen = static_cast<uint32_t>(strlen(searchQuery));
            for (uint32_t p = 0; p + qlen <= len; ++p) {
                if (StrNCaseCmp(reinterpret_cast<const char*>(data + off + p), searchQuery, qlen) == 0) {
                    matchLine = line;
                    scrollLine = line;
                    return;
                }
            }
        }
    }
    matchLine = -1;
}

// --- Editor ---

static EditorLine MakeLine(const char* src, int len) {
    EditorLine l{};
    l.cap = Max(32, len + 16);
    l.text = static_cast<char*>(malloc(static_cast<size_t>(l.cap)));
    l.len = len;
    if (l.text) {
        if (len > 0 && src) memcpy(l.text, src, static_cast<size_t>(len));
        l.text[len] = '\0';
    }
    return l;
}

static bool EnsureLineCap(EditorLine& l, int needed) {
    if (needed + 1 <= l.cap) return true;
    int newCap = l.cap * 2;
    while (newCap < needed + 1) newCap *= 2;
    char* mem = static_cast<char*>(realloc(l.text, static_cast<size_t>(newCap)));
    if (!mem) return false;
    l.text = mem;
    l.cap = newCap;
    return true;
}

void EditorState::Init() {
    filePath[0] = '\0';
    cursorRow = 0;
    cursorCol = 0;
    scrollRow = 0;
    scrollCol = 0;
    modified = false;
}

void EditorState::Free() {
    for (size_t i = 0; i < lines.Size(); ++i) {
        if (lines[i].text) free(lines[i].text);
    }
    lines.Clear();
}

bool EditorState::Load(const char* path, char* errOut, size_t errSize) {
    Free();
    SafeCopy(filePath, sizeof(filePath), path);
    cursorRow = 0;
    cursorCol = 0;
    scrollRow = 0;
    scrollCol = 0;
    modified = false;

    BPTR fh = Open(path, MODE_OLDFILE);
    if (!fh) {
        // New file
        lines.PushBack(MakeLine("", 0));
        return true;
    }

    Seek(fh, 0, OFFSET_END);
    LONG fileSize = Seek(fh, 0, OFFSET_BEGINNING);
    if (fileSize < 0) fileSize = 0;
    if (fileSize > 131072) {
        Close(fh);
        SafeCopy(errOut, errSize, "File too large for editor (>128K)");
        return false;
    }

    char* buf = static_cast<char*>(AllocVec(static_cast<ULONG>(fileSize + 1), MEMF_ANY));
    if (!buf) {
        Close(fh);
        SafeCopy(errOut, errSize, "Out of memory");
        return false;
    }
    LONG rd = (fileSize > 0) ? Read(fh, buf, fileSize) : 0;
    Close(fh);
    if (rd < 0) {
        FreeVec(buf);
        SafeCopy(errOut, errSize, "Read error");
        return false;
    }
    buf[rd] = '\0';

    int start = 0;
    for (int i = 0; i < rd; ++i) {
        if (buf[i] == '\n') {
            int len = i - start;
            if (len > 0 && buf[start + len - 1] == '\r') --len;
            lines.PushBack(MakeLine(buf + start, len));
            start = i + 1;
        }
    }
    if (start < rd || lines.Empty()) {
        int len = static_cast<int>(rd) - start;
        if (len > 0 && buf[start + len - 1] == '\r') --len;
        lines.PushBack(MakeLine(buf + start, len));
    }

    FreeVec(buf);
    return true;
}

bool EditorState::Save(char* errOut, size_t errSize) {
    BPTR fh = Open(filePath, MODE_NEWFILE);
    if (!fh) {
        snprintf(errOut, errSize, "Save failed (err %ld)", static_cast<long>(IoErr()));
        return false;
    }

    for (size_t i = 0; i < lines.Size(); ++i) {
        if (lines[i].len > 0) {
            if (Write(fh, lines[i].text, lines[i].len) != lines[i].len) {
                Close(fh);
                SafeCopy(errOut, errSize, "Write error");
                return false;
            }
        }
        if (i + 1 < lines.Size()) {
            char nl = '\n';
            Write(fh, &nl, 1);
        }
    }
    Close(fh);
    modified = false;
    return true;
}

void EditorState::InsertChar(char ch) {
    if (cursorRow < 0 || static_cast<size_t>(cursorRow) >= lines.Size()) return;
    EditorLine& l = lines[static_cast<size_t>(cursorRow)];
    if (!EnsureLineCap(l, l.len + 1)) return;
    for (int i = l.len; i >= cursorCol; --i) {
        l.text[i + 1] = l.text[i];
    }
    l.text[cursorCol] = ch;
    ++l.len;
    ++cursorCol;
    modified = true;
}

void EditorState::Backspace() {
    if (cursorRow < 0 || static_cast<size_t>(cursorRow) >= lines.Size()) return;
    if (cursorCol > 0) {
        EditorLine& l = lines[static_cast<size_t>(cursorRow)];
        for (int i = cursorCol - 1; i < l.len; ++i) {
            l.text[i] = l.text[i + 1];
        }
        --l.len;
        --cursorCol;
        modified = true;
    } else if (cursorRow > 0) {
        EditorLine& prev = lines[static_cast<size_t>(cursorRow - 1)];
        EditorLine& cur = lines[static_cast<size_t>(cursorRow)];
        int oldPrevLen = prev.len;
        if (EnsureLineCap(prev, prev.len + cur.len)) {
            memcpy(prev.text + prev.len, cur.text, static_cast<size_t>(cur.len));
            prev.len += cur.len;
            prev.text[prev.len] = '\0';
            free(cur.text);
            lines.Erase(static_cast<size_t>(cursorRow));
            --cursorRow;
            cursorCol = oldPrevLen;
            modified = true;
        }
    }
}

void EditorState::DeleteChar() {
    if (cursorRow < 0 || static_cast<size_t>(cursorRow) >= lines.Size()) return;
    EditorLine& l = lines[static_cast<size_t>(cursorRow)];
    if (cursorCol < l.len) {
        for (int i = cursorCol; i < l.len; ++i) {
            l.text[i] = l.text[i + 1];
        }
        --l.len;
        modified = true;
    } else if (static_cast<size_t>(cursorRow + 1) < lines.Size()) {
        EditorLine& next = lines[static_cast<size_t>(cursorRow + 1)];
        if (EnsureLineCap(l, l.len + next.len)) {
            memcpy(l.text + l.len, next.text, static_cast<size_t>(next.len));
            l.len += next.len;
            l.text[l.len] = '\0';
            free(next.text);
            lines.Erase(static_cast<size_t>(cursorRow + 1));
            modified = true;
        }
    }
}

void EditorState::NewLine() {
    if (cursorRow < 0 || static_cast<size_t>(cursorRow) >= lines.Size()) return;
    EditorLine& cur = lines[static_cast<size_t>(cursorRow)];
    int tailLen = cur.len - cursorCol;
    EditorLine nl = MakeLine(cur.text + cursorCol, tailLen);
    cur.len = cursorCol;
    cur.text[cur.len] = '\0';

    // Insert nl at cursorRow + 1
    lines.PushBack(MakeLine("", 0));
    for (size_t i = lines.Size() - 1; i > static_cast<size_t>(cursorRow + 1); --i) {
        lines[i] = lines[i - 1];
    }
    lines[static_cast<size_t>(cursorRow + 1)] = nl;
    ++cursorRow;
    cursorCol = 0;
    modified = true;
}

void FormatMultiRename(const char* origName, const char* pattern, int counter,
                       char* outName, size_t outSize) {
    char stem[112];
    char ext[32];
    const char* dot = strrchr(origName, '.');
    if (dot && dot != origName) {
        size_t slen = static_cast<size_t>(dot - origName);
        if (slen >= sizeof(stem)) slen = sizeof(stem) - 1;
        memcpy(stem, origName, slen);
        stem[slen] = '\0';
        SafeCopy(ext, sizeof(ext), dot + 1);
    } else {
        SafeCopy(stem, sizeof(stem), origName);
        ext[0] = '\0';
    }

    size_t outIdx = 0;
    for (size_t i = 0; pattern[i] && outIdx + 1 < outSize; ++i) {
        if (StrNCaseCmp(pattern + i, "[N]", 3) == 0) {
            for (size_t j = 0; stem[j] && outIdx + 1 < outSize; ++j) outName[outIdx++] = stem[j];
            i += 2;
        } else if (StrNCaseCmp(pattern + i, "[E]", 3) == 0) {
            for (size_t j = 0; ext[j] && outIdx + 1 < outSize; ++j) outName[outIdx++] = ext[j];
            i += 2;
        } else if (StrNCaseCmp(pattern + i, "[C]", 3) == 0) {
            char num[16];
            snprintf(num, sizeof(num), "%03d", counter);
            for (size_t j = 0; num[j] && outIdx + 1 < outSize; ++j) outName[outIdx++] = num[j];
            i += 2;
        } else {
            outName[outIdx++] = pattern[i];
        }
    }
    outName[outIdx] = '\0';
}

} // namespace tools
} // namespace mcx
