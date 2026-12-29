#pragma once

#include <exec/types.h>
#include <exec/memory.h>
#include <exec/execbase.h>
#include <dos/dos.h>
#include <dos/dosextens.h>
#include <dos/dostags.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <graphics/gfx.h>
#include <graphics/gfxbase.h>
#include <graphics/rastport.h>
#include <graphics/text.h>
#include <devices/inputevent.h>
#include <libraries/gadtools.h>
#include <workbench/startup.h>
#include <workbench/workbench.h>

#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/keymap.h>
#include <proto/gadtools.h>
#include <proto/icon.h>

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

namespace mcx {

template <typename T>
inline T Min(T a, T b) { return (a < b) ? a : b; }

template <typename T>
inline T Max(T a, T b) { return (a > b) ? a : b; }

template <typename T>
inline T Clamp(T v, T lo, T hi) { return (v < lo) ? lo : ((v > hi) ? hi : v); }

inline char ToLowerChar(char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
}

inline int StrCaseCmp(const char* a, const char* b) {
    while (*a && *b) {
        char ca = ToLowerChar(*a);
        char cb = ToLowerChar(*b);
        if (ca != cb) return static_cast<unsigned char>(ca) - static_cast<unsigned char>(cb);
        ++a;
        ++b;
    }
    return static_cast<unsigned char>(ToLowerChar(*a)) - static_cast<unsigned char>(ToLowerChar(*b));
}

inline int StrNCaseCmp(const char* a, const char* b, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        if (!a[i] || !b[i]) {
            return static_cast<unsigned char>(ToLowerChar(a[i])) -
                   static_cast<unsigned char>(ToLowerChar(b[i]));
        }
        char ca = ToLowerChar(a[i]);
        char cb = ToLowerChar(b[i]);
        if (ca != cb) return static_cast<unsigned char>(ca) - static_cast<unsigned char>(cb);
    }
    return 0;
}

inline const char* StrCaseStr(const char* haystack, const char* needle) {
    if (!*needle) return haystack;
    size_t nlen = strlen(needle);
    for (const char* p = haystack; *p; ++p) {
        if (StrNCaseCmp(p, needle, nlen) == 0) return p;
    }
    return nullptr;
}

inline void SafeCopy(char* dst, size_t dstSize, const char* src) {
    if (!dst || dstSize == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t i = 0;
    while (i + 1 < dstSize && src[i] != '\0') {
        dst[i] = src[i];
        ++i;
    }
    dst[i] = '\0';
}

// Glob wildcard matching (* and ?) case-insensitive
inline bool WildMatch(const char* pattern, const char* text) {
    if (!pattern || !*pattern) return true;
    const char* p = pattern;
    const char* t = text;
    const char* star = nullptr;
    const char* ss = nullptr;

    while (*t) {
        if (*p == '*') {
            star = p++;
            ss = t;
        } else if (*p == '?' || ToLowerChar(*p) == ToLowerChar(*t)) {
            ++p;
            ++t;
        } else if (star) {
            p = star + 1;
            t = ++ss;
        } else {
            return false;
        }
    }
    while (*p == '*') ++p;
    return *p == '\0';
}

inline void FormatSize(uint32_t bytes, char* out, size_t outSize) {
    if (bytes < 1024) {
        snprintf(out, outSize, "%luB", static_cast<unsigned long>(bytes));
    } else if (bytes < 1024UL * 1024UL) {
        uint32_t kb = (bytes + 512) / 1024;
        snprintf(out, outSize, "%luK", static_cast<unsigned long>(kb));
    } else {
        uint32_t mb10 = (bytes / (1024UL * 102UL));
        snprintf(out, outSize, "%lu.%luM",
                 static_cast<unsigned long>(mb10 / 10),
                 static_cast<unsigned long>(mb10 % 10));
    }
}

inline void FormatProtection(LONG prot, char* out, size_t outSize) {
    // Amiga protection bits: H S P A R W E D
    // Note: R W E D are active-low in AmigaDOS!
    if (outSize < 9) return;
    out[0] = (prot & FIBF_HOLD) ? 'h' : '-';
    out[1] = (prot & FIBF_SCRIPT) ? 's' : '-';
    out[2] = (prot & FIBF_PURE) ? 'p' : '-';
    out[3] = (prot & FIBF_ARCHIVE) ? 'a' : '-';
    out[4] = (prot & FIBF_READ) ? '-' : 'r';
    out[5] = (prot & FIBF_WRITE) ? '-' : 'w';
    out[6] = (prot & FIBF_EXECUTE) ? '-' : 'e';
    out[7] = (prot & FIBF_DELETE) ? '-' : 'd';
    out[8] = '\0';
}

inline void FormatAmigaDate(const struct DateStamp& ds, char* out, size_t outSize) {
    // ds_Days is days since 1978-01-01
    LONG days = ds.ds_Days;
    int year = 1978;
    while (true) {
        bool leap = (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0));
        int ydays = leap ? 366 : 365;
        if (days < ydays) break;
        days -= ydays;
        ++year;
    }
    static const int mdays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    bool leap = (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0));
    int month = 0;
    while (month < 11) {
        int d = mdays[month] + ((month == 1 && leap) ? 1 : 0);
        if (days < d) break;
        days -= d;
        ++month;
    }
    int day = static_cast<int>(days) + 1;
    int hh = static_cast<int>(ds.ds_Minute / 60);
    int mm = static_cast<int>(ds.ds_Minute % 60);
    snprintf(out, outSize, "%02d-%02d-%02d %02d:%02d",
             year % 100, month + 1, day, hh, mm);
}

} // namespace mcx
