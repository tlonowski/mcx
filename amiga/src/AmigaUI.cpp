#include "AmigaUI.hpp"
#include "AmigaFS.hpp"
#include "AmigaFTP.hpp"
#include "AmigaFont8x16.hpp"
#include <graphics/text.h>

extern struct Library* GadToolsBase;
extern struct Library* IconBase;

namespace mcx {
namespace ui {

// Rawkey constants (Amiga hardware scan codes)
static constexpr UWORD RAW_SPACE     = 0x40;
static constexpr UWORD RAW_BACKSPACE = 0x41;
static constexpr UWORD RAW_TAB       = 0x42;
static constexpr UWORD RAW_ENTER     = 0x43; // Num Enter
static constexpr UWORD RAW_RETURN    = 0x44;
static constexpr UWORD RAW_ESC       = 0x45;
static constexpr UWORD RAW_DEL       = 0x46;
static constexpr UWORD RAW_UP        = 0x4C;
static constexpr UWORD RAW_DOWN      = 0x4D;
static constexpr UWORD RAW_RIGHT     = 0x4E;
static constexpr UWORD RAW_LEFT      = 0x4F;
static constexpr UWORD RAW_F1        = 0x50;
static constexpr UWORD RAW_F2        = 0x51;
static constexpr UWORD RAW_F3        = 0x52;
static constexpr UWORD RAW_F4        = 0x53;
static constexpr UWORD RAW_F5        = 0x54;
static constexpr UWORD RAW_F6        = 0x55;
static constexpr UWORD RAW_F7        = 0x56;
static constexpr UWORD RAW_F8        = 0x57;
static constexpr UWORD RAW_F9        = 0x58;
static constexpr UWORD RAW_F10       = 0x59;
static constexpr UWORD RAW_HELP      = 0x5F;

// 16-color OCS/ECS 12-bit RGB palette matching mcx Monokai + MC
static const UWORD kPalette[16] = {
    0x222, // 0: PEN_BG_BAR      (#1E1F1C)
    0x139, // 1: PEN_PANEL_ACT   (#0E358A)
    0x123, // 2: PEN_PANEL_INACT (#121E36)
    0x29A, // 3: PEN_CURSOR      (#22989C)
    0xEEF, // 4: PEN_WHITE       (#E8F0FA)
    0xFE6, // 5: PEN_YELLOW      (#F5E86B)
    0x6DF, // 6: PEN_CYAN        (#66D9EF)
    0xF27, // 7: PEN_RED         (#F92672)
    0xAE3, // 8: PEN_GREEN       (#A6E22E)
    0xF92, // 9: PEN_ORANGE      (#FD971F)
    0xA8F, // 10: PEN_PURPLE     (#AE81FF)
    0x9AC, // 11: PEN_MUTED      (#90A6C2)
    0x332, // 12: PEN_POPUP      (#2D2E27)
    0x443, // 13: PEN_BTN        (#383830)
    0x554, // 14: PEN_BORDER     (#49483E)
    0x69E  // 15: PEN_GRID       (#6B9CE2)
};

AmigaUI::AmigaUI()
    : screen_(nullptr),
      window_(nullptr),
      rp_(nullptr),
      font_(nullptr),
      wbMode_(false),
      originX_(0),
      originY_(0),
      visualInfo_(nullptr),
      menuStrip_(nullptr),
      cols_(80),
      rows_(31),
      listRows_(24),
      charH_(16),
      baseline_(12),
      customFont_(false),
      chipFontData_(nullptr),
      fontLocData_(nullptr),
      fullRedraw_(true),
      lastActivePanel_(-1),
      lastClickSec_(0),
      lastClickMicro_(0),
      lastClickRow_(-1),
      lastClickPanel_(-1),
      escPrefix_(false),
      escSec_(0),
      escMicro_(0) {
    wbPens_[0] = 0; wbPens_[1] = 1; wbPens_[2] = 2; wbPens_[3] = 3;
    viewer_.Init();
    editor_.Init();
    quickViewPath_[0] = '\0';
}

AmigaUI::~AmigaUI() {
    Shutdown();
}

static const struct NewMenu kWbNewMenus[] = {
    { NM_TITLE, const_cast<STRPTR>("Left"), nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Sort by Name"),       nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Sort by Extension"),  nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Sort by Size"),       nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Sort by Date"),       nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Reverse Sort Order"), nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Filter Mask..."),     nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Info Panel"),         const_cast<STRPTR>("I"), 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("QuickView"),          const_cast<STRPTR>("Q"), 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Show Volumes List"),  nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Rescan Panel"),       const_cast<STRPTR>("R"), 0, 0, nullptr },

    { NM_TITLE, const_cast<STRPTR>("File"), nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("View (F3)"),          nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Edit (F4)"),          nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("New File"),           nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Copy (F5)"),          nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Move (F6)"),          nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Rename"),             nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Make Dir (F7)"),      nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Delete (F8)"),        nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Attributes"),         nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Pack .lha"),          nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("CRC-32 Checksum"),    nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Quit (F10)"),         nullptr, 0, 0, nullptr },

    { NM_TITLE, const_cast<STRPTR>("Command"), nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("User Menu (F2)"),     nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Search Files"),       const_cast<STRPTR>("F"), 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Compare Dirs"),       nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Disk Usage ncdu"),    nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Connect FTP"),        const_cast<STRPTR>("K"), 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Open AmigaShell"),    const_cast<STRPTR>("O"), 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Directory Hotlist"),  const_cast<STRPTR>("D"), 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Swap Panels"),        const_cast<STRPTR>("U"), 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Target = Source"),    nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Make Assign..."),     nullptr, 0, 0, nullptr },

    { NM_TITLE, const_cast<STRPTR>("Options"), nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Sort Active: Name"),      nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Sort Active: Extension"), nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Sort Active: Size"),      nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Sort Active: Date"),      nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Reverse Sort Order"),     nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Help & Shortcuts (F1)"),  nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Save Setup (ENVARC:)"),   nullptr, 0, 0, nullptr },

    { NM_TITLE, const_cast<STRPTR>("Right"), nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Sort by Name"),       nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Sort by Extension"),  nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Sort by Size"),       nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Sort by Date"),       nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Reverse Sort Order"), nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Filter Mask..."),     nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Info Panel"),         nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("QuickView"),          nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Show Volumes List"),  nullptr, 0, 0, nullptr },
    { NM_ITEM,  const_cast<STRPTR>("Rescan Panel"),       nullptr, 0, 0, nullptr },

    { NM_END,   nullptr, nullptr, 0, 0, nullptr }
};

bool AmigaUI::Init(AppState& app, bool wbMode) {
    wbMode_ = wbMode;

    static struct TextAttr topazAttr = {
        const_cast<STRPTR>("topaz.font"),
        8,
        FS_NORMAL,
        FPF_ROMFONT
    };
    static struct TextAttr mcxAttr = {
        const_cast<STRPTR>("mcxterm.font"),
        12,
        FS_NORMAL,
        FPF_DESIGNED
    };

    auto initEmbeddedFont = [&]() -> bool {
        if (customFont_) return true;
        constexpr int kFontMod = 98;
        chipFontData_ = static_cast<uint8_t*>(AllocMem(kFontMod * 12, MEMF_CHIP | MEMF_CLEAR));
        fontLocData_ = static_cast<uint16_t*>(AllocMem(97 * 4, MEMF_PUBLIC | MEMF_CLEAR));
        struct TextFont* tf = static_cast<struct TextFont*>(AllocMem(sizeof(struct TextFont), MEMF_PUBLIC | MEMF_CLEAR));
        if (chipFontData_ && fontLocData_ && tf) {
            for (int ch = 0; ch < 96; ++ch) {
                for (int y = 0; y < 12; ++y) {
                    chipFontData_[y * kFontMod + ch] = kFont8x16[ch][y];
                }
                fontLocData_[ch * 2] = static_cast<uint16_t>(ch * 8);
                fontLocData_[ch * 2 + 1] = 8;
            }
            fontLocData_[96 * 2] = 0;
            fontLocData_[96 * 2 + 1] = 8;

            tf->tf_Message.mn_Node.ln_Type = NT_FONT;
            tf->tf_Message.mn_Node.ln_Name = const_cast<STRPTR>("mcxterm.font");
            tf->tf_Message.mn_Length = sizeof(struct TextFont);
            tf->tf_YSize = 12;
            tf->tf_Style = FS_NORMAL;
            tf->tf_Flags = FPF_DESIGNED;
            tf->tf_XSize = 8;
            tf->tf_Baseline = 9;
            tf->tf_BoldSmear = 1;
            tf->tf_LoChar = 32;
            tf->tf_HiChar = 127;
            tf->tf_CharData = chipFontData_;
            tf->tf_Modulo = kFontMod;
            tf->tf_CharLoc = fontLocData_;
            tf->tf_Extension = nullptr;

            if (ExtendFont(tf, nullptr)) {
                font_ = tf;
                customFont_ = true;
                AddFont(font_);
                return true;
            }
            FreeMem(tf, sizeof(struct TextFont));
        }
        if (chipFontData_) { FreeMem(chipFontData_, kFontMod * 12); chipFontData_ = nullptr; }
        if (fontLocData_) { FreeMem(fontLocData_, 97 * 4); fontLocData_ = nullptr; }
        return false;
    };

    if (wbMode_) {
        struct Screen* wbScr = LockPubScreen(nullptr);
        if (!wbScr) return false;

        struct DrawInfo* di = GetScreenDrawInfo(wbScr);
        if (di) {
            wbPens_[0] = di->dri_Pens[BACKGROUNDPEN];
            wbPens_[1] = di->dri_Pens[TEXTPEN];
            wbPens_[2] = di->dri_Pens[SHINEPEN];
            wbPens_[3] = di->dri_Pens[FILLPEN];
            FreeScreenDrawInfo(wbScr, di);
        }

        UWORD desiredW = 640 + wbScr->WBorLeft + wbScr->WBorRight;
        UWORD winW = Min<UWORD>(wbScr->Width, desiredW);
        UWORD desiredH = (wbScr->Height >= 400) ? 390 : (wbScr->Height - wbScr->BarHeight - 2);
        UWORD winH = Clamp<UWORD>(desiredH, 160, wbScr->Height);
        UWORD topY = Min<UWORD>(wbScr->BarHeight + 1, static_cast<UWORD>(wbScr->Height - winH));

        window_ = OpenWindowTags(nullptr,
            WA_Left, 0,
            WA_Top, topY,
            WA_Width, winW,
            WA_Height, winH,
            WA_MinWidth, 340,
            WA_MinHeight, 140,
            WA_MaxWidth, ~0,
            WA_MaxHeight, ~0,
            WA_Title, reinterpret_cast<ULONG>("mcx Amiga 1.0.17 (Workbench)"),
            WA_PubScreen, reinterpret_cast<ULONG>(wbScr),
            WA_Flags, WFLG_DRAGBAR | WFLG_DEPTHGADGET | WFLG_CLOSEGADGET |
                      WFLG_SIZEGADGET | WFLG_ACTIVATE | WFLG_SMART_REFRESH | WFLG_NEWLOOKMENUS,
            WA_IDCMP, IDCMP_RAWKEY | IDCMP_MOUSEBUTTONS | IDCMP_MOUSEMOVE | IDCMP_ACTIVEWINDOW |
                      IDCMP_CLOSEWINDOW | IDCMP_NEWSIZE | IDCMP_MENUPICK,
            TAG_DONE);

        if (window_ && GadToolsBase) {
            visualInfo_ = GetVisualInfoA(wbScr, nullptr);
            if (visualInfo_) {
                menuStrip_ = CreateMenusA(const_cast<struct NewMenu*>(kWbNewMenus), nullptr);
                if (menuStrip_) {
                    if (LayoutMenusA(menuStrip_, visualInfo_, nullptr)) {
                        SetMenuStrip(window_, menuStrip_);
                    } else {
                        FreeMenus(menuStrip_);
                        menuStrip_ = nullptr;
                    }
                }
            }
        }

        UnlockPubScreen(nullptr, wbScr);
        if (!window_) return false;

        originX_ = window_->BorderLeft;
        originY_ = window_->BorderTop;
        charH_ = (winH >= 360) ? 12 : 8;
        baseline_ = (charH_ == 12) ? 9 : 6;

        int innerW = window_->Width - window_->BorderLeft - window_->BorderRight;
        int innerH = window_->Height - window_->BorderTop - window_->BorderBottom;
        cols_ = Clamp(innerW / 8, 40, 80);
        rows_ = Max(12, innerH / charH_);
        listRows_ = rows_ - 7;
    } else {
        BOOL isPal = (GfxBase->DisplayFlags & PAL) ? TRUE : FALSE;
        ULONG displayId = isPal ? (PAL_MONITOR_ID | HIRESLACE_KEY) : (NTSC_MONITOR_ID | HIRESLACE_KEY);
        UWORD scrH = isPal ? 512 : 400;

        // Prefer non-interlaced VGA Productivity (640x480) on AGA / RTG to avoid interlace scanlines
        if (ModeNotAvailable(VGAPRODUCT_KEY) == 0) {
            displayId = VGAPRODUCT_KEY;
            scrH = 480;
        }

        static UWORD pens[] = {
            PEN_WHITE,      // DETAILPEN
            PEN_BG_BAR,     // BLOCKPEN
            PEN_WHITE,      // TEXTPEN
            PEN_CYAN,       // SHINEPEN
            PEN_BORDER,     // SHADOWPEN
            PEN_CURSOR,     // FILLPEN
            PEN_WHITE,      // FILLTEXTPEN
            PEN_BG_BAR,     // BACKGROUNDPEN
            PEN_YELLOW,     // HIGHLIGHTTEXTPEN
            PEN_WHITE,      // BARDETAILPEN
            PEN_BG_BAR,     // BARBLOCKPEN
            PEN_CYAN,       // BARTRIM
            static_cast<UWORD>(~0)
        };

        bool hasMcxFont = initEmbeddedFont();
        screen_ = OpenScreenTags(nullptr,
            SA_Width, 640,
            SA_Height, scrH,
            SA_Depth, 4,
            SA_Title, reinterpret_cast<ULONG>("mcx Amiga 1.0.17  (drag bar down / LAmiga+M)"),
            SA_DisplayID, displayId,
            SA_Font, reinterpret_cast<ULONG>(hasMcxFont ? &mcxAttr : &topazAttr),
            SA_Pens, reinterpret_cast<ULONG>(pens),
            SA_ShowTitle, TRUE,
            SA_Draggable, TRUE,
            SA_Quiet, FALSE,
            TAG_DONE);

        if (!screen_) {
            scrH = isPal ? 256 : 200;
            screen_ = OpenScreenTags(nullptr,
                SA_Width, 640,
                SA_Height, scrH,
                SA_Depth, 4,
                SA_Title, reinterpret_cast<ULONG>("mcx Amiga 1.0.17  (drag bar down / LAmiga+M)"),
                SA_DisplayID, isPal ? (PAL_MONITOR_ID | HIRES_KEY) : (NTSC_MONITOR_ID | HIRES_KEY),
                SA_Font, reinterpret_cast<ULONG>(&topazAttr),
                SA_Pens, reinterpret_cast<ULONG>(pens),
                SA_ShowTitle, TRUE,
                SA_Draggable, TRUE,
                SA_Quiet, FALSE,
                TAG_DONE);
            if (!screen_) return false;
            charH_ = 8;
            baseline_ = 6;
        } else {
            charH_ = 12;
            baseline_ = 9;
        }

        LoadRGB4(&screen_->ViewPort, const_cast<UWORD*>(kPalette), 16);

        UWORD barH = screen_->BarHeight + 1;
        UWORD winH = scrH - barH;
        originX_ = 0;
        originY_ = 0;
        cols_ = 80;
        rows_ = winH / charH_;
        listRows_ = rows_ - 7; // TopBar(1) + Path(1) + ColHdr(1) + Footer(1) + Status(1) + Cmd(1) + FKey(1)

        window_ = OpenWindowTags(nullptr,
            WA_Left, 0,
            WA_Top, barH,
            WA_Width, 640,
            WA_Height, winH,
            WA_CustomScreen, reinterpret_cast<ULONG>(screen_),
            WA_Backdrop, TRUE,
            WA_Borderless, TRUE,
            WA_Activate, TRUE,
            WA_RMBTrap, TRUE,
            WA_IDCMP, IDCMP_RAWKEY | IDCMP_MOUSEBUTTONS | IDCMP_MOUSEMOVE | IDCMP_ACTIVEWINDOW,
            TAG_DONE);

        if (!window_) {
            CloseScreen(screen_);
            screen_ = nullptr;
            return false;
        }
    }

    int winH = window_->Height - window_->BorderTop - window_->BorderBottom;

    rp_ = window_->RPort;
    if (charH_ == 12 && initEmbeddedFont()) {
        SetFont(rp_, font_);
    } else {
        if (charH_ == 12) {
            charH_ = 8;
            baseline_ = 6;
            rows_ = winH / charH_;
            listRows_ = rows_ - 7;
        }
        if (!customFont_) {
            font_ = OpenFont(&topazAttr);
            if (font_) SetFont(rp_, font_);
        }
    }
    SetDrMd(rp_, JAM2);

    RefreshPanel(app, 0);
    RefreshPanel(app, 1);
    return true;
}

void AmigaUI::Shutdown() {
    viewer_.Free();
    editor_.Free();
    if (window_) {
        if (menuStrip_) {
            ClearMenuStrip(window_);
            if (GadToolsBase) FreeMenus(menuStrip_);
            menuStrip_ = nullptr;
        }
        CloseWindow(window_);
        window_ = nullptr;
    }
    if (visualInfo_ && GadToolsBase) {
        FreeVisualInfo(visualInfo_);
        visualInfo_ = nullptr;
    }
    if (screen_) {
        CloseScreen(screen_);
        screen_ = nullptr;
    }
    if (font_) {
        if (customFont_) {
            RemFont(font_);
            StripFont(font_);
            FreeMem(font_, sizeof(struct TextFont));
        } else {
            CloseFont(font_);
        }
        font_ = nullptr;
    }
    customFont_ = false;
    if (chipFontData_) {
        FreeMem(chipFontData_, 98 * 12);
        chipFontData_ = nullptr;
    }
    if (fontLocData_) {
        FreeMem(fontLocData_, 97 * 4);
        fontLocData_ = nullptr;
    }
    rp_ = nullptr;
}

UBYTE AmigaUI::MapPen(UBYTE pen) const {
    if (!wbMode_) return pen;
    switch (pen) {
        case PEN_BG_BAR:
        case PEN_PANEL_INACT:
        case PEN_POPUP:
        case PEN_BTN:
            return static_cast<UBYTE>(wbPens_[0]); // Workbench background gray
        case PEN_PANEL_ACT:
        case PEN_GRID:
            return static_cast<UBYTE>(wbPens_[3]); // Workbench fill blue
        case PEN_CURSOR:
            return static_cast<UBYTE>(wbPens_[2]); // High-contrast white bar on blue/gray
        case PEN_BORDER:
        case PEN_MUTED:
            return static_cast<UBYTE>(wbPens_[1]); // Workbench text/shadow black
        case PEN_WHITE:
        case PEN_YELLOW:
        case PEN_CYAN:
        case PEN_RED:
        case PEN_GREEN:
        case PEN_ORANGE:
        case PEN_PURPLE:
        default:
            return static_cast<UBYTE>(wbPens_[2]); // Workbench shine/white
    }
}

void AmigaUI::MapColorPair(UBYTE fg, UBYTE bg, UBYTE& outFg, UBYTE& outBg) const {
    if (!wbMode_) {
        outFg = fg;
        outBg = bg;
        return;
    }
    outBg = MapPen(bg);
    outFg = MapPen(fg);
    // Ensure high contrast on 4-color Workbench screens
    if (outBg == wbPens_[0]) {
        // Gray background -> black text for normal/white, blue for highlights
        if (fg == PEN_YELLOW || fg == PEN_CYAN || fg == PEN_GREEN) {
            outFg = static_cast<UBYTE>(wbPens_[3]);
        } else {
            outFg = static_cast<UBYTE>(wbPens_[1]);
        }
    } else if (outBg == wbPens_[2]) {
        // White background (active cursor bar, active path bar, menu highlight) -> black text, blue for selected
        outFg = (fg == PEN_YELLOW) ? static_cast<UBYTE>(wbPens_[3]) : static_cast<UBYTE>(wbPens_[1]);
    } else if (outBg == wbPens_[3]) {
        // Blue background -> white text (avoid blue-on-blue)
        outFg = (fg == PEN_YELLOW) ? static_cast<UBYTE>(wbPens_[1]) : static_cast<UBYTE>(wbPens_[2]);
    } else if (outBg == wbPens_[1]) {
        // Black background (inactive cursor) -> white text
        outFg = static_cast<UBYTE>(wbPens_[2]);
    }
    if (outFg == outBg) {
        outFg = (outBg == wbPens_[1]) ? static_cast<UBYTE>(wbPens_[2]) : static_cast<UBYTE>(wbPens_[1]);
    }
}

void AmigaUI::FillRectChars(int cx, int cy, int cw, int ch, UBYTE pen) {
    if (cw <= 0 || ch <= 0) return;
    SetAPen(rp_, MapPen(pen));
    int x0 = originX_ + cx * 8;
    int y0 = originY_ + cy * charH_;
    int x1 = originX_ + (cx + cw) * 8 - 1;
    int y1 = originY_ + (cy + ch) * charH_ - 1;
    RectFill(rp_, x0, y0, x1, y1);
}

void AmigaUI::DrawTextAt(int cx, int cy, const char* text, int maxChars, UBYTE fg, UBYTE bg) {
    if (!text || maxChars <= 0) return;
    char buf[84];
    int len = 0;
    while (len < maxChars && len < 80 && text[len]) {
        char c = text[len];
        buf[len] = (static_cast<unsigned char>(c) >= 32 && static_cast<unsigned char>(c) < 127) ? c : '?';
        ++len;
    }
    while (len < maxChars && len < 80) {
        buf[len++] = ' ';
    }
    UBYTE mFg, mBg;
    MapColorPair(fg, bg, mFg, mBg);
    SetAPen(rp_, mFg);
    SetBPen(rp_, mBg);
    Move(rp_, originX_ + cx * 8, originY_ + cy * charH_ + baseline_);
    Text(rp_, buf, len);
}

void AmigaUI::DrawBorderOnly(int cx, int cy, int cw, int ch, UBYTE borderPen) {
    int x0 = originX_ + cx * 8 + 2;
    int y0 = originY_ + cy * charH_ + 2;
    int x1 = originX_ + (cx + cw) * 8 - 3;
    int y1 = originY_ + (cy + ch) * charH_ - 3;
    SetAPen(rp_, MapPen(borderPen));
    Move(rp_, x0, y0);
    Draw(rp_, x1, y0);
    Draw(rp_, x1, y1);
    Draw(rp_, x0, y1);
    Draw(rp_, x0, y0);
}

void AmigaUI::DrawBox(int cx, int cy, int cw, int ch, UBYTE borderPen, UBYTE fillPen, const char* title) {
    if (fillPen == PEN_POPUP) fullRedraw_ = true;
    FillRectChars(cx, cy, cw, ch, fillPen);
    DrawBorderOnly(cx, cy, cw, ch, borderPen);

    if (title && *title) {
        int tlen = static_cast<int>(strlen(title));
        int tx = cx + Max(2, (cw - tlen - 2) / 2);
        char tbuf[64];
        snprintf(tbuf, sizeof(tbuf), " %s ", title);
        DrawTextAt(tx, cy, tbuf, Min(cw - 4, static_cast<int>(strlen(tbuf))), PEN_YELLOW, fillPen);
    }
}

void AmigaUI::DrawButton(int cx, int cy, int cw, const char* label, bool highlighted, bool pressed) {
    UBYTE bg = pressed ? PEN_PANEL_INACT : (highlighted ? PEN_CURSOR : PEN_BTN);
    UBYTE fg = pressed ? PEN_WHITE : (highlighted ? PEN_YELLOW : PEN_WHITE);
    int padY = (charH_ >= 12) ? 3 : 2;
    int x0 = originX_ + cx * 8;
    int y0 = originY_ + cy * charH_ - padY;
    int x1 = originX_ + (cx + cw) * 8 - 1;
    int y1 = originY_ + (cy + 1) * charH_ - 1 + padY;

    UBYTE mFg, mBg;
    MapColorPair(fg, bg, mFg, mBg);
    SetAPen(rp_, mBg);
    RectFill(rp_, x0, y0, x1, y1);

    int len = static_cast<int>(strlen(label));
    char buf[40];
    int inner = Min(cw, static_cast<int>(sizeof(buf) - 1));
    int padLeft = Max(0, (inner - len) / 2);
    for (int i = 0; i < inner; ++i) {
        int idx = i - padLeft;
        buf[i] = (idx >= 0 && idx < len) ? label[idx] : ' ';
    }
    buf[inner] = '\0';
    DrawTextAt(cx, cy, buf, cw, fg, bg);

    UBYTE tl = MapPen(pressed ? PEN_BORDER : PEN_WHITE);
    UBYTE br = MapPen(pressed ? PEN_WHITE : PEN_BORDER);

    SetAPen(rp_, tl);
    Move(rp_, x0, y1);
    Draw(rp_, x0, y0);
    Draw(rp_, x1, y0);
    SetAPen(rp_, br);
    Move(rp_, x1, y0 + 1);
    Draw(rp_, x1, y1);
    Draw(rp_, x0 + 1, y1);
}

bool AmigaUI::HitButton(WORD mx, WORD my, int cx, int cy, int cw) const {
    int padY = (charH_ >= 12) ? 3 : 2;
    int x0 = originX_ + cx * 8;
    int y0 = originY_ + cy * charH_ - padY;
    int x1 = originX_ + (cx + cw) * 8 - 1;
    int y1 = originY_ + (cy + 1) * charH_ - 1 + padY;
    return (mx >= x0 && mx <= x1 && my >= y0 && my <= y1);
}

void AmigaUI::RenderTopBar(const AppState& app) {
    FillRectChars(0, 0, cols_, 1, PEN_BG_BAR);
    DrawTextAt(0, 0, "  Left   File   Command   Options   Right", 42, PEN_WHITE, PEN_BG_BAR);

    ULONG chipK = AvailMem(MEMF_CHIP) / 1024;
    ULONG fastK = AvailMem(MEMF_FAST) / 1024;
    char memStr[40];
    snprintf(memStr, sizeof(memStr), "C:%luK F:%luK mcx 1.0.17",
             static_cast<unsigned long>(chipK),
             static_cast<unsigned long>(fastK));
    int mlen = static_cast<int>(strlen(memStr));
    DrawTextAt(cols_ - mlen - 1, 0, memStr, mlen, PEN_CYAN, PEN_BG_BAR);
}

void AmigaUI::RenderInfoSubpanel(const AppState& app, int cx, int cw) {
    const PanelState& act = app.Active();
    DrawBox(cx, 1, cw, rows_ - 4, PEN_BORDER, PEN_PANEL_INACT, "Info");

    char line[48];
    int y = 3;
    DrawTextAt(cx + 2, y++, "Active Panel:", cw - 4, PEN_YELLOW, PEN_PANEL_INACT);
    DrawTextAt(cx + 2, y++, act.path[0] ? act.path : "<Volumes & Assigns>", cw - 4, PEN_WHITE, PEN_PANEL_INACT);
    y++;

    if (act.hasVolumeInfo) {
        char tot[16], fre[16];
        FormatSize(act.volumeTotalBytes, tot, sizeof(tot));
        FormatSize(act.volumeFreeBytes, fre, sizeof(fre));
        snprintf(line, sizeof(line), "Vol: %s", act.volumeName);
        DrawTextAt(cx + 2, y++, line, cw - 4, PEN_CYAN, PEN_PANEL_INACT);
        snprintf(line, sizeof(line), "Free: %s / %s", fre, tot);
        DrawTextAt(cx + 2, y++, line, cw - 4, PEN_GREEN, PEN_PANEL_INACT);
        y++;
    }

    const FileEntry* fe = act.CurrentEntry();
    if (fe) {
        DrawTextAt(cx + 2, y++, "Current Item:", cw - 4, PEN_YELLOW, PEN_PANEL_INACT);
        DrawTextAt(cx + 2, y++, fe->name, cw - 4, PEN_WHITE, PEN_PANEL_INACT);
        if (!fe->isDir) {
            char sz[16], prot[12], dt[20];
            FormatSize(fe->size, sz, sizeof(sz));
            FormatProtection(fe->protection, prot, sizeof(prot));
            FormatAmigaDate(fe->date, dt, sizeof(dt));
            snprintf(line, sizeof(line), "Size: %lu (%s)", static_cast<unsigned long>(fe->size), sz);
            DrawTextAt(cx + 2, y++, line, cw - 4, PEN_MUTED, PEN_PANEL_INACT);
            snprintf(line, sizeof(line), "Attr: %s", prot);
            DrawTextAt(cx + 2, y++, line, cw - 4, PEN_CYAN, PEN_PANEL_INACT);
            snprintf(line, sizeof(line), "Date: %s", dt);
            DrawTextAt(cx + 2, y++, line, cw - 4, PEN_MUTED, PEN_PANEL_INACT);
        }
    }
}

static bool IsInfoFile(const char* path) {
    if (!path) return false;
    size_t len = strlen(path);
    return (len >= 5 && StrCaseCmp(path + len - 5, ".info") == 0);
}

static void StripInfoExt(const char* path, char* out, size_t outSize) {
    SafeCopy(out, outSize, path);
    size_t len = strlen(out);
    if (len >= 5 && StrCaseCmp(out + len - 5, ".info") == 0) {
        out[len - 5] = '\0';
    }
}

static const char* IconTypeName(UBYTE t) {
    switch (t) {
        case WBDISK:    return "Disk (WBDISK)";
        case WBDRAWER:  return "Drawer (WBDRAWER)";
        case WBTOOL:    return "Tool (WBTOOL)";
        case WBPROJECT: return "Project (WBPROJECT)";
        case WBGARBAGE: return "Trashcan (WBGARBAGE)";
        case WBDEVICE:  return "Device";
        case WBKICK:    return "Kickstart";
        case WBAPPICON: return "AppIcon";
        default:        return "Unknown";
    }
}

struct ModSampleInfo {
    char name[23];
    uint32_t bytes;
};

struct ModInfo {
    char title[21];
    char tag[5];
    int channels;
    int songLen;
    ModSampleInfo samples[31];
};

static bool IsModFile(const char* path) {
    if (!path) return false;
    const char* slash = strrchr(path, '/');
    const char* colon = strrchr(path, ':');
    const char* base = (slash > colon) ? (slash + 1) : (colon ? colon + 1 : path);
    if (StrNCaseCmp(base, "mod.", 4) == 0) return true;
    const char* dot = strrchr(base, '.');
    return dot && (StrCaseCmp(dot, ".mod") == 0);
}

static bool ParseModFile(const char* path, ModInfo& out) {
    memset(&out, 0, sizeof(out));
    BPTR fh = Open(path, MODE_OLDFILE);
    if (!fh) return false;
    uint8_t hdr[1084];
    LONG rd = Read(fh, hdr, sizeof(hdr));
    Close(fh);
    if (rd < 1084) return false;

    memcpy(out.tag, hdr + 1080, 4);
    out.tag[4] = '\0';
    if (strcmp(out.tag, "M.K.") == 0 || strcmp(out.tag, "M!K!") == 0 ||
        strcmp(out.tag, "FLT4") == 0 || strcmp(out.tag, "4CHN") == 0) {
        out.channels = 4;
    } else if (strcmp(out.tag, "6CHN") == 0) {
        out.channels = 6;
    } else if (strcmp(out.tag, "8CHN") == 0 || strcmp(out.tag, "FLT8") == 0) {
        out.channels = 8;
    } else {
        return false;
    }

    for (int i = 0; i < 20; ++i) {
        uint8_t c = hdr[i];
        out.title[i] = (c >= 32 && c < 127) ? static_cast<char>(c) : ' ';
    }
    out.title[20] = '\0';
    out.songLen = hdr[950];
    for (int s = 0; s < 31; ++s) {
        const uint8_t* sp = hdr + 20 + s * 30;
        for (int i = 0; i < 22; ++i) {
            uint8_t c = sp[i];
            out.samples[s].name[i] = (c >= 32 && c < 127) ? static_cast<char>(c) : ' ';
        }
        out.samples[s].name[22] = '\0';
        uint16_t words = (static_cast<uint16_t>(sp[22]) << 8) | sp[23];
        out.samples[s].bytes = static_cast<uint32_t>(words) * 2U;
    }
    return true;
}

struct IlbmInfo {
    uint16_t width;
    uint16_t height;
    uint8_t planes;
    uint8_t compression;
    uint32_t colors;
};

static bool IsIlbmFile(const char* path) {
    if (!path) return false;
    const char* dot = strrchr(path, '.');
    return dot && (StrCaseCmp(dot, ".iff") == 0 || StrCaseCmp(dot, ".ilbm") == 0 || StrCaseCmp(dot, ".lbm") == 0);
}

static bool ParseIlbmFile(const char* path, IlbmInfo& out) {
    memset(&out, 0, sizeof(out));
    BPTR fh = Open(path, MODE_OLDFILE);
    if (!fh) return false;
    uint8_t buf[256];
    LONG rd = Read(fh, buf, sizeof(buf));
    Close(fh);
    if (rd < 40) return false;
    if (memcmp(buf, "FORM", 4) != 0 || memcmp(buf + 8, "ILBM", 4) != 0) return false;

    for (LONG i = 12; i + 28 <= rd; ++i) {
        if (memcmp(buf + i, "BMHD", 4) == 0) {
            const uint8_t* b = buf + i + 8;
            out.width = (static_cast<uint16_t>(b[0]) << 8) | b[1];
            out.height = (static_cast<uint16_t>(b[2]) << 8) | b[3];
            out.planes = b[8];
            out.compression = b[10];
            out.colors = (out.planes < 24) ? (1UL << out.planes) : 16777216UL;
            return true;
        }
    }
    return false;
}

void AmigaUI::RenderQuickViewBox(AppState& app, int cx, int cw) {
    const PanelState& act = app.Active();
    const FileEntry* fe = act.CurrentEntry();
    DrawBox(cx, 1, cw, rows_ - 4, PEN_BORDER, PEN_PANEL_INACT, "QuickView");

    if (!fe || fe->isDir || fe->isParent || fe->isVolume) {
        DrawTextAt(cx + 2, 3, "Select a file to preview", cw - 4, PEN_MUTED, PEN_PANEL_INACT);
        return;
    }

    char full[512];
    fs::JoinPath(act.path, fe->name, full, sizeof(full));

    if (IsInfoFile(full) && IconBase) {
        char basePath[512];
        StripInfoExt(full, basePath, sizeof(basePath));
        struct DiskObject* dobj = GetDiskObject(const_cast<STRPTR>(basePath));
        if (dobj) {
            int y = 3;
            char line[64];
            snprintf(line, sizeof(line), "Type:  %s", IconTypeName(dobj->do_Type));
            DrawTextAt(cx + 2, y++, line, cw - 4, PEN_CYAN, PEN_PANEL_INACT);
            snprintf(line, sizeof(line), "Size:  %dx%d  Stack: %ld",
                     static_cast<int>(dobj->do_Gadget.Width),
                     static_cast<int>(dobj->do_Gadget.Height),
                     static_cast<long>(dobj->do_StackSize));
            DrawTextAt(cx + 2, y++, line, cw - 4, PEN_WHITE, PEN_PANEL_INACT);
            if (dobj->do_DefaultTool && *dobj->do_DefaultTool) {
                snprintf(line, sizeof(line), "Tool:  %s", reinterpret_cast<const char*>(dobj->do_DefaultTool));
                DrawTextAt(cx + 2, y++, line, cw - 4, PEN_GREEN, PEN_PANEL_INACT);
            }
            if (dobj->do_ToolTypes) {
                DrawTextAt(cx + 2, y++, "ToolTypes:", cw - 4, PEN_YELLOW, PEN_PANEL_INACT);
                for (int i = 0; dobj->do_ToolTypes[i] && y < rows_ - 5; ++i) {
                    DrawTextAt(cx + 3, y++, reinterpret_cast<const char*>(dobj->do_ToolTypes[i]),
                               cw - 5, PEN_WHITE, PEN_PANEL_INACT);
                }
            }
            struct Image* img = reinterpret_cast<struct Image*>(dobj->do_Gadget.GadgetRender);
            if (img && (y + 1) * charH_ + img->Height < (rows_ - 3) * charH_) {
                DrawImage(rp_, img, originX_ + (cx + 2) * 8, originY_ + (y + 1) * charH_);
            }
            FreeDiskObject(dobj);
            return;
        }
    }

    if (IsModFile(full)) {
        ModInfo mod;
        if (ParseModFile(full, mod)) {
            int y = 3;
            char line[64];
            DrawTextAt(cx + 2, y++, "ProTracker Module", cw - 4, PEN_CYAN, PEN_PANEL_INACT);
            snprintf(line, sizeof(line), "Title: %s", mod.title);
            DrawTextAt(cx + 2, y++, line, cw - 4, PEN_YELLOW, PEN_PANEL_INACT);
            snprintf(line, sizeof(line), "Fmt: %s (%d ch) Len:%d", mod.tag, mod.channels, mod.songLen);
            DrawTextAt(cx + 2, y++, line, cw - 4, PEN_GREEN, PEN_PANEL_INACT);
            DrawTextAt(cx + 2, y++, "Samples:", cw - 4, PEN_MUTED, PEN_PANEL_INACT);
            for (int s = 0; s < 31 && y < rows_ - 5; ++s) {
                if (mod.samples[s].bytes == 0 && mod.samples[s].name[0] == ' ') continue;
                snprintf(line, sizeof(line), "%02d:%-22.22s %5lu", s + 1, mod.samples[s].name,
                         static_cast<unsigned long>(mod.samples[s].bytes));
                DrawTextAt(cx + 2, y++, line, cw - 4, PEN_WHITE, PEN_PANEL_INACT);
            }
            return;
        }
    }

    if (IsIlbmFile(full)) {
        IlbmInfo ilbm;
        if (ParseIlbmFile(full, ilbm)) {
            int y = 3;
            char line[64];
            DrawTextAt(cx + 2, y++, "IFF ILBM Image", cw - 4, PEN_CYAN, PEN_PANEL_INACT);
            snprintf(line, sizeof(line), "Size: %ux%u px", ilbm.width, ilbm.height);
            DrawTextAt(cx + 2, y++, line, cw - 4, PEN_YELLOW, PEN_PANEL_INACT);
            snprintf(line, sizeof(line), "Depth: %u planes (%lu col)", ilbm.planes, static_cast<unsigned long>(ilbm.colors));
            DrawTextAt(cx + 2, y++, line, cw - 4, PEN_GREEN, PEN_PANEL_INACT);
            snprintf(line, sizeof(line), "Pack: %s", ilbm.compression ? "ByteRun1" : "None");
            DrawTextAt(cx + 2, y++, line, cw - 4, PEN_WHITE, PEN_PANEL_INACT);
            DrawTextAt(cx + 2, y + 1, "Press F3 for MultiView", cw - 4, PEN_MUTED, PEN_PANEL_INACT);
            return;
        }
    }
    if (strcmp(full, quickViewPath_) != 0) {
        SafeCopy(quickViewPath_, sizeof(quickViewPath_), full);
        char err[64];
        if (!viewer_.Load(full, err, sizeof(err))) {
            DrawTextAt(cx + 2, 3, err, cw - 4, PEN_RED, PEN_PANEL_INACT);
            return;
        }
        viewer_.RebuildLines(cw - 4);
    }

    int maxLines = rows_ - 7;
    for (int i = 0; i < maxLines && i < viewer_.totalLines; ++i) {
        char buf[40];
        if (viewer_.hexMode) {
            uint32_t off = static_cast<uint32_t>(i) * 8;
            if (off >= viewer_.size) break;
            snprintf(buf, sizeof(buf), "%04lX: ", static_cast<unsigned long>(off));
            int pos = 6;
            for (int b = 0; b < 8 && off + b < viewer_.size; ++b) {
                snprintf(buf + pos, sizeof(buf) - pos, "%02X ", viewer_.data[off + b]);
                pos += 3;
            }
            DrawTextAt(cx + 2, 3 + i, buf, cw - 4, PEN_CYAN, PEN_PANEL_INACT);
        } else {
            uint32_t off = viewer_.lineOffsets[static_cast<size_t>(i)];
            uint32_t end = (static_cast<size_t>(i + 1) < viewer_.lineOffsets.Size())
                               ? viewer_.lineOffsets[static_cast<size_t>(i + 1)]
                               : viewer_.size;
            int len = Min<int>(cw - 4, static_cast<int>(end - off));
            int out = 0;
            for (int k = 0; k < len; ++k) {
                char c = static_cast<char>(viewer_.data[off + k]);
                if (c == '\n' || c == '\r') break;
                buf[out++] = (c >= 32 && c < 127) ? c : ' ';
            }
            buf[out] = '\0';
            DrawTextAt(cx + 2, 3 + i, buf, cw - 4, PEN_WHITE, PEN_PANEL_INACT);
        }
    }
}

void AmigaUI::RenderPanel(AppState& app, int panelIdx) {
    PanelState& p = app.panels[panelIdx];
    bool isActive = (app.activePanel == panelIdx);
    int cx = (panelIdx == 0) ? 0 : 40;
    int cw = 40;

    if (!isActive && p.viewMode == PanelViewMode::Info) {
        RenderInfoSubpanel(app, cx, cw);
        return;
    }
    if (!isActive && p.viewMode == PanelViewMode::QuickView) {
        RenderQuickViewBox(app, cx, cw);
        return;
    }

    UBYTE bgPen = isActive ? PEN_PANEL_ACT : PEN_PANEL_INACT;
    UBYTE borderPen = isActive ? PEN_CYAN : PEN_BORDER;
    UBYTE pathBg = isActive ? PEN_CURSOR : PEN_PANEL_INACT;
    UBYTE hdrFg = isActive ? PEN_YELLOW : PEN_MUTED;

    if (fullRedraw_) {
        DrawBox(cx, 1, cw, rows_ - 4, borderPen, bgPen);
    } else {
        DrawBorderOnly(cx, 1, cw, rows_ - 4, borderPen);
    }

    // Path bar on row 1
    char pathDisp[38];
    const char* rawPath = p.path[0] ? p.path : "<Volumes & Assigns>";
    int plen = static_cast<int>(strlen(rawPath));
    if (plen > 34) {
        snprintf(pathDisp, sizeof(pathDisp), "..%s", rawPath + plen - 32);
    } else {
        SafeCopy(pathDisp, sizeof(pathDisp), rawPath);
    }
    DrawTextAt(cx + 2, 1, pathDisp, 36, PEN_WHITE, pathBg);

    // Column headers on row 2
    const char* sortTag = (p.sortMode == SortMode::Name) ? "Name*" :
                          (p.sortMode == SortMode::Extension) ? "Ext*" :
                          (p.sortMode == SortMode::Size) ? "Size*" : "Date*";
    char hdr[40];
    if (p.briefMode) {
        snprintf(hdr, sizeof(hdr), "%-18s| %-18s", sortTag, sortTag);
    } else {
        snprintf(hdr, sizeof(hdr), "%-21s %7s %-8s", sortTag, "Size", "Attr");
    }
    DrawTextAt(cx + 1, 2, hdr, 38, hdrFg, bgPen);

    // Adjust scroll
    int visibleCap = p.briefMode ? (listRows_ * 2) : listRows_;
    if (p.cursor < p.scroll) p.scroll = p.cursor;
    if (p.cursor >= p.scroll + visibleCap) p.scroll = p.cursor - visibleCap + 1;
    if (p.scroll < 0) p.scroll = 0;

    if (p.briefMode) {
        auto entryColor = [&](const FileEntry& fe) -> UBYTE {
            if (fe.selected) return PEN_YELLOW;
            if (fe.isParent || fe.isVolume) return PEN_CYAN;
            if (fe.isDir) return PEN_WHITE;
            if (fe.kind == EntryKind::Archive) return PEN_ORANGE;
            if (fe.kind == EntryKind::Executable) return PEN_GREEN;
            return isActive ? PEN_WHITE : PEN_MUTED;
        };
        for (int row = 0; row < listRows_; ++row) {
            int ry = 3 + row;
            for (int col = 0; col < 2; ++col) {
                int idx = p.scroll + col * listRows_ + row;
                int colX = cx + 1 + col * 19;
                if (idx >= static_cast<int>(p.entries.Size())) {
                    DrawTextAt(colX, ry, "", 19, PEN_WHITE, bgPen);
                    continue;
                }
                const FileEntry& fe = p.entries[static_cast<size_t>(idx)];
                bool isCur = (idx == p.cursor);
                UBYTE rowBg = isCur ? static_cast<UBYTE>(isActive ? PEN_CURSOR : PEN_BORDER) : bgPen;
                UBYTE rowFg = entryColor(fe);
                char cell[22];
                if (fe.isDir && !fe.isParent && !fe.isVolume) {
                    snprintf(cell, sizeof(cell), "%c/%-17.17s", fe.selected ? '*' : ' ', fe.name);
                } else {
                    snprintf(cell, sizeof(cell), "%c%-18.18s", fe.selected ? '*' : ' ', fe.name);
                }
                DrawTextAt(colX, ry, cell, 19, rowFg, rowBg);
            }
        }
        // Panel footer below
        char foot[40];
        int selCount = p.SelectedCount();
        if (selCount > 0) {
            char sz[16];
            FormatSize(p.SelectedBytes(), sz, sizeof(sz));
            snprintf(foot, sizeof(foot), " %d selected (%s) ", selCount, sz);
        } else if (p.hasVolumeInfo) {
            char fre[16], tot[16];
            FormatSize(p.volumeFreeBytes, fre, sizeof(fre));
            FormatSize(p.volumeTotalBytes, tot, sizeof(tot));
            snprintf(foot, sizeof(foot), " %s: %s free / %s ", p.volumeName, fre, tot);
        } else {
            snprintf(foot, sizeof(foot), " %lu items ", static_cast<unsigned long>(p.entries.Size()));
        }
        DrawTextAt(cx + 2, rows_ - 4, foot, 36, PEN_YELLOW, bgPen);
        return;
    }

    for (int row = 0; row < listRows_; ++row) {
        int idx = p.scroll + row;
        int ry = 3 + row;
        if (idx >= static_cast<int>(p.entries.Size())) {
            DrawTextAt(cx + 1, ry, "", 38, PEN_WHITE, bgPen);
            continue;
        }
        const FileEntry& fe = p.entries[static_cast<size_t>(idx)];
        bool isCur = (idx == p.cursor);
        UBYTE rowBg = isCur ? static_cast<UBYTE>(isActive ? PEN_CURSOR : PEN_BORDER) : bgPen;
        UBYTE rowFg = PEN_WHITE;

        if (fe.selected) {
            rowFg = PEN_YELLOW;
        } else if (fe.isParent || fe.isVolume) {
            rowFg = PEN_CYAN;
        } else if (fe.isDir) {
            rowFg = PEN_WHITE;
        } else if (fe.kind == EntryKind::Archive) {
            rowFg = PEN_ORANGE;
        } else if (fe.kind == EntryKind::Executable) {
            rowFg = PEN_GREEN;
        } else if (!isActive) {
            rowFg = PEN_MUTED;
        }

        char nameCol[22];
        if (fe.isDir && !fe.isParent && !fe.isVolume) {
            char tmp[22];
            snprintf(tmp, sizeof(tmp), "/%s", fe.name);
            SafeCopy(nameCol, sizeof(nameCol), tmp);
        } else {
            SafeCopy(nameCol, sizeof(nameCol), fe.name);
        }

        char sizeCol[8];
        if (fe.isParent) {
            SafeCopy(sizeCol, sizeof(sizeCol), "<UP>");
        } else if (fe.isVolume) {
            SafeCopy(sizeCol, sizeof(sizeCol), "<VOL>");
        } else if (fe.isDir && !fe.sizeCalculated) {
            SafeCopy(sizeCol, sizeof(sizeCol), "<DIR>");
        } else if (p.diskUsageMode) {
            uint32_t totalDir = 0;
            for (size_t k = 0; k < p.entries.Size(); ++k) {
                const FileEntry& oe = p.entries[k];
                if (!oe.isParent && !oe.isVolume && (!oe.isDir || oe.sizeCalculated)) {
                    totalDir += oe.size;
                }
            }
            if (totalDir > 0) {
                uint32_t pct = (fe.size * 100U) / totalDir;
                char sbuf[8];
                FormatSize(fe.size, sbuf, sizeof(sbuf));
                snprintf(sizeCol, sizeof(sizeCol), "%2lu%%%4s",
                         static_cast<unsigned long>(pct > 99 ? 99 : pct), sbuf);
            } else {
                FormatSize(fe.size, sizeCol, sizeof(sizeCol));
            }
        } else {
            FormatSize(fe.size, sizeCol, sizeof(sizeCol));
        }

        char protCol[9];
        if (fe.isParent || fe.isVolume) {
            SafeCopy(protCol, sizeof(protCol), "");
        } else {
            FormatProtection(fe.protection, protCol, sizeof(protCol));
        }

        char line[40];
        snprintf(line, sizeof(line), "%c%-20.20s %7s %-8s",
                 fe.selected ? '*' : ' ',
                 nameCol, sizeCol, protCol);
        DrawTextAt(cx + 1, ry, line, 38, rowFg, rowBg);
    }

    // Panel footer (row rows_ - 4)
    char foot[40];
    int selCount = p.SelectedCount();
    if (selCount > 0) {
        char sz[16];
        FormatSize(p.SelectedBytes(), sz, sizeof(sz));
        snprintf(foot, sizeof(foot), " %d selected (%s) ", selCount, sz);
    } else if (p.hasVolumeInfo) {
        char fre[16], tot[16];
        FormatSize(p.volumeFreeBytes, fre, sizeof(fre));
        FormatSize(p.volumeTotalBytes, tot, sizeof(tot));
        snprintf(foot, sizeof(foot), " %s: %s free / %s ", p.volumeName, fre, tot);
    } else {
        snprintf(foot, sizeof(foot), " %lu items ", static_cast<unsigned long>(p.entries.Size()));
    }
    DrawTextAt(cx + 2, rows_ - 4, foot, 36, PEN_YELLOW, bgPen);
}

void AmigaUI::RenderStatusAndCmd(const AppState& app) {
    // Status row
    int sy = rows_ - 3;
    FillRectChars(0, sy, cols_, 1, PEN_BG_BAR);
    if (app.statusMsg[0]) {
        DrawTextAt(1, sy, app.statusMsg, cols_ - 2, PEN_YELLOW, PEN_BG_BAR);
    } else {
        const FileEntry* fe = app.Active().CurrentEntry();
        if (fe && !fe->isParent && !fe->isVolume) {
            char dt[20], sz[16], info[80];
            FormatAmigaDate(fe->date, dt, sizeof(dt));
            FormatSize(fe->size, sz, sizeof(sz));
            snprintf(info, sizeof(info), "%s  |  %s  |  %s",
                     fe->name, fe->isDir ? "<DIR>" : sz, dt);
            DrawTextAt(1, sy, info, cols_ - 2, PEN_MUTED, PEN_BG_BAR);
        }
    }

    // Command line row
    int cy = rows_ - 2;
    FillRectChars(0, cy, cols_, 1, PEN_BG_BAR);
    char prompt[320];
    const char* p = app.Active().path[0] ? app.Active().path : "MCX:";
    snprintf(prompt, sizeof(prompt), "%s> %s_", p, app.commandLine);
    DrawTextAt(0, cy, prompt, cols_, PEN_WHITE, PEN_BG_BAR);
}

void AmigaUI::RenderFKeyBar() {
    static const char* const labels[10] = {
        "1Help  ", "2Menu  ", "3View  ", "4Edit  ", "5Copy  ",
        "6RenMv ", "7MkDir ", "8Del   ", "9PullDn", "10Quit "
    };
    int fy = rows_ - 1;
    for (int i = 0; i < 10; ++i) {
        int x = i * 8;
        char num[3];
        int nlen = (i == 9) ? 2 : 1;
        memcpy(num, labels[i], static_cast<size_t>(nlen));
        num[nlen] = '\0';
        DrawTextAt(x, fy, num, nlen, PEN_WHITE, PEN_BG_BAR);
        DrawTextAt(x + nlen, fy, labels[i] + nlen, 8 - nlen, PEN_BG_BAR, PEN_CURSOR);
    }
}

void AmigaUI::RenderPanelRow(const AppState& app, int panelIdx, int row) {
    if (row < 0 || row >= listRows_) return;
    const PanelState& p = app.panels[panelIdx];
    bool isActive = (app.activePanel == panelIdx);
    int cx = (panelIdx == 0) ? 0 : 40;
    UBYTE bgPen = isActive ? PEN_PANEL_ACT : PEN_PANEL_INACT;
    int ry = 3 + row;
    int idx = p.scroll + row;
    if (idx >= static_cast<int>(p.entries.Size())) {
        DrawTextAt(cx + 1, ry, "", 38, PEN_WHITE, bgPen);
        return;
    }
    const FileEntry& fe = p.entries[static_cast<size_t>(idx)];
    bool isCur = (idx == p.cursor);
    UBYTE rowBg = isCur ? static_cast<UBYTE>(isActive ? PEN_CURSOR : PEN_BORDER) : bgPen;
    UBYTE rowFg = PEN_WHITE;
    if (fe.selected) rowFg = PEN_YELLOW;
    else if (fe.isParent || fe.isVolume) rowFg = PEN_CYAN;
    else if (fe.isDir) rowFg = PEN_WHITE;
    else if (fe.kind == EntryKind::Archive) rowFg = PEN_ORANGE;
    else if (fe.kind == EntryKind::Executable) rowFg = PEN_GREEN;
    else if (!isActive) rowFg = PEN_MUTED;

    char nameCol[22];
    if (fe.isDir && !fe.isParent && !fe.isVolume) {
        char tmp[22];
        snprintf(tmp, sizeof(tmp), "/%s", fe.name);
        SafeCopy(nameCol, sizeof(nameCol), tmp);
    } else {
        SafeCopy(nameCol, sizeof(nameCol), fe.name);
    }
    char sizeCol[8];
    if (fe.isParent) SafeCopy(sizeCol, sizeof(sizeCol), "<UP>");
    else if (fe.isVolume) SafeCopy(sizeCol, sizeof(sizeCol), "<VOL>");
    else if (fe.isDir && !fe.sizeCalculated) SafeCopy(sizeCol, sizeof(sizeCol), "<DIR>");
    else FormatSize(fe.size, sizeCol, sizeof(sizeCol));

    char protCol[9];
    if (fe.isParent || fe.isVolume) SafeCopy(protCol, sizeof(protCol), "");
    else FormatProtection(fe.protection, protCol, sizeof(protCol));

    char line[40];
    snprintf(line, sizeof(line), "%c%-20.20s %7s %-8s",
             fe.selected ? '*' : ' ', nameCol, sizeCol, protCol);
    DrawTextAt(cx + 1, ry, line, 38, rowFg, rowBg);
}

void AmigaUI::RenderAll(AppState& app) {
    if (fullRedraw_ || lastActivePanel_ != app.activePanel) {
        RenderTopBar(app);
        RenderPanel(app, 0);
        RenderPanel(app, 1);
        RenderStatusAndCmd(app);
        RenderFKeyBar();
        fullRedraw_ = false;
        lastActivePanel_ = app.activePanel;
        lastCursor_[0] = app.panels[0].cursor;
        lastCursor_[1] = app.panels[1].cursor;
        lastScroll_[0] = app.panels[0].scroll;
        lastScroll_[1] = app.panels[1].scroll;
        return;
    }

    int ap = app.activePanel;
    PanelState& p = app.panels[ap];
    int oldCur = lastCursor_[ap];
    int oldScroll = lastScroll_[ap];
    int visibleCap = p.briefMode ? (listRows_ * 2) : listRows_;
    if (p.cursor < p.scroll) p.scroll = p.cursor;
    if (p.cursor >= p.scroll + visibleCap) p.scroll = p.cursor - visibleCap + 1;
    if (p.scroll < 0) p.scroll = 0;

    if (!p.briefMode && p.scroll == oldScroll && p.cursor != oldCur && !p.diskUsageMode) {
        WaitTOF();
        RenderPanelRow(app, ap, oldCur - p.scroll);
        RenderPanelRow(app, ap, p.cursor - p.scroll);
        RenderStatusAndCmd(app);
    } else {
        WaitTOF();
        RenderTopBar(app);
        RenderPanel(app, ap);
        RenderStatusAndCmd(app);
    }
    lastCursor_[ap] = p.cursor;
    lastScroll_[ap] = p.scroll;
}

bool AmigaUI::TranslateKey(const struct IntuiMessage* msg, char& outChar) {
    struct InputEvent ie{};
    ie.ie_Class = IECLASS_RAWKEY;
    ie.ie_SubClass = 0;
    ie.ie_Code = msg->Code;
    ie.ie_Qualifier = msg->Qualifier;
    ie.ie_position.ie_addr = *reinterpret_cast<APTR*>(msg->IAddress);

    char buf[8];
    LONG n = MapRawKey(&ie, buf, sizeof(buf), nullptr);
    if (n == 1) {
        outChar = buf[0];
        return true;
    }
    return false;
}

bool AmigaUI::PromptInput(const char* title, const char* label, char* buf, int bufSize) {
    int bw = 60;
    int bh = 8;
    int bx = (cols_ - bw) / 2;
    int by = (rows_ - bh) / 2;

    int okX = bx + bw / 2 - 14;
    int cancelX = bx + bw / 2 + 3;
    int btnY = by + bh - 2;
    int btnW = 11;

    DrawBox(bx, by, bw, bh, PEN_CYAN, PEN_POPUP, title);
    DrawTextAt(bx + 2, by + 2, label, bw - 4, PEN_WHITE, PEN_POPUP);
    DrawButton(okX, btnY, btnW, "OK", true, false);
    DrawButton(cancelX, btnY, btnW, "Cancel", false, false);

    int pos = static_cast<int>(strlen(buf));
    auto drawField = [&]() {
        char disp[58];
        int maxVis = bw - 6;
        int start = (pos > maxVis) ? (pos - maxVis) : 0;
        snprintf(disp, sizeof(disp), "%s_", buf + start);
        DrawTextAt(bx + 2, by + 3, disp, bw - 4, PEN_YELLOW, PEN_CURSOR);
    };
    drawField();

    int pressedBtn = -1;
    while (true) {
        WaitPort(window_->UserPort);
        struct IntuiMessage* msg;
        while ((msg = reinterpret_cast<struct IntuiMessage*>(GetMsg(window_->UserPort))) != nullptr) {
            ULONG cls = msg->Class;
            UWORD code = msg->Code;
            WORD mx = msg->MouseX;
            WORD my = msg->MouseY;
            char ch = 0;
            bool hasCh = (cls == IDCMP_RAWKEY) ? TranslateKey(msg, ch) : false;
            ReplyMsg(reinterpret_cast<struct Message*>(msg));

            if (cls == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) {
                if (HitButton(mx, my, okX, btnY, btnW)) {
                    pressedBtn = 0;
                    DrawButton(okX, btnY, btnW, "OK", true, true);
                } else if (HitButton(mx, my, cancelX, btnY, btnW)) {
                    pressedBtn = 1;
                    DrawButton(cancelX, btnY, btnW, "Cancel", false, true);
                }
            } else if (cls == IDCMP_MOUSEBUTTONS && code == SELECTUP && pressedBtn >= 0) {
                int p = pressedBtn;
                pressedBtn = -1;
                DrawButton(okX, btnY, btnW, "OK", true, false);
                DrawButton(cancelX, btnY, btnW, "Cancel", false, false);
                if (p == 0 && HitButton(mx, my, okX, btnY, btnW)) return true;
                if (p == 1 && HitButton(mx, my, cancelX, btnY, btnW)) return false;
            } else if (cls == IDCMP_RAWKEY && !(code & IECODE_UP_PREFIX)) {
                if (code == RAW_ESC) return false;
                if (code == RAW_RETURN || code == RAW_ENTER) return true;
                if (code == RAW_BACKSPACE) {
                    if (pos > 0) {
                        buf[--pos] = '\0';
                        drawField();
                    }
                } else if (hasCh && ch >= 32 && ch < 127) {
                    if (pos + 1 < bufSize) {
                        buf[pos++] = ch;
                        buf[pos] = '\0';
                        drawField();
                    }
                }
            }
        }
    }
}

bool AmigaUI::PromptConfirm(const char* title, const char* msg1, const char* msg2) {
    int bw = 54;
    int bh = msg2 ? 8 : 7;
    int bx = (cols_ - bw) / 2;
    int by = (rows_ - bh) / 2;

    int yesX = bx + bw / 2 - 14;
    int noX = bx + bw / 2 + 3;
    int btnY = by + bh - 2;
    int btnW = 11;

    DrawBox(bx, by, bw, bh, PEN_RED, PEN_POPUP, title);
    DrawTextAt(bx + 2, by + 2, msg1, bw - 4, PEN_WHITE, PEN_POPUP);
    if (msg2) DrawTextAt(bx + 2, by + 3, msg2, bw - 4, PEN_YELLOW, PEN_POPUP);
    DrawButton(yesX, btnY, btnW, "Yes (Y)", true, false);
    DrawButton(noX, btnY, btnW, "No (N)", false, false);

    int pressedBtn = -1;
    while (true) {
        WaitPort(window_->UserPort);
        struct IntuiMessage* msg;
        while ((msg = reinterpret_cast<struct IntuiMessage*>(GetMsg(window_->UserPort))) != nullptr) {
            ULONG cls = msg->Class;
            UWORD code = msg->Code;
            WORD mx = msg->MouseX;
            WORD my = msg->MouseY;
            char ch = 0;
            bool hasCh = (cls == IDCMP_RAWKEY) ? TranslateKey(msg, ch) : false;
            ReplyMsg(reinterpret_cast<struct Message*>(msg));

            if (cls == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) {
                if (HitButton(mx, my, yesX, btnY, btnW)) {
                    pressedBtn = 0;
                    DrawButton(yesX, btnY, btnW, "Yes (Y)", true, true);
                } else if (HitButton(mx, my, noX, btnY, btnW)) {
                    pressedBtn = 1;
                    DrawButton(noX, btnY, btnW, "No (N)", false, true);
                }
            } else if (cls == IDCMP_MOUSEBUTTONS && code == SELECTUP && pressedBtn >= 0) {
                int p = pressedBtn;
                pressedBtn = -1;
                DrawButton(yesX, btnY, btnW, "Yes (Y)", true, false);
                DrawButton(noX, btnY, btnW, "No (N)", false, false);
                if (p == 0 && HitButton(mx, my, yesX, btnY, btnW)) return true;
                if (p == 1 && HitButton(mx, my, noX, btnY, btnW)) return false;
            } else if (cls == IDCMP_RAWKEY && !(code & IECODE_UP_PREFIX)) {
                if (code == RAW_ESC || (hasCh && (ch == 'n' || ch == 'N'))) return false;
                if (code == RAW_RETURN || code == RAW_ENTER || (hasCh && (ch == 'y' || ch == 'Y'))) return true;
            }
        }
    }
}

void AmigaUI::ShowMessage(const char* title, const char* msg1, const char* msg2) {
    int bw = 56;
    int bh = msg2 ? 8 : 7;
    int bx = (cols_ - bw) / 2;
    int by = (rows_ - bh) / 2;

    int okW = 10;
    int okX = bx + (bw - okW) / 2;
    int okY = by + bh - 2;

    DrawBox(bx, by, bw, bh, PEN_CYAN, PEN_POPUP, title);
    DrawTextAt(bx + 2, by + 2, msg1, bw - 4, PEN_WHITE, PEN_POPUP);
    if (msg2) DrawTextAt(bx + 2, by + 3, msg2, bw - 4, PEN_MUTED, PEN_POPUP);
    DrawButton(okX, okY, okW, "OK", true, false);

    bool pressedOk = false;
    while (true) {
        WaitPort(window_->UserPort);
        struct IntuiMessage* msg;
        while ((msg = reinterpret_cast<struct IntuiMessage*>(GetMsg(window_->UserPort))) != nullptr) {
            ULONG cls = msg->Class;
            UWORD code = msg->Code;
            WORD mx = msg->MouseX;
            WORD my = msg->MouseY;
            ReplyMsg(reinterpret_cast<struct Message*>(msg));
            if (cls == IDCMP_RAWKEY && !(code & IECODE_UP_PREFIX)) return;
            if (cls == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) {
                if (HitButton(mx, my, okX, okY, okW)) {
                    pressedOk = true;
                    DrawButton(okX, okY, okW, "OK", true, true);
                } else {
                    return;
                }
            } else if (cls == IDCMP_MOUSEBUTTONS && code == SELECTUP && pressedOk) {
                return;
            }
        }
    }
}

int AmigaUI::ShowMenuModal(const char* title, const char* const* items, int count, int initialIdx) {
    int bw = 44;
    int bh = count + 4;
    int bx = (cols_ - bw) / 2;
    int by = Max(1, (rows_ - bh) / 2);
    int sel = Clamp(initialIdx, 0, Max(0, count - 1));

    auto drawRow = [&](int i) {
        if (i < 0 || i >= count) return;
        UBYTE bg = (i == sel) ? PEN_CURSOR : PEN_POPUP;
        UBYTE fg = (i == sel) ? PEN_YELLOW : PEN_WHITE;
        DrawTextAt(bx + 2, by + 2 + i, items[i], bw - 4, fg, bg);
    };
    auto redraw = [&]() {
        DrawBox(bx, by, bw, bh, PEN_CYAN, PEN_POPUP, title);
        for (int i = 0; i < count; ++i) drawRow(i);
    };
    redraw();
    ReportMouse(TRUE, window_);

    int result = -1;
    while (true) {
        WaitPort(window_->UserPort);
        struct IntuiMessage* msg;
        while ((msg = reinterpret_cast<struct IntuiMessage*>(GetMsg(window_->UserPort))) != nullptr) {
            ULONG cls = msg->Class;
            UWORD code = msg->Code;
            WORD mx = msg->MouseX;
            WORD my = msg->MouseY;
            ReplyMsg(reinterpret_cast<struct Message*>(msg));
            if (cls == IDCMP_MOUSEMOVE) {
                int cx = (mx - originX_) / 8;
                int cy = (my - originY_) / charH_;
                if (cx >= bx + 1 && cx < bx + bw - 1 && cy >= by + 2 && cy < by + 2 + count) {
                    int newSel = cy - (by + 2);
                    if (newSel != sel) {
                        int oldSel = sel;
                        sel = newSel;
                        drawRow(oldSel);
                        drawRow(sel);
                    }
                }
            } else if (cls == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) {
                int cx = (mx - originX_) / 8;
                int cy = (my - originY_) / charH_;
                if (cx >= bx + 1 && cx < bx + bw - 1 && cy >= by + 2 && cy < by + 2 + count) {
                    result = cy - (by + 2);
                }
                ReportMouse(FALSE, window_);
                return result;
            } else if (cls == IDCMP_RAWKEY && !(code & IECODE_UP_PREFIX)) {
                if (code == RAW_ESC || code == RAW_F10) { ReportMouse(FALSE, window_); return -1; }
                if (code == RAW_RETURN || code == RAW_ENTER) { ReportMouse(FALSE, window_); return sel; }
                if (code == RAW_UP && sel > 0) { int old = sel--; drawRow(old); drawRow(sel); }
                if (code == RAW_DOWN && sel + 1 < count) { int old = sel++; drawRow(old); drawRow(sel); }
            }
        }
    }
}

static FtpConfig MakeFtpConfig(const PanelState& p) {
    FtpConfig cfg;
    cfg.active = p.ftpActive;
    SafeCopy(cfg.host, sizeof(cfg.host), p.ftpHost);
    cfg.port = p.ftpPort;
    SafeCopy(cfg.user, sizeof(cfg.user), p.ftpUser);
    SafeCopy(cfg.pass, sizeof(cfg.pass), p.ftpPass);
    SafeCopy(cfg.path, sizeof(cfg.path), p.ftpPath);
    return cfg;
}

void AmigaUI::RefreshPanel(AppState& app, int idx) {
    PanelState& p = app.panels[idx];
    fullRedraw_ = true;
    char err[128] = "";
    if (p.lhaActive) {
        char base[128];
        fs::BaseName(p.lhaArchivePath, base, sizeof(base));
        snprintf(p.path, sizeof(p.path), "lha:%s/%s", base, p.lhaSubPath);
        if (!fs::ListLhaDirectory(p.lhaArchivePath, p.lhaSubPath, p.entries, err, sizeof(err))) {
            SafeCopy(app.statusMsg, sizeof(app.statusMsg), err);
        } else {
            fs::SortEntries(p);
            if (p.cursor >= static_cast<int>(p.entries.Size())) {
                p.cursor = Max(0, static_cast<int>(p.entries.Size()) - 1);
            }
        }
        return;
    }
    if (p.ftpActive) {
        FtpConfig cfg = MakeFtpConfig(p);
        cfg.FormatUri(p.path, sizeof(p.path));
        if (!ftp::ListDirectory(cfg, p.entries, err, sizeof(err))) {
            SafeCopy(app.statusMsg, sizeof(app.statusMsg), err);
        } else {
            fs::SortEntries(p);
            if (p.cursor >= static_cast<int>(p.entries.Size())) {
                p.cursor = Max(0, static_cast<int>(p.entries.Size()) - 1);
            }
        }
        return;
    }
    if (!fs::ReadDirectory(p, err, sizeof(err))) {
        SafeCopy(app.statusMsg, sizeof(app.statusMsg), err);
    }
}

void AmigaUI::ActivateEntry(AppState& app) {
    PanelState& act = app.Active();
    const FileEntry* fe = act.CurrentEntry();
    if (!fe) return;

    if (act.lhaActive) {
        if (fe->isParent) {
            if (!act.lhaSubPath[0]) {
                act.lhaActive = false;
                SafeCopy(act.path, sizeof(act.path), act.lhaReturnPath);
                act.cursor = 0;
                RefreshPanel(app, app.activePanel);
            } else {
                size_t slen = strlen(act.lhaSubPath);
                if (slen > 0 && act.lhaSubPath[slen - 1] == '/') act.lhaSubPath[--slen] = '\0';
                char* sl = strrchr(act.lhaSubPath, '/');
                if (sl) sl[1] = '\0';
                else act.lhaSubPath[0] = '\0';
                act.cursor = 0;
                RefreshPanel(app, app.activePanel);
            }
            return;
        }
        if (fe->isDir) {
            if (strlen(act.lhaSubPath) + strlen(fe->name) + 2 < sizeof(act.lhaSubPath)) {
                strcat(act.lhaSubPath, fe->name);
                strcat(act.lhaSubPath, "/");
            }
            act.cursor = 0;
            RefreshPanel(app, app.activePanel);
            return;
        }
        char internal[512], err[128] = "";
        snprintf(internal, sizeof(internal), "%s%s", act.lhaSubPath, fe->name);
        if (!fs::ExtractLhaSingle(act.lhaArchivePath, internal, "T:", err, sizeof(err))) {
            ShowMessage("LHA Extract Error", err, fe->name);
        } else {
            char tmpFile[512];
            fs::JoinPath("T:", fe->name, tmpFile, sizeof(tmpFile));
            RunViewerLoop(tmpFile);
            DeleteFile(tmpFile);
        }
        return;
    }

    if (act.ftpActive) {
        if (fe->isParent) {
            if (strcmp(act.ftpPath, "/") == 0 || !act.ftpPath[0]) {
                act.ftpActive = false;
                SafeCopy(act.path, sizeof(act.path), act.ftpReturnPath);
                act.cursor = 0;
                RefreshPanel(app, app.activePanel);
            } else {
                char* sl = strrchr(act.ftpPath, '/');
                if (sl && sl != act.ftpPath) *sl = '\0';
                else SafeCopy(act.ftpPath, sizeof(act.ftpPath), "/");
                act.cursor = 0;
                RefreshPanel(app, app.activePanel);
            }
            return;
        }
        if (fe->isDir) {
            if (strcmp(act.ftpPath, "/") == 0) {
                snprintf(act.ftpPath, sizeof(act.ftpPath), "/%s", fe->name);
            } else {
                size_t curLen = strlen(act.ftpPath);
                if (curLen + 1 + strlen(fe->name) < sizeof(act.ftpPath)) {
                    strcat(act.ftpPath, "/");
                    strcat(act.ftpPath, fe->name);
                }
            }
            act.cursor = 0;
            RefreshPanel(app, app.activePanel);
            return;
        }
        FtpConfig cfg = MakeFtpConfig(act);
        char err[128] = "";
        const char* tmpFile = "T:mcx_ftp_view";
        SafeCopy(app.statusMsg, sizeof(app.statusMsg), "Downloading FTP file for view...");
        RenderStatusAndCmd(app);
        if (!ftp::DownloadFile(cfg, fe->name, tmpFile, err, sizeof(err))) {
            ShowMessage("FTP Error", err, fe->name);
        } else {
            RunViewerLoop(tmpFile);
        }
        return;
    }

    if (fe->isParent) {
        char parent[512];
        fs::ParentPath(act.path, parent, sizeof(parent));
        SafeCopy(act.path, sizeof(act.path), parent);
        act.cursor = 0;
        RefreshPanel(app, app.activePanel);
        return;
    }

    if (fe->isVolume) {
        SafeCopy(act.path, sizeof(act.path), fe->name);
        act.cursor = 0;
        RefreshPanel(app, app.activePanel);
        return;
    }

    char full[512];
    fs::JoinPath(act.path, fe->name, full, sizeof(full));

    if (fe->isDir) {
        SafeCopy(act.path, sizeof(act.path), full);
        act.cursor = 0;
        RefreshPanel(app, app.activePanel);
        return;
    }

    if (fe->kind == EntryKind::Archive) {
        const char* ext = fe->Extension();
        bool isLha = (StrCaseCmp(ext, "lha") == 0 || StrCaseCmp(ext, "lzh") == 0);
        bool isLzx = (StrCaseCmp(ext, "lzx") == 0);
        if (isLha) {
            act.lhaActive = true;
            SafeCopy(act.lhaReturnPath, sizeof(act.lhaReturnPath), act.path);
            SafeCopy(act.lhaArchivePath, sizeof(act.lhaArchivePath), full);
            act.lhaSubPath[0] = '\0';
            act.cursor = 0;
            RefreshPanel(app, app.activePanel);
            return;
        }
        if (isLzx && !fs::IsVolumesView(app.Inactive().path)) {
            if (PromptConfirm("Extract Archive", "Extract to opposite panel?", fe->name)) {
                char cmd[768];
                char err[128];
                snprintf(cmd, sizeof(cmd), "lzx x \"%s\" \"%s\"", full, app.Inactive().path);
                if (!fs::RunAmigaCommand(cmd, app.Inactive().path, err, sizeof(err))) {
                    SafeCopy(app.statusMsg, sizeof(app.statusMsg), err);
                } else {
                    RefreshPanel(app, 1 - app.activePanel);
                }
                return;
            }
        }
        RunViewerLoop(full);
    } else if ((fe->protection & FIBF_SCRIPT) != 0) {
        if (PromptConfirm("Execute Script", "Run AmigaDOS script?", fe->name)) {
            char cmd[600], err[128];
            snprintf(cmd, sizeof(cmd), "Execute \"%s\"", full);
            if (!fs::RunAmigaCommand(cmd, act.path, err, sizeof(err))) {
                SafeCopy(app.statusMsg, sizeof(app.statusMsg), err);
            }
            RefreshPanel(app, 0);
            RefreshPanel(app, 1);
        }
    } else if (fe->kind == EntryKind::Executable) {
        if (PromptConfirm("Execute", "Run program / script?", fe->name)) {
            char err[128];
            if (!fs::RunAmigaCommand(full, act.path, err, sizeof(err))) {
                SafeCopy(app.statusMsg, sizeof(app.statusMsg), err);
            }
        }
    } else {
        RunViewerLoop(full);
    }
}

void AmigaUI::ActionHelp() {
    int bw = 68;
    int bh = 20;
    int bx = (cols_ - bw) / 2;
    int by = Max(1, (rows_ - bh) / 2);

    DrawBox(bx, by, bw, bh, PEN_CYAN, PEN_POPUP, "mcx Amiga - Help & Shortcuts");
    static const char* const lines[] = {
        "F1       Help                  Tab      Switch panel",
        "F2       User Menu             Enter    Open dir / View / Run",
        "F3       Lister (Text / HEX)   BkSpace  Parent / Volumes",
        "F4       Built-in Editor       Space    Select + Calc Dir Size",
        "F5       Copy to other panel   Insert   Select + Move Down",
        "F6       Move (Shift+F6 Ren)   + / -    Select / Deselect Mask",
        "F7       Make Directory        *        Invert Selection",
        "F8/Del   Delete                Ctrl+D   Hotlist & Volumes",
        "F9       Pull-down Menu        Ctrl+I   Info Panel",
        "F10      Quit mcx              Ctrl+Q   QuickView Panel",
        "Ctrl+U   Swap Panels           Ctrl+O   AmigaShell (NewShell)",
        "Ctrl+R   Rescan Panels         Ctrl+F   Search Files & Content"
    };
    for (int i = 0; i < 12; ++i) {
        DrawTextAt(bx + 2, by + 2 + i, lines[i], bw - 4, PEN_WHITE, PEN_POPUP);
    }
    DrawTextAt(bx + 2, by + bh - 2, "Press any key or click to close...", bw - 4, PEN_YELLOW, PEN_POPUP);

    while (true) {
        WaitPort(window_->UserPort);
        struct IntuiMessage* msg;
        while ((msg = reinterpret_cast<struct IntuiMessage*>(GetMsg(window_->UserPort))) != nullptr) {
            ULONG cls = msg->Class;
            UWORD code = msg->Code;
            ReplyMsg(reinterpret_cast<struct Message*>(msg));
            if (cls == IDCMP_RAWKEY && !(code & IECODE_UP_PREFIX)) return;
            if (cls == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) return;
        }
    }
}

void AmigaUI::ActionUserMenu(AppState& app) {
    static const char* const items[] = {
        "1. Rename item (Shift+F6)",
        "2. Multi-Rename selected ([N] [E] [C])",
        "3. Search files & content (Ctrl+F)",
        "4. Compare Directories (mark diffs)",
        "5. Compute CRC-32 Checksum",
        "6. Pack selected to .lha archive",
        "7. Protection attributes (HSPARWED)",
        "8. Calculate directory size (Space)",
        "9. Connect to FTP server (Ctrl+K)",
        "0. Target = Source (sync inactive pane)",
        "A. Make Assign from current directory",
        "B. Edit S:Startup-Sequence",
        "C. Edit S:User-Startup",
        "D. Save Setup (ENVARC:mcx.prefs)"
    };
    int choice = ShowMenuModal("User Menu (F2)", items, 14, 0);
    switch (choice) {
        case 0: ActionMoveOrRename(app, true); break;
        case 1: ActionMultiRename(app); break;
        case 2: ActionSearch(app); break;
        case 3: ActionCompareDirs(app); break;
        case 4: ActionChecksums(app); break;
        case 5: ActionPackLha(app); break;
        case 6: ActionAttributes(app); break;
        case 7: {
            PanelState& act = app.Active();
            FileEntry* fe = act.CurrentEntryMut();
            if (fe && fe->isDir && !fe->isParent && !fe->isVolume) {
                char full[512];
                fs::JoinPath(act.path, fe->name, full, sizeof(full));
                uint32_t bytes = 0, fc = 0, dc = 0;
                fs::CalculateDirSize(full, bytes, fc, dc);
                fe->size = bytes;
                fe->sizeCalculated = true;
                snprintf(app.statusMsg, sizeof(app.statusMsg), "%s: %lu bytes (%lu files, %lu dirs)",
                         fe->name, static_cast<unsigned long>(bytes),
                         static_cast<unsigned long>(fc), static_cast<unsigned long>(dc));
            }
            break;
        }
        case 8: ActionConnectFtp(app); break;
        case 9: ActionSyncPanes(app); break;
        case 10: ActionAssign(app); break;
        case 11: RunEditorLoop("S:Startup-Sequence"); break;
        case 12: RunEditorLoop("S:User-Startup"); break;
        case 13:
            fs::SavePrefs(app);
            SafeCopy(app.statusMsg, sizeof(app.statusMsg), "Saved setup to ENVARC:mcx.prefs");
            break;
        default: break;
    }
}

void AmigaUI::ActionConnectFtp(AppState& app) {
    char uri[256] = "ftp://192.168.1.1/";
    PanelState& act = app.Active();
    if (act.ftpActive) {
        SafeCopy(uri, sizeof(uri), act.path);
    }
    if (!PromptInput("Connect FTP (Ctrl+K)", "URI (ftp://user:pass@host/path):", uri, sizeof(uri))) return;

    FtpConfig cfg;
    if (!ftp::ParseUri(uri, cfg)) {
        ShowMessage("FTP Error", "Invalid URI. Use ftp://user:pass@host/path");
        return;
    }
    if (!act.ftpActive) {
        SafeCopy(act.ftpReturnPath, sizeof(act.ftpReturnPath), act.path);
    }
    act.ftpActive = true;
    SafeCopy(act.ftpHost, sizeof(act.ftpHost), cfg.host);
    act.ftpPort = cfg.port;
    SafeCopy(act.ftpUser, sizeof(act.ftpUser), cfg.user);
    SafeCopy(act.ftpPass, sizeof(act.ftpPass), cfg.pass);
    SafeCopy(act.ftpPath, sizeof(act.ftpPath), cfg.path);
    act.cursor = 0;
    SafeCopy(app.statusMsg, sizeof(app.statusMsg), "Connecting to FTP...");
    RenderStatusAndCmd(app);
    RefreshPanel(app, app.activePanel);
}

void AmigaUI::ActionCompareDirs(AppState& app) {
    PanelState& p0 = app.panels[0];
    PanelState& p1 = app.panels[1];
    int diffs = 0;

    auto markDiffs = [&](PanelState& a, const PanelState& b) {
        for (size_t i = 0; i < a.entries.Size(); ++i) {
            FileEntry& fe = a.entries[i];
            if (fe.isParent || fe.isVolume || fe.isDir) {
                fe.selected = false;
                continue;
            }
            bool foundSame = false;
            for (size_t j = 0; j < b.entries.Size(); ++j) {
                const FileEntry& ob = b.entries[j];
                if (!ob.isDir && StrCaseCmp(fe.name, ob.name) == 0 && fe.size == ob.size) {
                    foundSame = true;
                    break;
                }
            }
            fe.selected = !foundSame;
            if (fe.selected) ++diffs;
        }
    };
    markDiffs(p0, p1);
    markDiffs(p1, p0);
    if (diffs == 0) {
        SafeCopy(app.statusMsg, sizeof(app.statusMsg), "Directories match (no differences).");
    } else {
        snprintf(app.statusMsg, sizeof(app.statusMsg), "Marked %d differing file(s).", diffs);
    }
}

static uint32_t ComputeFileCrc32(const char* path, bool& okOut) {
    okOut = false;
    BPTR fh = Open(const_cast<STRPTR>(path), MODE_OLDFILE);
    if (!fh) return 0;
    uint32_t crc = 0xFFFFFFFFU;
    uint8_t buf[2048];
    while (true) {
        LONG n = Read(fh, buf, sizeof(buf));
        if (n <= 0) break;
        for (LONG i = 0; i < n; ++i) {
            crc ^= buf[i];
            for (int b = 0; b < 8; ++b) {
                crc = (crc & 1U) ? ((crc >> 1) ^ 0xEDB88320U) : (crc >> 1);
            }
        }
    }
    Close(fh);
    okOut = true;
    return crc ^ 0xFFFFFFFFU;
}

void AmigaUI::ActionChecksums(AppState& app) {
    const PanelState& act = app.Active();
    if (act.ftpActive || fs::IsVolumesView(act.path)) return;
    const FileEntry* fe = act.CurrentEntry();
    if (!fe || fe->isDir || fe->isParent || fe->isVolume) {
        ShowMessage("CRC-32", "Move cursor onto a file.");
        return;
    }
    char full[512];
    fs::JoinPath(act.path, fe->name, full, sizeof(full));
    bool ok = false;
    uint32_t crc = ComputeFileCrc32(full, ok);
    if (!ok) {
        ShowMessage("CRC-32 Error", "Cannot read file:", fe->name);
        return;
    }
    char msg[64];
    snprintf(msg, sizeof(msg), "CRC-32: %08lX  (%lu B)",
             static_cast<unsigned long>(crc), static_cast<unsigned long>(fe->size));
    ShowMessage(fe->name, msg);
}

void AmigaUI::ActionPackLha(AppState& app) {
    PanelState& act = app.Active();
    if (act.ftpActive || fs::IsVolumesView(act.path)) return;
    const FileEntry* cur = act.CurrentEntry();
    char archName[112] = "archive.lha";
    if (cur && !cur->isParent && !cur->isVolume) {
        snprintf(archName, sizeof(archName), "%s.lha", cur->name);
    }
    if (!PromptInput("Pack .lha", "Output archive name:", archName, sizeof(archName))) return;

    char dstArch[512];
    const char* targetDir = (!app.Inactive().ftpActive && !fs::IsVolumesView(app.Inactive().path))
                                ? app.Inactive().path : act.path;
    fs::JoinPath(targetDir, archName, dstArch, sizeof(dstArch));

    char cmd[768];
    if (act.SelectedCount() > 0) {
        snprintf(cmd, sizeof(cmd), "lha -r a \"%s\"", dstArch);
        for (size_t i = 0; i < act.entries.Size(); ++i) {
            if (!act.entries[i].selected) continue;
            if (strlen(cmd) + strlen(act.entries[i].name) + 4 < sizeof(cmd)) {
                strcat(cmd, " \"");
                strcat(cmd, act.entries[i].name);
                strcat(cmd, "\"");
            }
        }
    } else if (cur && !cur->isParent && !cur->isVolume) {
        snprintf(cmd, sizeof(cmd), "lha -r a \"%s\" \"%s\"", dstArch, cur->name);
    } else {
        return;
    }

    char err[128] = "";
    if (!fs::RunAmigaCommand(cmd, act.path, err, sizeof(err))) {
        ShowMessage("Pack .lha Error", err);
    } else {
        RefreshPanel(app, 0);
        RefreshPanel(app, 1);
    }
}

void AmigaUI::ActionUnpackArchive(AppState& app) {
    PanelState& act = app.Active();
    if (act.ftpActive || fs::IsVolumesView(act.path)) return;
    const FileEntry* cur = act.CurrentEntry();
    if (!cur || cur->isDir || cur->isParent || cur->isVolume) return;

    const char* dot = strrchr(cur->name, '.');
    bool isLha = dot && (StrCaseCmp(dot, ".lha") == 0 || StrCaseCmp(dot, ".lzh") == 0);
    bool isLzx = dot && (StrCaseCmp(dot, ".lzx") == 0);
    if (!isLha && !isLzx) {
        ShowMessage("Unpack Archive", "Select a .lha/.lzh or .lzx file:", cur->name);
        return;
    }

    char dstDir[512];
    SafeCopy(dstDir, sizeof(dstDir),
             (!app.Inactive().ftpActive && !fs::IsVolumesView(app.Inactive().path))
                 ? app.Inactive().path : act.path);
    if (!PromptInput("Unpack Archive (Alt+F9)", "Extract to directory:", dstDir, sizeof(dstDir))) return;

    char srcArch[512];
    fs::JoinPath(act.path, cur->name, srcArch, sizeof(srcArch));
    char cmd[768];
    if (isLha) {
        snprintf(cmd, sizeof(cmd), "lha x \"%s\" \"%s\"", srcArch, dstDir);
    } else {
        snprintf(cmd, sizeof(cmd), "lzx x \"%s\" \"%s\"", srcArch, dstDir);
    }
    char err[128] = "";
    if (!fs::RunAmigaCommand(cmd, dstDir, err, sizeof(err))) {
        ShowMessage("Unpack Error", err, cur->name);
    } else {
        snprintf(app.statusMsg, sizeof(app.statusMsg), "Extracted: %s", cur->name);
        RefreshPanel(app, 0);
        RefreshPanel(app, 1);
    }
}

void AmigaUI::ActionDriveSelect(AppState& app, int panelIdx) {
    static const char* const kDrives[] = {
        "<Volumes & Assigns>",
        "SYS:",
        "RAM:",
        "DF0:",
        "DF1:",
        "DH0:",
        "C:",
        "S:",
        "LIBS:",
        "ENVARC:"
    };
    int choice = ShowMenuModal(panelIdx == 0 ? "Left Drive (Alt+F1)" : "Right Drive (Alt+F2)",
                               kDrives, 10, 0);
    if (choice < 0) return;
    PanelState& p = app.panels[panelIdx];
    p.ftpActive = false;
    if (choice == 0) p.path[0] = '\0';
    else SafeCopy(p.path, sizeof(p.path), kDrives[choice]);
    p.cursor = 0;
    app.activePanel = panelIdx;
    RefreshPanel(app, panelIdx);
}

void AmigaUI::ActionQuickSearch(AppState& app) {
    PanelState& act = app.Active();
    if (act.entries.Empty()) return;
    char prefix[64] = "";
    if (!PromptInput("Quick Search (Ctrl+S)", "Jump to name starting with:", prefix, sizeof(prefix))) return;
    if (!prefix[0]) return;
    size_t plen = strlen(prefix);
    for (size_t i = 0; i < act.entries.Size(); ++i) {
        if (StrNCaseCmp(act.entries[i].name, prefix, plen) == 0) {
            act.cursor = static_cast<int>(i);
            return;
        }
    }
    for (size_t i = 0; i < act.entries.Size(); ++i) {
        if (StrCaseStr(act.entries[i].name, prefix) != nullptr) {
            act.cursor = static_cast<int>(i);
            return;
        }
    }
    snprintf(app.statusMsg, sizeof(app.statusMsg), "Not found: %s", prefix);
}

void AmigaUI::ActionAssign(AppState& app) {
    PanelState& act = app.Active();
    if (act.ftpActive || act.lhaActive || fs::IsVolumesView(act.path)) {
        ShowMessage("Make Assign", "Open a local directory first.");
        return;
    }
    char name[64] = "WORK:";
    if (!PromptInput("Make Assign", "Assign name (e.g. WORK:):", name, sizeof(name)) || !name[0]) return;
    size_t len = strlen(name);
    if (name[len - 1] != ':' && len + 1 < sizeof(name)) {
        name[len] = ':';
        name[len + 1] = '\0';
    }
    char cmd[640], err[128] = "";
    snprintf(cmd, sizeof(cmd), "Assign %s \"%s\"", name, act.path);
    if (!fs::RunAmigaCommand(cmd, act.path, err, sizeof(err))) {
        ShowMessage("Assign Error", err);
    } else {
        snprintf(app.statusMsg, sizeof(app.statusMsg), "Assigned %s -> %s", name, act.path);
        RefreshPanel(app, 0);
        RefreshPanel(app, 1);
    }
}

void AmigaUI::ActionSyncPanes(AppState& app) {
    PanelState& act = app.Active();
    PanelState& inact = app.Inactive();
    if (act.ftpActive) return;
    inact.ftpActive = false;
    SafeCopy(inact.path, sizeof(inact.path), act.path);
    inact.cursor = 0;
    RefreshPanel(app, 1 - app.activePanel);
}

void AmigaUI::ActionView(AppState& app) {
    const PanelState& act = app.Active();
    const FileEntry* fe = act.CurrentEntry();
    if (!fe || fe->isParent || fe->isVolume) return;

    char full[512];
    fs::JoinPath(act.path, fe->name, full, sizeof(full));
    if (fe->isDir) {
        uint32_t bytes = 0, fc = 0, dc = 0;
        fs::CalculateDirSize(full, bytes, fc, dc);
        char sz[16], info[64];
        FormatSize(bytes, sz, sizeof(sz));
        snprintf(info, sizeof(info), "Size: %lu bytes (%s)", static_cast<unsigned long>(bytes), sz);
        char counts[64];
        snprintf(counts, sizeof(counts), "Files: %lu, Subdirs: %lu",
                 static_cast<unsigned long>(fc), static_cast<unsigned long>(dc));
        ShowMessage(fe->name, info, counts);
        return;
    }
    if (IsInfoFile(full) && IconBase) {
        RunIconEditorLoop(full, true);
        return;
    }
    if (IsModFile(full)) {
        ModInfo mod;
        if (ParseModFile(full, mod)) {
            RunModViewerLoop(full);
            return;
        }
    }
    if (IsIlbmFile(full)) {
        IlbmInfo ilbm;
        if (ParseIlbmFile(full, ilbm)) {
            RunIlbmViewerLoop(full);
            return;
        }
    }
    RunViewerLoop(full);
}

void AmigaUI::ActionEdit(AppState& app, bool createNew) {
    const PanelState& act = app.Active();
    if (fs::IsVolumesView(act.path)) return;
    const FileEntry* fe = act.CurrentEntry();
    char target[512];
    if (!createNew && fe && !fe->isDir && !fe->isParent && !fe->isVolume) {
        fs::JoinPath(act.path, fe->name, target, sizeof(target));
        if (IsInfoFile(target) && IconBase) {
            RunIconEditorLoop(target, false);
            RefreshPanel(app, app.activePanel);
            return;
        }
    } else {
        char nameBuf[112] = "newfile.txt";
        if (!PromptInput(createNew ? "New File (Shift+F4)" : "Edit / New File",
                         "Filename:", nameBuf, sizeof(nameBuf))) return;
        fs::JoinPath(act.path, nameBuf, target, sizeof(target));
    }
    RunEditorLoop(target);
    RefreshPanel(app, app.activePanel);
}

void AmigaUI::ActionToggleDiskUsage(AppState& app) {
    PanelState& act = app.Active();
    if (fs::IsVolumesView(act.path)) return;
    act.diskUsageMode = !act.diskUsageMode;
    if (act.diskUsageMode) {
        SafeCopy(app.statusMsg, sizeof(app.statusMsg), "Scanning directory sizes (ncdu)...");
        RenderStatusAndCmd(app);
        for (size_t i = 0; i < act.entries.Size(); ++i) {
            FileEntry& fe = act.entries[i];
            if (fe.isDir && !fe.isParent && !fe.isVolume && !fe.sizeCalculated) {
                char full[512];
                fs::JoinPath(act.path, fe.name, full, sizeof(full));
                uint32_t totalB = 0, fc = 0, dc = 0;
                fs::CalculateDirSize(full, totalB, fc, dc);
                fe.size = totalB;
                fe.sizeCalculated = true;
            }
        }
        act.sortMode = SortMode::Size;
        act.sortAsc = false;
        fs::SortEntries(act);
        SafeCopy(app.statusMsg, sizeof(app.statusMsg), "Disk usage mode (ncdu) ON");
    } else {
        act.sortMode = SortMode::Name;
        act.sortAsc = true;
        fs::SortEntries(act);
        SafeCopy(app.statusMsg, sizeof(app.statusMsg), "Disk usage mode OFF");
    }
}

static void CopyProgressUI(const char* currentFile, uint32_t doneBytes, uint32_t, void*) {
    // Keep it lightweight so Amiga floppy/CPU stays fast
    (void)currentFile;
    (void)doneBytes;
}

void AmigaUI::ActionCopy(AppState& app) {
    PanelState& act = app.Active();
    PanelState& inact = app.Inactive();
    if (fs::IsVolumesView(act.path) || fs::IsVolumesView(inact.path)) {
        ShowMessage("Copy", "Cannot copy to/from Volumes list.");
        return;
    }

    if (act.lhaActive) {
        if (inact.ftpActive || inact.lhaActive) {
            ShowMessage("Copy", "Cannot copy directly from LHA to virtual panel.");
            return;
        }
        char dstDir[512];
        SafeCopy(dstDir, sizeof(dstDir), inact.path);
        if (!PromptInput("Extract from LHA (F5)", "Destination directory:", dstDir, sizeof(dstDir))) return;

        char err[128] = "";
        int copied = 0;
        int selCount = act.SelectedCount();
        auto extractOne = [&](const FileEntry& fe) -> bool {
            if (fe.isParent || fe.isVolume) return true;
            char internal[512];
            if (fe.isDir) {
                snprintf(internal, sizeof(internal), "%s%s/#?", act.lhaSubPath, fe.name);
            } else {
                snprintf(internal, sizeof(internal), "%s%s", act.lhaSubPath, fe.name);
            }
            if (!fs::ExtractLhaSingle(act.lhaArchivePath, internal, dstDir, err, sizeof(err))) return false;
            ++copied;
            return true;
        };

        if (selCount > 0) {
            for (size_t i = 0; i < act.entries.Size(); ++i) {
                if (!act.entries[i].selected) continue;
                if (!extractOne(act.entries[i])) {
                    ShowMessage("LHA Extract Error", err, act.entries[i].name);
                    break;
                }
                act.entries[i].selected = false;
            }
        } else {
            const FileEntry* fe = act.CurrentEntry();
            if (fe && !extractOne(*fe)) {
                ShowMessage("LHA Extract Error", err, fe->name);
            }
        }
        if (copied > 0) snprintf(app.statusMsg, sizeof(app.statusMsg), "Extracted %d item(s).", copied);
        RefreshPanel(app, 1 - app.activePanel);
        return;
    }

    if (act.ftpActive && inact.ftpActive) {
        ShowMessage("Copy", "FTP -> FTP copy not supported directly.");
        return;
    }

    if (act.ftpActive || inact.ftpActive) {
        char dstDir[512];
        SafeCopy(dstDir, sizeof(dstDir), inact.path);
        if (!PromptInput("Copy FTP (F5)", "Destination:", dstDir, sizeof(dstDir))) return;

        FtpConfig cfg = MakeFtpConfig(act.ftpActive ? act : inact);
        char err[128] = "";
        int copied = 0;
        int selCount = act.SelectedCount();
        auto copyOne = [&](const FileEntry& fe) -> bool {
            if (fe.isParent || fe.isVolume || fe.isDir) return true;
            if (act.ftpActive) {
                char localDst[512];
                fs::JoinPath(dstDir, fe.name, localDst, sizeof(localDst));
                if (!ftp::DownloadFile(cfg, fe.name, localDst, err, sizeof(err))) return false;
            } else {
                char localSrc[512];
                fs::JoinPath(act.path, fe.name, localSrc, sizeof(localSrc));
                if (!ftp::UploadFile(cfg, localSrc, fe.name, err, sizeof(err))) return false;
            }
            ++copied;
            return true;
        };

        if (selCount > 0) {
            for (size_t i = 0; i < act.entries.Size(); ++i) {
                if (!act.entries[i].selected) continue;
                if (!copyOne(act.entries[i])) {
                    ShowMessage("FTP Copy Error", err, act.entries[i].name);
                    break;
                }
                act.entries[i].selected = false;
            }
        } else {
            const FileEntry* fe = act.CurrentEntry();
            if (fe && !copyOne(*fe)) {
                ShowMessage("FTP Copy Error", err, fe->name);
            }
        }
        if (copied > 0) snprintf(app.statusMsg, sizeof(app.statusMsg), "FTP copied %d file(s).", copied);
        RefreshPanel(app, 1 - app.activePanel);
        return;
    }

    char dstInput[512];
    SafeCopy(dstInput, sizeof(dstInput), inact.path);
    if (!PromptInput("Copy (F5)", "Copy to (dir or new name):", dstInput, sizeof(dstInput))) return;

    int selCount = act.SelectedCount();
    char err[128] = "";
    int copied = 0;

    if (selCount > 1) {
        for (size_t i = 0; i < act.entries.Size(); ++i) {
            if (!act.entries[i].selected) continue;
            char src[512], dstFull[512];
            fs::JoinPath(act.path, act.entries[i].name, src, sizeof(src));
            fs::JoinPath(dstInput, act.entries[i].name, dstFull, sizeof(dstFull));
            if (StrCaseCmp(src, dstFull) != 0 && fs::PathExists(dstFull)) {
                if (!PromptConfirm("Overwrite?", "Destination already exists:", dstFull)) {
                    act.entries[i].selected = false;
                    continue;
                }
            }
            if (!fs::CopyRecursive(src, dstInput, act.entries[i].name, err, sizeof(err), CopyProgressUI, nullptr)) {
                ShowMessage("Copy Error", err, act.entries[i].name);
                break;
            }
            act.entries[i].selected = false;
            ++copied;
        }
    } else {
        const FileEntry* fe = nullptr;
        size_t selIdx = 0;
        if (selCount == 1) {
            for (size_t i = 0; i < act.entries.Size(); ++i) {
                if (act.entries[i].selected) {
                    fe = &act.entries[i];
                    selIdx = i;
                    break;
                }
            }
        } else {
            fe = act.CurrentEntry();
        }
        if (!fe || fe->isParent || fe->isVolume) return;
        char src[512], outDir[512], outName[112], dstFull[512];
        fs::JoinPath(act.path, fe->name, src, sizeof(src));
        fs::ResolveCopyMoveDest(act.path, dstInput, fe->name, outDir, sizeof(outDir), outName, sizeof(outName));
        fs::JoinPath(outDir, outName, dstFull, sizeof(dstFull));
        if (StrCaseCmp(src, dstFull) != 0 && fs::PathExists(dstFull)) {
            if (!PromptConfirm("Overwrite?", "Destination already exists:", dstFull)) {
                return;
            }
        }
        if (!fs::CopyRecursive(src, outDir, outName, err, sizeof(err), CopyProgressUI, nullptr)) {
            ShowMessage("Copy Error", err, fe->name);
        } else {
            if (selCount == 1) act.entries[selIdx].selected = false;
            copied = 1;
        }
    }

    if (copied > 0) {
        snprintf(app.statusMsg, sizeof(app.statusMsg), "Copied %d item(s).", copied);
    }
    RefreshPanel(app, 0);
    RefreshPanel(app, 1);
}

void AmigaUI::ActionMoveOrRename(AppState& app, bool renameOnly) {
    PanelState& act = app.Active();
    PanelState& inact = app.Inactive();
    if (fs::IsVolumesView(act.path)) return;

    int selCount = act.SelectedCount();
    if (renameOnly || (selCount == 0 && act.CurrentEntry())) {
        const FileEntry* fe = act.CurrentEntry();
        if (!fe || fe->isParent || fe->isVolume) return;
        if (renameOnly) {
            char newName[112];
            SafeCopy(newName, sizeof(newName), fe->name);
            if (!PromptInput("Rename (Shift+F6)", "New name:", newName, sizeof(newName))) return;
            char err[128] = "";
            if (act.ftpActive) {
                if (!ftp::RenameItem(MakeFtpConfig(act), fe->name, newName, err, sizeof(err))) {
                    ShowMessage("FTP Rename Error", err);
                } else {
                    RefreshPanel(app, app.activePanel);
                }
                return;
            }
            char src[512], dstFull[512];
            fs::JoinPath(act.path, fe->name, src, sizeof(src));
            fs::JoinPath(act.path, newName, dstFull, sizeof(dstFull));
            if (StrCaseCmp(src, dstFull) != 0 && fs::PathExists(dstFull)) {
                if (!PromptConfirm("Overwrite?", "Destination already exists:", dstFull)) return;
                if (!fs::DeleteRecursive(dstFull, err, sizeof(err))) {
                    ShowMessage("Rename Error", err);
                    return;
                }
            }
            if (!fs::RenameItem(src, newName, err, sizeof(err))) {
                ShowMessage("Rename Error", err);
            } else {
                RefreshPanel(app, app.activePanel);
            }
            return;
        }
    }

    if (fs::IsVolumesView(inact.path)) {
        ShowMessage("Move", "Destination cannot be Volumes list.");
        return;
    }

    char dstInput[512];
    SafeCopy(dstInput, sizeof(dstInput), inact.path);
    if (!PromptInput("Move (F6)", "Move to (dir or new name):", dstInput, sizeof(dstInput))) return;

    char err[128] = "";
    int moved = 0;
    if (selCount > 1) {
        for (size_t i = 0; i < act.entries.Size(); ++i) {
            if (!act.entries[i].selected) continue;
            char src[512], dstFull[512];
            fs::JoinPath(act.path, act.entries[i].name, src, sizeof(src));
            fs::JoinPath(dstInput, act.entries[i].name, dstFull, sizeof(dstFull));
            if (StrCaseCmp(src, dstFull) != 0 && fs::PathExists(dstFull)) {
                if (!PromptConfirm("Overwrite?", "Destination already exists:", dstFull)) {
                    act.entries[i].selected = false;
                    continue;
                }
                if (!fs::DeleteRecursive(dstFull, err, sizeof(err))) {
                    ShowMessage("Move Error", err, act.entries[i].name);
                    break;
                }
            }
            if (!fs::MoveItem(src, dstInput, act.entries[i].name, err, sizeof(err))) {
                ShowMessage("Move Error", err, act.entries[i].name);
                break;
            }
            ++moved;
        }
    } else {
        const FileEntry* fe = nullptr;
        if (selCount == 1) {
            for (size_t i = 0; i < act.entries.Size(); ++i) {
                if (act.entries[i].selected) {
                    fe = &act.entries[i];
                    break;
                }
            }
        } else {
            fe = act.CurrentEntry();
        }
        if (!fe || fe->isParent || fe->isVolume) return;
        char src[512], outDir[512], outName[112], dstFull[512];
        fs::JoinPath(act.path, fe->name, src, sizeof(src));
        fs::ResolveCopyMoveDest(act.path, dstInput, fe->name, outDir, sizeof(outDir), outName, sizeof(outName));
        fs::JoinPath(outDir, outName, dstFull, sizeof(dstFull));
        if (StrCaseCmp(src, dstFull) != 0 && fs::PathExists(dstFull)) {
            if (!PromptConfirm("Overwrite?", "Destination already exists:", dstFull)) {
                return;
            }
            if (!fs::DeleteRecursive(dstFull, err, sizeof(err))) {
                ShowMessage("Move Error", err, fe->name);
                return;
            }
        }
        if (!fs::MoveItem(src, outDir, outName, err, sizeof(err))) {
            ShowMessage("Move Error", err, fe->name);
        } else {
            moved = 1;
        }
    }
    if (moved > 0) snprintf(app.statusMsg, sizeof(app.statusMsg), "Moved %d item(s).", moved);
    RefreshPanel(app, 0);
    RefreshPanel(app, 1);
}

void AmigaUI::ActionMkDir(AppState& app) {
    PanelState& act = app.Active();
    if (fs::IsVolumesView(act.path)) return;
    char name[112] = "";
    if (!PromptInput("Make Directory (F7)", "Directory name:", name, sizeof(name))) return;
    if (!name[0]) return;
    char err[128] = "";
    if (act.ftpActive) {
        if (!ftp::MakeDir(MakeFtpConfig(act), name, err, sizeof(err))) {
            ShowMessage("FTP MkDir Error", err);
        } else {
            RefreshPanel(app, app.activePanel);
        }
        return;
    }
    if (!fs::MakeDir(act.path, name, err, sizeof(err))) {
        ShowMessage("MkDir Error", err);
    } else {
        RefreshPanel(app, app.activePanel);
    }
}

void AmigaUI::ActionDelete(AppState& app) {
    PanelState& act = app.Active();
    if (fs::IsVolumesView(act.path)) return;

    int selCount = act.SelectedCount();
    char msg[64];
    if (selCount > 0) {
        snprintf(msg, sizeof(msg), "Delete %d selected item(s)?", selCount);
    } else {
        const FileEntry* fe = act.CurrentEntry();
        if (!fe || fe->isParent || fe->isVolume) return;
        snprintf(msg, sizeof(msg), "Delete '%s'?", fe->name);
    }

    if (!PromptConfirm("Delete (F8)", msg, "This cannot be undone!")) return;

    char err[128] = "";
    int deleted = 0;
    if (act.ftpActive) {
        FtpConfig cfg = MakeFtpConfig(act);
        if (selCount > 0) {
            for (size_t i = 0; i < act.entries.Size(); ++i) {
                if (!act.entries[i].selected) continue;
                if (!ftp::DeleteItem(cfg, act.entries[i].name, act.entries[i].isDir, err, sizeof(err))) {
                    ShowMessage("FTP Delete Error", err, act.entries[i].name);
                    break;
                }
                ++deleted;
            }
        } else {
            const FileEntry* fe = act.CurrentEntry();
            if (!ftp::DeleteItem(cfg, fe->name, fe->isDir, err, sizeof(err))) {
                ShowMessage("FTP Delete Error", err, fe->name);
            } else {
                deleted = 1;
            }
        }
        if (deleted > 0) snprintf(app.statusMsg, sizeof(app.statusMsg), "Deleted %d FTP item(s).", deleted);
        RefreshPanel(app, app.activePanel);
        return;
    }

    if (selCount > 0) {
        for (size_t i = 0; i < act.entries.Size(); ++i) {
            if (!act.entries[i].selected) continue;
            char full[512];
            fs::JoinPath(act.path, act.entries[i].name, full, sizeof(full));
            if (!fs::DeleteRecursive(full, err, sizeof(err))) {
                ShowMessage("Delete Error", err, act.entries[i].name);
                break;
            }
            ++deleted;
        }
    } else {
        const FileEntry* fe = act.CurrentEntry();
        char full[512];
        fs::JoinPath(act.path, fe->name, full, sizeof(full));
        if (!fs::DeleteRecursive(full, err, sizeof(err))) {
            ShowMessage("Delete Error", err, fe->name);
        } else {
            deleted = 1;
        }
    }
    if (deleted > 0) snprintf(app.statusMsg, sizeof(app.statusMsg), "Deleted %d item(s).", deleted);
    RefreshPanel(app, app.activePanel);
}

void AmigaUI::ActionTopMenu(AppState& app, int initialMenu) {
    static const char* const leftItems[] = {
        "Sort by Name",
        "Sort by Extension",
        "Sort by Size",
        "Sort by Date",
        "Reverse Sort Order",
        "Filter Mask...",
        "Info Panel (Ctrl+I)",
        "QuickView (Ctrl+Q)",
        "Show Volumes List",
        "Rescan Panel (Ctrl+R)"
    };
    static const char* const fileItems[] = {
        "View (F3)",
        "Edit (F4)",
        "New File (Shift+F4)",
        "Copy (F5)",
        "Move (F6)",
        "Rename (Shift+F6)",
        "Make Dir (F7)",
        "Delete (F8)",
        "Attributes (HSPARWED)",
        "Pack .lha",
        "CRC-32 Checksum",
        "Quit (F10)"
    };
    static const char* const cmdItems[] = {
        "User Menu (F2)",
        "Search Files (Ctrl+F)",
        "Compare Directories",
        "Disk Usage ncdu (Ctrl+Space)",
        "Connect FTP (Ctrl+K)",
        "Open AmigaShell (Ctrl+O)",
        "Directory Hotlist (Ctrl+D)",
        "Swap Panels (Ctrl+U)",
        "Target = Source",
        "Make Assign..."
    };
    static const char* const optItems[] = {
        "Sort Active: Name",
        "Sort Active: Extension",
        "Sort Active: Size",
        "Sort Active: Date",
        "Reverse Sort Order",
        "Help & Shortcuts (F1)",
        "Save Setup (ENVARC:)"
    };
    static const char* const rightItems[] = {
        "Sort by Name",
        "Sort by Extension",
        "Sort by Size",
        "Sort by Date",
        "Reverse Sort Order",
        "Filter Mask...",
        "Info Panel (Ctrl+I)",
        "QuickView (Ctrl+Q)",
        "Show Volumes List",
        "Rescan Panel (Ctrl+R)"
    };

    struct MenuDef {
        int colX;
        const char* title;
        const char* const* items;
        int count;
    };
    static const MenuDef kMenus[5] = {
        { 1,  "Left",    leftItems,  10 },
        { 8,  "File",    fileItems,  12 },
        { 15, "Command", cmdItems,   10 },
        { 25, "Options", optItems,   7  },
        { 35, "Right",   rightItems, 10 }
    };

    int cat = Clamp(initialMenu, 0, 4);
    int sel = 0;

    auto drawItem = [&](int i) {
        const MenuDef& m = kMenus[cat];
        if (i < 0 || i >= m.count) return;
        int bw = 32;
        int bx = Min(m.colX, cols_ - bw);
        int by = 1;
        UBYTE bg = (i == sel) ? PEN_CURSOR : PEN_POPUP;
        UBYTE fg = (i == sel) ? PEN_YELLOW : PEN_WHITE;
        DrawTextAt(bx + 1, by + 1 + i, m.items[i], bw - 2, fg, bg);
    };

    auto drawDropdown = [&]() {
        fullRedraw_ = true;
        RenderAll(app);
        const MenuDef& m = kMenus[cat];
        // Highlight active top-bar item
        DrawTextAt(m.colX, 0, m.title, static_cast<int>(strlen(m.title)) + 2, PEN_YELLOW, PEN_CURSOR);

        int bw = 32;
        int bh = m.count + 2;
        int bx = Min(m.colX, cols_ - bw);
        int by = 1;
        DrawBox(bx, by, bw, bh, PEN_CYAN, PEN_POPUP, nullptr);
        for (int i = 0; i < m.count; ++i) drawItem(i);
    };

    drawDropdown();
    ReportMouse(TRUE, window_);

    int chosenCat = -1;
    int chosenItem = -1;
    while (true) {
        WaitPort(window_->UserPort);
        struct IntuiMessage* msg;
        while ((msg = reinterpret_cast<struct IntuiMessage*>(GetMsg(window_->UserPort))) != nullptr) {
            ULONG cls = msg->Class;
            UWORD code = msg->Code;
            WORD mx = msg->MouseX;
            WORD my = msg->MouseY;
            ReplyMsg(reinterpret_cast<struct Message*>(msg));

            if (cls == IDCMP_RAWKEY && !(code & IECODE_UP_PREFIX)) {
                if (code == RAW_ESC || code == RAW_F9 || code == RAW_F10) {
                    ReportMouse(FALSE, window_);
                    fullRedraw_ = true;
                    return;
                }
                if (code == RAW_LEFT) {
                    cat = (cat + 4) % 5;
                    sel = 0;
                    drawDropdown();
                } else if (code == RAW_RIGHT) {
                    cat = (cat + 1) % 5;
                    sel = 0;
                    drawDropdown();
                } else if (code == RAW_UP && sel > 0) {
                    int old = sel--;
                    drawItem(old);
                    drawItem(sel);
                } else if (code == RAW_DOWN && sel + 1 < kMenus[cat].count) {
                    int old = sel++;
                    drawItem(old);
                    drawItem(sel);
                } else if (code == RAW_RETURN || code == RAW_ENTER) {
                    chosenCat = cat;
                    chosenItem = sel;
                    break;
                }
            } else if (cls == IDCMP_MOUSEMOVE) {
                int cx = (mx - originX_) / 8;
                int cy = (my - originY_) / charH_;
                const MenuDef& m = kMenus[cat];
                int bw = 32;
                int bh = m.count + 2;
                int bx = Min(m.colX, cols_ - bw);
                int by = 1;
                if (cy == 0 && cx >= 0 && cx < 44) {
                    int newCat = (cx < 8) ? 0 : (cx < 15) ? 1 : (cx < 25) ? 2 : (cx < 35) ? 3 : 4;
                    if (newCat != cat) {
                        cat = newCat;
                        sel = 0;
                        drawDropdown();
                    }
                } else if (cx >= bx + 1 && cx < bx + bw - 1 && cy >= by + 1 && cy < by + bh - 1) {
                    int newSel = cy - (by + 1);
                    if (newSel != sel) {
                        int old = sel;
                        sel = newSel;
                        drawItem(old);
                        drawItem(sel);
                    }
                }
            } else if (cls == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) {
                int cx = (mx - originX_) / 8;
                int cy = (my - originY_) / charH_;
                const MenuDef& m = kMenus[cat];
                int bw = 32;
                int bh = m.count + 2;
                int bx = Min(m.colX, cols_ - bw);
                int by = 1;
                if (cy == 0 && cx < 44) {
                    int newCat = (cx < 8) ? 0 : (cx < 15) ? 1 : (cx < 25) ? 2 : (cx < 35) ? 3 : 4;
                    if (newCat != cat) {
                        cat = newCat;
                        sel = 0;
                        drawDropdown();
                    }
                } else if (cx >= bx + 1 && cx < bx + bw - 1 && cy >= by + 1 && cy < by + bh - 1) {
                    chosenCat = cat;
                    chosenItem = cy - (by + 1);
                    break;
                } else {
                    ReportMouse(FALSE, window_);
                    fullRedraw_ = true;
                    return;
                }
            }
        }
        if (chosenCat >= 0) break;
    }

    ReportMouse(FALSE, window_);
    fullRedraw_ = true;
    ExecuteMenuAction(app, chosenCat, chosenItem);
}

void AmigaUI::ExecuteMenuAction(AppState& app, int chosenCat, int chosenItem) {
    fullRedraw_ = true;

    auto handlePanelMenu = [&](int pIdx, int itemIdx) {
        PanelState& p = app.panels[pIdx];
        PanelState& opp = app.panels[1 - pIdx];
        switch (itemIdx) {
            case 0: p.sortMode = SortMode::Name; fs::SortEntries(p); break;
            case 1: p.sortMode = SortMode::Extension; fs::SortEntries(p); break;
            case 2: p.sortMode = SortMode::Size; fs::SortEntries(p); break;
            case 3: p.sortMode = SortMode::Date; fs::SortEntries(p); break;
            case 4: p.sortAsc = !p.sortAsc; fs::SortEntries(p); break;
            case 5: {
                char mask[64];
                SafeCopy(mask, sizeof(mask), p.filterMask);
                if (PromptInput("Filter Mask", "Wildcard (* or *.txt):", mask, sizeof(mask))) {
                    SafeCopy(p.filterMask, sizeof(p.filterMask), mask[0] ? mask : "*");
                    RefreshPanel(app, pIdx);
                }
                break;
            }
            case 6:
                opp.viewMode = (opp.viewMode == PanelViewMode::Info) ? PanelViewMode::Normal : PanelViewMode::Info;
                break;
            case 7:
                opp.viewMode = (opp.viewMode == PanelViewMode::QuickView) ? PanelViewMode::Normal : PanelViewMode::QuickView;
                quickViewPath_[0] = '\0';
                break;
            case 8:
                p.ftpActive = false;
                p.path[0] = '\0';
                p.cursor = 0;
                RefreshPanel(app, pIdx);
                break;
            case 9:
                RefreshPanel(app, pIdx);
                break;
        }
    };

    if (chosenCat == 0) {
        handlePanelMenu(0, chosenItem);
    } else if (chosenCat == 4) {
        handlePanelMenu(1, chosenItem);
    } else if (chosenCat == 1) {
        switch (chosenItem) {
            case 0: ActionView(app); break;
            case 1: ActionEdit(app, false); break;
            case 2: ActionEdit(app, true); break;
            case 3: ActionCopy(app); break;
            case 4: ActionMoveOrRename(app, false); break;
            case 5: ActionMoveOrRename(app, true); break;
            case 6: ActionMkDir(app); break;
            case 7: ActionDelete(app); break;
            case 8: ActionAttributes(app); break;
            case 9: ActionPackLha(app); break;
            case 10: ActionChecksums(app); break;
            case 11: if (PromptConfirm("Quit", "Exit mcx Amiga?")) app.running = false; break;
        }
    } else if (chosenCat == 2) {
        switch (chosenItem) {
            case 0: ActionUserMenu(app); break;
            case 1: ActionSearch(app); break;
            case 2: ActionCompareDirs(app); break;
            case 3: ActionToggleDiskUsage(app); break;
            case 4: ActionConnectFtp(app); break;
            case 5: fs::OpenAmigaShell(app.Active().path); break;
            case 6: ActionHotlist(app); break;
            case 7: {
                char p0[512], p1[512];
                SafeCopy(p0, sizeof(p0), app.panels[0].path);
                SafeCopy(p1, sizeof(p1), app.panels[1].path);
                SafeCopy(app.panels[0].path, sizeof(app.panels[0].path), p1);
                SafeCopy(app.panels[1].path, sizeof(app.panels[1].path), p0);
                RefreshPanel(app, 0);
                RefreshPanel(app, 1);
                break;
            }
            case 8: ActionSyncPanes(app); break;
            case 9: ActionAssign(app); break;
        }
    } else if (chosenCat == 3) {
        PanelState& act = app.Active();
        switch (chosenItem) {
            case 0: act.sortMode = SortMode::Name; fs::SortEntries(act); break;
            case 1: act.sortMode = SortMode::Extension; fs::SortEntries(act); break;
            case 2: act.sortMode = SortMode::Size; fs::SortEntries(act); break;
            case 3: act.sortMode = SortMode::Date; fs::SortEntries(act); break;
            case 4: act.sortAsc = !act.sortAsc; fs::SortEntries(act); break;
            case 5: ActionHelp(); break;
            case 6:
                fs::SavePrefs(app);
                SafeCopy(app.statusMsg, sizeof(app.statusMsg), "Saved setup to ENVARC:mcx.prefs");
                break;
        }
    }
}

void AmigaUI::ActionSearch(AppState& app) {
    PanelState& act = app.Active();
    if (fs::IsVolumesView(act.path)) return;

    char mask[64] = "*";
    if (!PromptInput("Search Files", "Filename mask (* or *.c):", mask, sizeof(mask))) return;
    char content[64] = "";
    if (!PromptInput("Search Content", "Contains text (empty = any):", content, sizeof(content))) return;

    DrawBox(20, 10, 40, 5, PEN_CYAN, PEN_POPUP, "Searching...");
    DrawTextAt(22, 12, act.path, 36, PEN_WHITE, PEN_POPUP);

    Vec<SearchResult> results;
    fs::SearchFiles(act.path, mask, content, results, 100);
    if (results.Empty()) {
        ShowMessage("Search", "No matching files found.");
        return;
    }

    const char* ptrs[100];
    int cnt = Min<int>(100, static_cast<int>(results.Size()));
    for (int i = 0; i < cnt; ++i) ptrs[i] = results[static_cast<size_t>(i)].fullPath;

    int bw = 72;
    int bh = Min(20, cnt + 4);
    int bx = (cols_ - bw) / 2;
    int by = Max(1, (rows_ - bh) / 2);
    int sel = 0;
    int scroll = 0;
    int vis = bh - 4;

    auto drawRes = [&]() {
        DrawBox(bx, by, bw, bh, PEN_CYAN, PEN_POPUP, "Search Results (Enter to jump)");
        if (sel < scroll) scroll = sel;
        if (sel >= scroll + vis) scroll = sel - vis + 1;
        for (int r = 0; r < vis && scroll + r < cnt; ++r) {
            int idx = scroll + r;
            const char* s = ptrs[idx];
            int slen = static_cast<int>(strlen(s));
            const char* disp = (slen > bw - 4) ? (s + slen - (bw - 4)) : s;
            DrawTextAt(bx + 2, by + 2 + r, disp, bw - 4,
                       (idx == sel) ? PEN_YELLOW : PEN_WHITE,
                       (idx == sel) ? PEN_CURSOR : PEN_POPUP);
        }
    };
    drawRes();

    while (true) {
        WaitPort(window_->UserPort);
        struct IntuiMessage* msg;
        while ((msg = reinterpret_cast<struct IntuiMessage*>(GetMsg(window_->UserPort))) != nullptr) {
            ULONG cls = msg->Class;
            UWORD code = msg->Code;
            ReplyMsg(reinterpret_cast<struct Message*>(msg));
            if (cls == IDCMP_RAWKEY && !(code & IECODE_UP_PREFIX)) {
                if (code == RAW_ESC) return;
                if (code == RAW_UP && sel > 0) { --sel; drawRes(); }
                if (code == RAW_DOWN && sel + 1 < cnt) { ++sel; drawRes(); }
                if (code == RAW_RETURN || code == RAW_ENTER) {
                    char dir[512], base[112];
                    fs::DirName(ptrs[sel], dir, sizeof(dir));
                    fs::BaseName(ptrs[sel], base, sizeof(base));
                    SafeCopy(act.path, sizeof(act.path), dir);
                    RefreshPanel(app, app.activePanel);
                    for (size_t i = 0; i < act.entries.Size(); ++i) {
                        if (StrCaseCmp(act.entries[i].name, base) == 0) {
                            act.cursor = static_cast<int>(i);
                            break;
                        }
                    }
                    return;
                }
            }
        }
    }
}

void AmigaUI::ActionMultiRename(AppState& app) {
    PanelState& act = app.Active();
    if (act.SelectedCount() == 0) {
        ShowMessage("Multi-Rename", "Select files first (Space / Insert / +).");
        return;
    }
    char pattern[64] = "[N]_[C].[E]";
    if (!PromptInput("Multi-Rename", "Pattern ([N]=name, [E]=ext, [C]=001):", pattern, sizeof(pattern))) return;

    int counter = 1;
    int renamed = 0;
    char err[128];
    for (size_t i = 0; i < act.entries.Size(); ++i) {
        if (!act.entries[i].selected) continue;
        char newName[112];
        tools::FormatMultiRename(act.entries[i].name, pattern, counter++, newName, sizeof(newName));
        if (newName[0] && strcmp(newName, act.entries[i].name) != 0) {
            char src[512];
            fs::JoinPath(act.path, act.entries[i].name, src, sizeof(src));
            if (fs::RenameItem(src, newName, err, sizeof(err))) ++renamed;
        }
    }
    snprintf(app.statusMsg, sizeof(app.statusMsg), "Renamed %d file(s).", renamed);
    RefreshPanel(app, app.activePanel);
}

void AmigaUI::ActionAttributes(AppState& app) {
    PanelState& act = app.Active();
    const FileEntry* fe = act.CurrentEntry();
    if (!fe || fe->isParent || fe->isVolume) return;

    LONG prot = fe->protection;
    static const char* const kBitNames[8] = {
        "[H] Hold", "[S] Script", "[P] Pure", "[A] Archive",
        "[R] Read", "[W] Write",  "[E] Exec", "[D] Delete"
    };
    static const LONG kBitMask[8] = {
        FIBF_HOLD, FIBF_SCRIPT, FIBF_PURE, FIBF_ARCHIVE,
        FIBF_READ, FIBF_WRITE,  FIBF_EXECUTE, FIBF_DELETE
    };
    // Bits H,S,P,A are active-high; R,W,E,D are active-low in AmigaDOS
    auto isSet = [&](int idx) -> bool {
        return (idx < 4) ? ((prot & kBitMask[idx]) != 0) : ((prot & kBitMask[idx]) == 0);
    };
    auto toggleBit = [&](int idx) {
        prot ^= kBitMask[idx];
    };

    int bw = 48;
    int bh = 11;
    int bx = (cols_ - bw) / 2;
    int by = (rows_ - bh) / 2;
    int saveX = bx + bw / 2 - 13;
    int cancelX = bx + bw / 2 + 2;
    int btnY = by + bh - 2;

    auto redraw = [&]() {
        DrawBox(bx, by, bw, bh, PEN_CYAN, PEN_POPUP, "Attributes (HSPARWED)");
        DrawTextAt(bx + 2, by + 2, fe->name, bw - 4, PEN_YELLOW, PEN_POPUP);
        for (int i = 0; i < 8; ++i) {
            int col = i % 2;
            int row = i / 2;
            int cx = bx + 3 + col * 21;
            int cy = by + 4 + row;
            char lbl[22];
            snprintf(lbl, sizeof(lbl), "[%c] %s", isSet(i) ? 'X' : ' ', kBitNames[i]);
            DrawTextAt(cx, cy, lbl, 19, isSet(i) ? PEN_GREEN : PEN_MUTED, PEN_POPUP);
        }
        DrawButton(saveX, btnY, 11, "Save", true, false);
        DrawButton(cancelX, btnY, 11, "Cancel", false, false);
    };
    redraw();

    bool doSave = false;
    while (true) {
        WaitPort(window_->UserPort);
        struct IntuiMessage* msg;
        while ((msg = reinterpret_cast<struct IntuiMessage*>(GetMsg(window_->UserPort))) != nullptr) {
            ULONG cls = msg->Class;
            UWORD code = msg->Code;
            WORD mx = msg->MouseX;
            WORD my = msg->MouseY;
            char ch = 0;
            bool hasCh = (cls == IDCMP_RAWKEY) ? TranslateKey(msg, ch) : false;
            ReplyMsg(reinterpret_cast<struct Message*>(msg));

            if (cls == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) {
                if (HitButton(mx, my, saveX, btnY, 11)) { doSave = true; break; }
                if (HitButton(mx, my, cancelX, btnY, 11)) { return; }
                int cx = (mx - originX_) / 8;
                int cy = (my - originY_) / charH_;
                if (cy >= by + 4 && cy < by + 8) {
                    int row = cy - (by + 4);
                    int col = (cx >= bx + 24) ? 1 : 0;
                    int idx = row * 2 + col;
                    if (idx >= 0 && idx < 8) {
                        toggleBit(idx);
                        redraw();
                    }
                }
            } else if (cls == IDCMP_RAWKEY && !(code & IECODE_UP_PREFIX)) {
                if (code == RAW_ESC) return;
                if (code == RAW_RETURN || code == RAW_ENTER) { doSave = true; break; }
                if (hasCh) {
                    char lc = ToLowerChar(ch);
                    const char* keys = "hsparwed";
                    for (int i = 0; i < 8; ++i) {
                        if (lc == keys[i]) {
                            toggleBit(i);
                            redraw();
                            break;
                        }
                    }
                }
            }
        }
        if (doSave) break;
    }

    char full[512], err[128];
    fs::JoinPath(act.path, fe->name, full, sizeof(full));
    if (!fs::SetFileProtection(full, prot, err, sizeof(err))) {
        ShowMessage("Attributes Error", err);
    } else {
        RefreshPanel(app, app.activePanel);
    }
}

static void SaveHotlistFile(const AppState& app) {
    BPTR fh = Open("ENVARC:mcx.hotlist", MODE_NEWFILE);
    if (!fh) return;
    for (int i = 0; i < app.hotlistCount; ++i) {
        FPuts(fh, app.hotlist[i]);
        FPutC(fh, '\n');
    }
    Close(fh);
}

void AmigaUI::ActionHotlist(AppState& app) {
    const char* items[AppState::kMaxHotlist + 3];
    items[0] = "<Add current directory>";
    items[1] = "<Volumes & Assigns>";
    for (int i = 0; i < app.hotlistCount; ++i) items[i + 2] = app.hotlist[i];

    int choice = ShowMenuModal("Hotlist & Volumes (Ctrl+D)", items, app.hotlistCount + 2, 1);
    if (choice < 0) return;

    PanelState& act = app.Active();
    if (choice == 0) {
        if (act.path[0] && app.hotlistCount < AppState::kMaxHotlist) {
            bool exists = false;
            for (int i = 0; i < app.hotlistCount; ++i) {
                if (StrCaseCmp(app.hotlist[i], act.path) == 0) { exists = true; break; }
            }
            if (!exists) {
                SafeCopy(app.hotlist[app.hotlistCount++], 256, act.path);
                SaveHotlistFile(app);
                snprintf(app.statusMsg, sizeof(app.statusMsg), "Added to hotlist: %s", act.path);
            }
        }
        return;
    }
    if (choice == 1) {
        act.path[0] = '\0';
    } else {
        SafeCopy(act.path, sizeof(act.path), app.hotlist[choice - 2]);
    }
    act.cursor = 0;
    RefreshPanel(app, app.activePanel);
}

void AmigaUI::ActionSelectMask(AppState& app, bool select) {
    PanelState& act = app.Active();
    char mask[64] = "*";
    if (!PromptInput(select ? "Select by Mask (+)" : "Deselect by Mask (-)", "Pattern:", mask, sizeof(mask))) return;
    for (size_t i = 0; i < act.entries.Size(); ++i) {
        if (act.entries[i].isParent || act.entries[i].isVolume) continue;
        if (WildMatch(mask, act.entries[i].name)) act.entries[i].selected = select;
    }
}

void AmigaUI::ActionInvertSelection(AppState& app) {
    PanelState& act = app.Active();
    for (size_t i = 0; i < act.entries.Size(); ++i) {
        if (act.entries[i].isParent || act.entries[i].isVolume) continue;
        act.entries[i].selected = !act.entries[i].selected;
    }
}

void AmigaUI::DrawSyntaxLine(int cx, int cy, const char* text, int maxChars, UBYTE bg) {
    int len = static_cast<int>(strlen(text));
    if (len > maxChars) len = maxChars;
    int i = 0;
    while (i < len) {
        char c = text[i];
        UBYTE fg = PEN_WHITE;
        int start = i;
        if ((c == '/' && i + 1 < len && text[i + 1] == '/') || c == ';' || c == '#') {
            fg = (c == '#') ? PEN_GREEN : PEN_MUTED;
            i = len;
        } else if (c == '"' || c == '\'') {
            char q = c;
            ++i;
            while (i < len && text[i] != q) {
                if (text[i] == '\\' && i + 1 < len) ++i;
                ++i;
            }
            if (i < len) ++i;
            fg = PEN_YELLOW;
        } else if (c >= '0' && c <= '9') {
            while (i < len && ((text[i] >= '0' && text[i] <= '9') || text[i] == '.' || text[i] == 'x')) ++i;
            fg = PEN_PURPLE;
        } else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') {
            while (i < len && ((text[i] >= 'a' && text[i] <= 'z') || (text[i] >= 'A' && text[i] <= 'Z') ||
                               (text[i] >= '0' && text[i] <= '9') || text[i] == '_')) ++i;
            int wlen = i - start;
            auto eq = [&](const char* kw) -> bool {
                return static_cast<int>(strlen(kw)) == wlen && strncmp(text + start, kw, wlen) == 0;
            };
            if (eq("if") || eq("else") || eq("for") || eq("while") || eq("return") ||
                eq("struct") || eq("class") || eq("void") || eq("int") || eq("char") ||
                eq("bool") || eq("const") || eq("switch") || eq("case") || eq("break") ||
                eq("DO") || eq("END") || eq("IF") || eq("THEN") || eq("ELSE") || eq("CALL")) {
                fg = PEN_RED;
            }
        } else {
            ++i;
        }
        char seg[82];
        int segLen = Min<int>(sizeof(seg) - 1, i - start);
        memcpy(seg, text + start, segLen);
        seg[segLen] = '\0';
        DrawTextAt(cx + start, cy, seg, segLen, fg, bg);
    }
}

void AmigaUI::RunViewerLoop(const char* path) {
    fullRedraw_ = true;
    char err[128];
    if (!viewer_.Load(path, err, sizeof(err))) {
        ShowMessage("Viewer Error", err);
        return;
    }
    int bodyRows = rows_ - 2;
    viewer_.RebuildLines(cols_ - 2);

    auto draw = [&]() {
        FillRectChars(0, 0, cols_, 1, PEN_CURSOR);
        char hdr[80];
        snprintf(hdr, sizeof(hdr), " Lister [%s] %s (%lu bytes) ",
                 viewer_.hexMode ? "HEX" : "TXT", viewer_.filePath,
                 static_cast<unsigned long>(viewer_.size));
        DrawTextAt(0, 0, hdr, cols_, PEN_WHITE, PEN_CURSOR);

        FillRectChars(0, 1, cols_, bodyRows, PEN_PANEL_ACT);
        for (int r = 0; r < bodyRows; ++r) {
            int lineIdx = viewer_.scrollLine + r;
            if (lineIdx >= viewer_.totalLines) break;
            char buf[80];
            if (viewer_.hexMode) {
                uint32_t off = static_cast<uint32_t>(lineIdx) * 16;
                snprintf(buf, sizeof(buf), "%06lX: ", static_cast<unsigned long>(off));
                int pos = 8;
                for (int b = 0; b < 16; ++b) {
                    if (off + b < viewer_.size) {
                        snprintf(buf + pos, sizeof(buf) - pos, "%02X ", viewer_.data[off + b]);
                    } else {
                        snprintf(buf + pos, sizeof(buf) - pos, "   ");
                    }
                    pos += 3;
                }
                buf[pos++] = '|';
                for (int b = 0; b < 16 && off + b < viewer_.size; ++b) {
                    uint8_t c = viewer_.data[off + b];
                    buf[pos++] = (c >= 32 && c < 127) ? static_cast<char>(c) : '.';
                }
                buf[pos] = '\0';
                DrawTextAt(1, 1 + r, buf, cols_ - 2,
                           (lineIdx == viewer_.matchLine) ? PEN_YELLOW : PEN_CYAN, PEN_PANEL_ACT);
            } else {
                uint32_t off = viewer_.lineOffsets[static_cast<size_t>(lineIdx)];
                uint32_t end = (static_cast<size_t>(lineIdx + 1) < viewer_.lineOffsets.Size())
                                   ? viewer_.lineOffsets[static_cast<size_t>(lineIdx + 1)]
                                   : viewer_.size;
                int len = Min<int>(cols_ - 2, static_cast<int>(end - off));
                int out = 0;
                for (int k = 0; k < len; ++k) {
                    char c = static_cast<char>(viewer_.data[off + k]);
                    if (c == '\n' || c == '\r') break;
                    buf[out++] = (c >= 32 && c < 127) ? c : ' ';
                }
                buf[out] = '\0';
                if (lineIdx == viewer_.matchLine) {
                    DrawTextAt(1, 1 + r, buf, cols_ - 2, PEN_YELLOW, PEN_PANEL_ACT);
                } else {
                    DrawSyntaxLine(1, 1 + r, buf, cols_ - 2, PEN_PANEL_ACT);
                }
            }
        }

        DrawTextAt(0, rows_ - 1,
                   " [Up/Dn/Space] Scroll  [H/F4] Hex  [W] Wrap  [G] Goto  [/] Find  [Esc/F3] Close",
                   cols_, PEN_BG_BAR, PEN_CURSOR);
    };
    draw();

    while (true) {
        WaitPort(window_->UserPort);
        struct IntuiMessage* msg;
        while ((msg = reinterpret_cast<struct IntuiMessage*>(GetMsg(window_->UserPort))) != nullptr) {
            ULONG cls = msg->Class;
            UWORD code = msg->Code;
            char ch = 0;
            bool hasCh = (cls == IDCMP_RAWKEY) ? TranslateKey(msg, ch) : false;
            ReplyMsg(reinterpret_cast<struct Message*>(msg));

            if (cls == IDCMP_RAWKEY && !(code & IECODE_UP_PREFIX)) {
                if (code == RAW_ESC || code == RAW_F3 || code == RAW_F10) {
                    viewer_.Free();
                    return;
                }
                if (code == RAW_UP && viewer_.scrollLine > 0) { --viewer_.scrollLine; draw(); }
                else if (code == RAW_DOWN && viewer_.scrollLine + 1 < viewer_.totalLines) { ++viewer_.scrollLine; draw(); }
                else if (code == RAW_SPACE || (hasCh && ch == ' ')) {
                    viewer_.scrollLine = Min(Max(0, viewer_.totalLines - 1), viewer_.scrollLine + bodyRows - 1);
                    draw();
                } else if (code == RAW_F4 || (hasCh && (ch == 'h' || ch == 'H'))) {
                    viewer_.hexMode = !viewer_.hexMode;
                    viewer_.scrollLine = 0;
                    viewer_.RebuildLines(cols_ - 2);
                    draw();
                } else if (code == RAW_F2 || (hasCh && (ch == 'w' || ch == 'W'))) {
                    viewer_.wrapMode = !viewer_.wrapMode;
                    viewer_.scrollLine = 0;
                    viewer_.RebuildLines(cols_ - 2);
                    draw();
                } else if (code == RAW_F5 || (hasCh && (ch == 'g' || ch == 'G'))) {
                    char buf[24] = "";
                    if (PromptInput(viewer_.hexMode ? "Goto Hex Offset" : "Goto Line",
                                    viewer_.hexMode ? "Hex offset (e.g. 1A0):" : "Line number (1..N):",
                                    buf, sizeof(buf)) && buf[0]) {
                        if (viewer_.hexMode) {
                            unsigned long off = strtoul(buf, nullptr, 16);
                            viewer_.scrollLine = Clamp<int>(static_cast<int>(off / 16), 0, Max(0, viewer_.totalLines - 1));
                        } else {
                            int ln = atoi(buf);
                            viewer_.scrollLine = Clamp(ln - 1, 0, Max(0, viewer_.totalLines - 1));
                        }
                    }
                    draw();
                } else if (hasCh && ch == '/') {
                    if (PromptInput("Lister Search", "Find text:", viewer_.searchQuery, sizeof(viewer_.searchQuery))) {
                        viewer_.matchLine = -1;
                        viewer_.SearchNext();
                    }
                    draw();
                } else if (hasCh && (ch == 'n' || ch == 'N')) {
                    viewer_.SearchNext();
                    draw();
                }
            }
        }
    }
}

void AmigaUI::RunEditorLoop(const char* path) {
    fullRedraw_ = true;
    char err[128];
    if (!editor_.Load(path, err, sizeof(err))) {
        ShowMessage("Editor Error", err);
        return;
    }
    int bodyRows = rows_ - 2;

    auto draw = [&]() {
        if (editor_.cursorRow < editor_.scrollRow) editor_.scrollRow = editor_.cursorRow;
        if (editor_.cursorRow >= editor_.scrollRow + bodyRows) editor_.scrollRow = editor_.cursorRow - bodyRows + 1;
        if (editor_.cursorCol < editor_.scrollCol) editor_.scrollCol = editor_.cursorCol;
        if (editor_.cursorCol >= editor_.scrollCol + cols_ - 2) editor_.scrollCol = editor_.cursorCol - cols_ + 3;

        char hdr[80];
        snprintf(hdr, sizeof(hdr), " Editor: %s%s  Ln %d/%lu Col %d ",
                 editor_.filePath, editor_.modified ? " *" : "",
                 editor_.cursorRow + 1, static_cast<unsigned long>(editor_.lines.Size()),
                 editor_.cursorCol + 1);
        DrawTextAt(0, 0, hdr, cols_, PEN_WHITE, PEN_CURSOR);

        FillRectChars(0, 1, cols_, bodyRows, PEN_PANEL_INACT);
        for (int r = 0; r < bodyRows; ++r) {
            int lidx = editor_.scrollRow + r;
            if (lidx >= static_cast<int>(editor_.lines.Size())) break;
            const tools::EditorLine& l = editor_.lines[static_cast<size_t>(lidx)];
            const char* text = (editor_.scrollCol < l.len) ? (l.text + editor_.scrollCol) : "";
            DrawTextAt(1, 1 + r, text, cols_ - 2, PEN_WHITE, PEN_PANEL_INACT);
        }

        // Draw cursor cell
        int curScreenX = 1 + (editor_.cursorCol - editor_.scrollCol);
        int curScreenY = 1 + (editor_.cursorRow - editor_.scrollRow);
        if (curScreenX >= 1 && curScreenX < cols_ - 1 && curScreenY >= 1 && curScreenY <= bodyRows) {
            const tools::EditorLine& l = editor_.lines[static_cast<size_t>(editor_.cursorRow)];
            char c = (editor_.cursorCol < l.len) ? l.text[editor_.cursorCol] : ' ';
            char cs[2] = {c, '\0'};
            DrawTextAt(curScreenX, curScreenY, cs, 1, PEN_BG_BAR, PEN_YELLOW);
        }

        DrawTextAt(0, rows_ - 1, " [F2] Save   [F7] Find   [Ctrl+G] Goto Line   [Esc/F10] Exit",
                   cols_, PEN_BG_BAR, PEN_CURSOR);
    };
    draw();

    char edQuery[64] = "";
    while (true) {
        WaitPort(window_->UserPort);
        struct IntuiMessage* msg;
        while ((msg = reinterpret_cast<struct IntuiMessage*>(GetMsg(window_->UserPort))) != nullptr) {
            ULONG cls = msg->Class;
            UWORD code = msg->Code;
            UWORD qual = msg->Qualifier;
            bool ctrl = (qual & IEQUALIFIER_CONTROL) != 0;
            char ch = 0;
            bool hasCh = (cls == IDCMP_RAWKEY) ? TranslateKey(msg, ch) : false;
            ReplyMsg(reinterpret_cast<struct Message*>(msg));

            if (cls == IDCMP_RAWKEY && !(code & IECODE_UP_PREFIX)) {
                if (code == RAW_ESC || code == RAW_F10) {
                    if (!editor_.modified || PromptConfirm("Editor", "Discard unsaved changes?")) {
                        editor_.Free();
                        return;
                    }
                    draw();
                } else if (code == RAW_F2) {
                    if (!editor_.Save(err, sizeof(err))) ShowMessage("Save Error", err);
                    draw();
                } else if (code == RAW_F7 || (ctrl && hasCh && ToLowerChar(ch) == 'f')) {
                    if (PromptInput("Editor Find (F7)", "Search text:", edQuery, sizeof(edQuery)) && edQuery[0]) {
                        size_t totalL = editor_.lines.Size();
                        for (size_t off = 0; off < totalL; ++off) {
                            size_t r = (static_cast<size_t>(editor_.cursorRow) + 1 + off) % totalL;
                            const char* hit = StrCaseStr(editor_.lines[r].text, edQuery);
                            if (hit) {
                                editor_.cursorRow = static_cast<int>(r);
                                editor_.cursorCol = static_cast<int>(hit - editor_.lines[r].text);
                                break;
                            }
                        }
                    }
                    draw();
                } else if (ctrl && hasCh && ToLowerChar(ch) == 'g') {
                    char lbuf[16] = "";
                    if (PromptInput("Goto Line (Ctrl+G)", "Line number:", lbuf, sizeof(lbuf)) && lbuf[0]) {
                        int ln = atoi(lbuf);
                        editor_.cursorRow = Clamp(ln - 1, 0, Max(0, static_cast<int>(editor_.lines.Size()) - 1));
                        editor_.cursorCol = 0;
                    }
                    draw();
                } else if (code == RAW_UP && editor_.cursorRow > 0) {
                    --editor_.cursorRow;
                    editor_.cursorCol = Min(editor_.cursorCol, editor_.lines[static_cast<size_t>(editor_.cursorRow)].len);
                    draw();
                } else if (code == RAW_DOWN && static_cast<size_t>(editor_.cursorRow + 1) < editor_.lines.Size()) {
                    ++editor_.cursorRow;
                    editor_.cursorCol = Min(editor_.cursorCol, editor_.lines[static_cast<size_t>(editor_.cursorRow)].len);
                    draw();
                } else if (code == RAW_LEFT && editor_.cursorCol > 0) {
                    --editor_.cursorCol;
                    draw();
                } else if (code == RAW_RIGHT && editor_.cursorCol < editor_.lines[static_cast<size_t>(editor_.cursorRow)].len) {
                    ++editor_.cursorCol;
                    draw();
                } else if (code == RAW_RETURN || code == RAW_ENTER) {
                    editor_.NewLine();
                    draw();
                } else if (code == RAW_BACKSPACE) {
                    editor_.Backspace();
                    draw();
                } else if (code == RAW_DEL) {
                    editor_.DeleteChar();
                    draw();
                } else if (hasCh && ch >= 32 && ch < 127) {
                    editor_.InsertChar(ch);
                    draw();
                }
            }
        }
    }
}

void AmigaUI::RunModViewerLoop(const char* path) {
    fullRedraw_ = true;
    ModInfo mod;
    if (!ParseModFile(path, mod)) {
        RunViewerLoop(path);
        return;
    }
    int scroll = 0;
    int listRows = Max(6, rows_ - 8);
    int btnY = rows_ - 2;

    auto draw = [&]() {
        FillRectChars(0, 0, cols_, rows_, PEN_PANEL_INACT);
        char hdr[96];
        snprintf(hdr, sizeof(hdr), " ProTracker MOD: %s ", path);
        DrawTextAt(0, 0, hdr, cols_, PEN_WHITE, PEN_CURSOR);

        DrawBox(1, 1, cols_ - 2, 4, PEN_BORDER, PEN_PANEL_INACT, "Module Info");
        char info[80];
        snprintf(info, sizeof(info), "Title: %-20s   Format: %s (%d channels)   Song Len: %d",
                 mod.title, mod.tag, mod.channels, mod.songLen);
        DrawTextAt(3, 2, info, cols_ - 6, PEN_YELLOW, PEN_PANEL_INACT);
        DrawTextAt(3, 3, "31 Instrument Samples (Up/Down to scroll):", cols_ - 6, PEN_CYAN, PEN_PANEL_INACT);

        DrawBox(1, 5, cols_ - 2, listRows + 2, PEN_CYAN, PEN_PANEL_INACT, "Sample Table");
        for (int r = 0; r < listRows; ++r) {
            int s = scroll + r;
            if (s >= 31) break;
            char line[64];
            snprintf(line, sizeof(line), " %02d. %-22.22s   %7lu bytes",
                     s + 1, mod.samples[s].name, static_cast<unsigned long>(mod.samples[s].bytes));
            DrawTextAt(3, 6 + r, line, cols_ - 6,
                       mod.samples[s].bytes > 0 ? PEN_WHITE : PEN_MUTED, PEN_PANEL_INACT);
        }

        FillRectChars(0, btnY - 1, cols_, 3, PEN_BG_BAR);
        DrawButton(2, btnY, 12, "Hex (F3)", true, false);
        DrawButton(16, btnY, 13, "Close (Esc)", false, false);
    };
    draw();

    while (true) {
        WaitPort(window_->UserPort);
        struct IntuiMessage* msg;
        while ((msg = reinterpret_cast<struct IntuiMessage*>(GetMsg(window_->UserPort))) != nullptr) {
            ULONG cls = msg->Class;
            UWORD code = msg->Code;
            WORD mx = msg->MouseX;
            WORD my = msg->MouseY;
            ReplyMsg(reinterpret_cast<struct Message*>(msg));
            if (cls == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) {
                if (HitButton(mx, my, 2, btnY, 12)) { RunViewerLoop(path); return; }
                if (HitButton(mx, my, 16, btnY, 13)) return;
            } else if (cls == IDCMP_RAWKEY && !(code & IECODE_UP_PREFIX)) {
                if (code == RAW_ESC || code == RAW_F10) return;
                if (code == RAW_F3) { RunViewerLoop(path); return; }
                if (code == RAW_UP && scroll > 0) { --scroll; draw(); }
                if (code == RAW_DOWN && scroll + listRows < 31) { ++scroll; draw(); }
            }
        }
    }
}

void AmigaUI::RunIlbmViewerLoop(const char* path) {
    fullRedraw_ = true;
    IlbmInfo ilbm;
    if (!ParseIlbmFile(path, ilbm)) {
        RunViewerLoop(path);
        return;
    }

    int bw = 56;
    int bh = 10;
    int bx = (cols_ - bw) / 2;
    int by = (rows_ - bh) / 2;
    int mvX = bx + 3;
    int hexX = bx + 22;
    int closeX = bx + 38;
    int btnY = by + bh - 2;

    DrawBox(bx, by, bw, bh, PEN_CYAN, PEN_POPUP, "IFF ILBM Image");
    char line[64];
    DrawTextAt(bx + 2, by + 2, path, bw - 4, PEN_WHITE, PEN_POPUP);
    snprintf(line, sizeof(line), "Dimensions:  %u x %u px", ilbm.width, ilbm.height);
    DrawTextAt(bx + 2, by + 4, line, bw - 4, PEN_YELLOW, PEN_POPUP);
    snprintf(line, sizeof(line), "Bitplanes:   %u (%lu colors)   Pack: %s",
             ilbm.planes, static_cast<unsigned long>(ilbm.colors),
             ilbm.compression ? "ByteRun1" : "None");
    DrawTextAt(bx + 2, by + 5, line, bw - 4, PEN_GREEN, PEN_POPUP);

    DrawButton(mvX, btnY, 17, "MultiView (Enter)", true, false);
    DrawButton(hexX, btnY, 14, "Hex (F3)", false, false);
    DrawButton(closeX, btnY, 14, "Close (Esc)", false, false);

    while (true) {
        WaitPort(window_->UserPort);
        struct IntuiMessage* msg;
        while ((msg = reinterpret_cast<struct IntuiMessage*>(GetMsg(window_->UserPort))) != nullptr) {
            ULONG cls = msg->Class;
            UWORD code = msg->Code;
            WORD mx = msg->MouseX;
            WORD my = msg->MouseY;
            ReplyMsg(reinterpret_cast<struct Message*>(msg));
            if (cls == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) {
                if (HitButton(mx, my, mvX, btnY, 17)) {
                    char cmd[600], err[128];
                    snprintf(cmd, sizeof(cmd), "SYS:Utilities/MultiView \"%s\"", path);
                    if (!fs::RunAmigaCommand(cmd, nullptr, err, sizeof(err))) {
                        ShowMessage("MultiView Error", err);
                    }
                    return;
                }
                if (HitButton(mx, my, hexX, btnY, 14)) { RunViewerLoop(path); return; }
                if (HitButton(mx, my, closeX, btnY, 14)) return;
            } else if (cls == IDCMP_RAWKEY && !(code & IECODE_UP_PREFIX)) {
                if (code == RAW_ESC || code == RAW_F10) return;
                if (code == RAW_F3) { RunViewerLoop(path); return; }
                if (code == RAW_RETURN || code == RAW_ENTER) {
                    char cmd[600], err[128];
                    snprintf(cmd, sizeof(cmd), "SYS:Utilities/MultiView \"%s\"", path);
                    if (!fs::RunAmigaCommand(cmd, nullptr, err, sizeof(err))) {
                        ShowMessage("MultiView Error", err);
                    }
                    return;
                }
            }
        }
    }
}

void AmigaUI::RunIconEditorLoop(const char* path, bool readOnly) {
    fullRedraw_ = true;
    char basePath[512];
    StripInfoExt(path, basePath, sizeof(basePath));

    struct DiskObject* dobj = GetDiskObject(const_cast<STRPTR>(basePath));
    if (!dobj) {
        if (readOnly) RunViewerLoop(path);
        else RunEditorLoop(path);
        return;
    }

    UBYTE iconType = dobj->do_Type;
    LONG stackSize = dobj->do_StackSize;
    char defaultTool[256];
    SafeCopy(defaultTool, sizeof(defaultTool),
             dobj->do_DefaultTool ? reinterpret_cast<const char*>(dobj->do_DefaultTool) : "");

    static constexpr int kMaxTT = 32;
    char ttBuf[kMaxTT][128];
    int ttCount = 0;
    if (dobj->do_ToolTypes) {
        while (dobj->do_ToolTypes[ttCount] && ttCount < kMaxTT) {
            SafeCopy(ttBuf[ttCount], sizeof(ttBuf[ttCount]),
                     reinterpret_cast<const char*>(dobj->do_ToolTypes[ttCount]));
            ++ttCount;
        }
    }

    bool modified = false;
    int sel = 0;
    int scroll = 0;
    int listTop = 6;
    int listRows = Max(5, rows_ - 9);

    auto totalRows = [&]() -> int { return 3 + ttCount; };

    auto draw = [&]() {
        FillRectChars(0, 0, cols_, rows_, PEN_PANEL_INACT);
        char hdr[96];
        snprintf(hdr, sizeof(hdr), " Icon (.info) %s: %s%s ",
                 readOnly ? "Viewer" : "Editor", path, modified ? " *" : "");
        DrawTextAt(0, 0, hdr, cols_, PEN_WHITE, PEN_CURSOR);

        // Info summary & graphic preview box
        DrawBox(1, 1, cols_ - 2, 4, PEN_BORDER, PEN_PANEL_INACT, "Workbench Icon");
        char infoLine[64];
        struct Image* img1 = reinterpret_cast<struct Image*>(dobj->do_Gadget.GadgetRender);
        struct Image* img2 = reinterpret_cast<struct Image*>(dobj->do_Gadget.SelectRender);
        snprintf(infoLine, sizeof(infoLine), "Dimensions: %dx%d px, Depth: %d",
                 static_cast<int>(dobj->do_Gadget.Width),
                 static_cast<int>(dobj->do_Gadget.Height),
                 img1 ? static_cast<int>(img1->Depth) : 0);
        DrawTextAt(3, 2, infoLine, cols_ - 24, PEN_CYAN, PEN_PANEL_INACT);
        DrawTextAt(3, 3, "Use Up/Down + Enter or Click to edit fields", cols_ - 24, PEN_MUTED, PEN_PANEL_INACT);

        if (img1 && img1->Height <= 3 * charH_ + 4) {
            int px = originX_ + (cols_ - 16) * 8;
            int py = originY_ + charH_ + 4;
            DrawImage(rp_, img1, px, py);
            if (img2 && (cols_ - 16) * 8 + img1->Width + 6 + img2->Width < cols_ * 8) {
                DrawImage(rp_, img2, px + img1->Width + 6, py);
            }
        }

        // Editable fields list
        int total = totalRows();
        if (sel >= total) sel = Max(0, total - 1);
        if (sel < scroll) scroll = sel;
        if (sel >= scroll + listRows) scroll = sel - listRows + 1;

        DrawBox(1, listTop - 1, cols_ - 2, listRows + 2, PEN_CYAN, PEN_PANEL_INACT, "Properties & ToolTypes");
        for (int r = 0; r < listRows; ++r) {
            int idx = scroll + r;
            if (idx >= total) break;
            char rowText[96];
            UBYTE fg = PEN_WHITE;
            if (idx == 0) {
                snprintf(rowText, sizeof(rowText), "Type:         %s", IconTypeName(iconType));
                fg = PEN_CYAN;
            } else if (idx == 1) {
                snprintf(rowText, sizeof(rowText), "Stack Size:   %ld", static_cast<long>(stackSize));
                fg = PEN_WHITE;
            } else if (idx == 2) {
                snprintf(rowText, sizeof(rowText), "Default Tool: %s",
                         defaultTool[0] ? defaultTool : "<none>");
                fg = PEN_GREEN;
            } else {
                snprintf(rowText, sizeof(rowText), "ToolType[%02d]: %s", idx - 3, ttBuf[idx - 3]);
                fg = PEN_YELLOW;
            }
            bool isSel = (idx == sel);
            UBYTE bg = isSel ? PEN_CURSOR : PEN_PANEL_INACT;
            if (isSel) fg = PEN_YELLOW;
            DrawTextAt(3, listTop + r, rowText, cols_ - 6, fg, bg);
        }

        // Bottom clickable 3D buttons
        int btnY = rows_ - 2;
        FillRectChars(0, btnY - 1, cols_, 3, PEN_BG_BAR);
        if (!readOnly) {
            DrawButton(2,  btnY, 12, "Save (F2)", true, false);
            DrawButton(16, btnY, 11, "Add TT",    false, false);
            DrawButton(29, btnY, 11, "Del TT",    false, false);
            DrawButton(42, btnY, 12, "Hex (F3)",  false, false);
            DrawButton(56, btnY, 13, "Close (Esc)", false, false);
        } else {
            DrawButton(2,  btnY, 12, "Hex (F3)",  true, false);
            DrawButton(16, btnY, 13, "Close (Esc)", false, false);
        }
    };
    draw();

    auto editSelected = [&]() {
        if (readOnly) return;
        if (sel == 0) {
            static const UBYTE kTypes[] = { WBDISK, WBDRAWER, WBTOOL, WBPROJECT, WBGARBAGE };
            static const char* const kTypeLabels[] = {
                "Disk (WBDISK)",
                "Drawer (WBDRAWER)",
                "Tool (WBTOOL)",
                "Project (WBPROJECT)",
                "Trashcan (WBGARBAGE)"
            };
            int cur = 2;
            for (int i = 0; i < 5; ++i) {
                if (kTypes[i] == iconType) { cur = i; break; }
            }
            int choice = ShowMenuModal("Select Icon Type", kTypeLabels, 5, cur);
            if (choice >= 0 && choice < 5 && kTypes[choice] != iconType) {
                iconType = kTypes[choice];
                modified = true;
            }
        } else if (sel == 1) {
            char buf[24];
            snprintf(buf, sizeof(buf), "%ld", static_cast<long>(stackSize));
            if (PromptInput("Stack Size", "Bytes (e.g. 32768):", buf, sizeof(buf))) {
                LONG v = atol(buf);
                if (v >= 512) { stackSize = v; modified = true; }
            }
        } else if (sel == 2) {
            if (PromptInput("Default Tool", "Program path (or empty):", defaultTool, sizeof(defaultTool))) {
                modified = true;
            }
        } else if (sel >= 3 && sel - 3 < ttCount) {
            if (PromptInput("Edit ToolType", "Value (e.g. WORKBENCH):", ttBuf[sel - 3], sizeof(ttBuf[0]))) {
                modified = true;
            }
        }
        draw();
    };

    auto addToolType = [&]() {
        if (readOnly || ttCount >= kMaxTT) return;
        char buf[128] = "";
        if (PromptInput("Add ToolType", "New ToolType:", buf, sizeof(buf)) && buf[0]) {
            SafeCopy(ttBuf[ttCount], sizeof(ttBuf[ttCount]), buf);
            sel = 3 + ttCount;
            ++ttCount;
            modified = true;
        }
        draw();
    };

    auto delToolType = [&]() {
        if (readOnly || sel < 3 || sel - 3 >= ttCount) return;
        int idx = sel - 3;
        for (int i = idx; i + 1 < ttCount; ++i) {
            SafeCopy(ttBuf[i], sizeof(ttBuf[i]), ttBuf[i + 1]);
        }
        --ttCount;
        modified = true;
        draw();
    };

    auto saveIcon = [&]() {
        if (readOnly) return;
        UBYTE origType = dobj->do_Type;
        LONG origStack = dobj->do_StackSize;
        STRPTR origTool = dobj->do_DefaultTool;
        char** origTT = dobj->do_ToolTypes;

        char* newTT[kMaxTT + 1];
        for (int i = 0; i < ttCount; ++i) {
            newTT[i] = ttBuf[i];
        }
        newTT[ttCount] = nullptr;

        dobj->do_Type = iconType;
        dobj->do_StackSize = stackSize;
        dobj->do_DefaultTool = defaultTool[0] ? reinterpret_cast<STRPTR>(defaultTool) : nullptr;
        dobj->do_ToolTypes = newTT;

        BOOL ok = PutDiskObject(const_cast<STRPTR>(basePath), dobj);

        dobj->do_Type = origType;
        dobj->do_StackSize = origStack;
        dobj->do_DefaultTool = origTool;
        dobj->do_ToolTypes = origTT;

        if (!ok) {
            char err[64];
            snprintf(err, sizeof(err), "PutDiskObject failed (err %ld)", static_cast<long>(IoErr()));
            ShowMessage("Icon Save Error", err);
        } else {
            modified = false;
            ShowMessage("Icon Saved", "Updated .info file:", path);
        }
        draw();
    };

    int btnY = rows_ - 2;
    while (true) {
        WaitPort(window_->UserPort);
        struct IntuiMessage* msg;
        while ((msg = reinterpret_cast<struct IntuiMessage*>(GetMsg(window_->UserPort))) != nullptr) {
            ULONG cls = msg->Class;
            UWORD code = msg->Code;
            WORD mx = msg->MouseX;
            WORD my = msg->MouseY;
            char ch = 0;
            bool hasCh = (cls == IDCMP_RAWKEY) ? TranslateKey(msg, ch) : false;
            ReplyMsg(reinterpret_cast<struct Message*>(msg));

            if (cls == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) {
                if (!readOnly) {
                    if (HitButton(mx, my, 2, btnY, 12)) { saveIcon(); continue; }
                    if (HitButton(mx, my, 16, btnY, 11)) { addToolType(); continue; }
                    if (HitButton(mx, my, 29, btnY, 11)) { delToolType(); continue; }
                    if (HitButton(mx, my, 42, btnY, 12)) {
                        FreeDiskObject(dobj);
                        RunViewerLoop(path);
                        return;
                    }
                    if (HitButton(mx, my, 56, btnY, 13)) {
                        if (!modified || PromptConfirm("Icon Editor", "Discard unsaved changes?")) {
                            FreeDiskObject(dobj);
                            return;
                        }
                        draw();
                        continue;
                    }
                } else {
                    if (HitButton(mx, my, 2, btnY, 12)) {
                        FreeDiskObject(dobj);
                        RunViewerLoop(path);
                        return;
                    }
                    if (HitButton(mx, my, 16, btnY, 13)) {
                        FreeDiskObject(dobj);
                        return;
                    }
                }
                int cy = (my - originY_) / charH_;
                if (cy >= listTop && cy < listTop + listRows) {
                    int clicked = scroll + (cy - listTop);
                    if (clicked >= 0 && clicked < totalRows()) {
                        bool same = (clicked == sel);
                        sel = clicked;
                        if (same && !readOnly) editSelected();
                        else draw();
                    }
                }
            } else if (cls == IDCMP_RAWKEY && !(code & IECODE_UP_PREFIX)) {
                if (code == RAW_ESC || code == RAW_F10) {
                    if (!modified || PromptConfirm("Icon Editor", "Discard unsaved changes?")) {
                        FreeDiskObject(dobj);
                        return;
                    }
                    draw();
                } else if (code == RAW_F3) {
                    FreeDiskObject(dobj);
                    RunViewerLoop(path);
                    return;
                } else if (code == RAW_F2 && !readOnly) {
                    saveIcon();
                } else if (code == RAW_UP && sel > 0) {
                    --sel;
                    draw();
                } else if (code == RAW_DOWN && sel + 1 < totalRows()) {
                    ++sel;
                    draw();
                } else if ((code == RAW_LEFT || code == RAW_RIGHT) && sel == 0 && !readOnly) {
                    static const UBYTE kTypes[] = { WBDISK, WBDRAWER, WBTOOL, WBPROJECT, WBGARBAGE };
                    int cur = 2;
                    for (int i = 0; i < 5; ++i) {
                        if (kTypes[i] == iconType) { cur = i; break; }
                    }
                    cur = (code == RAW_RIGHT) ? ((cur + 1) % 5) : ((cur + 4) % 5);
                    iconType = kTypes[cur];
                    modified = true;
                    draw();
                } else if ((code == RAW_RETURN || code == RAW_ENTER) && !readOnly) {
                    editSelected();
                } else if (code == RAW_DEL && !readOnly) {
                    delToolType();
                } else if (hasCh && !readOnly) {
                    char lc = ToLowerChar(ch);
                    if (lc == 'a') addToolType();
                    else if (lc == 'd') delToolType();
                }
            }
        }
    }
}

void AmigaUI::Run(AppState& app) {
    app.running = true;
    RenderAll(app);

    while (app.running) {
        WaitPort(window_->UserPort);
        bool dirty = false;
        struct IntuiMessage* msg;

        while ((msg = reinterpret_cast<struct IntuiMessage*>(GetMsg(window_->UserPort))) != nullptr) {
            ULONG cls = msg->Class;
            UWORD code = msg->Code;
            UWORD qual = msg->Qualifier;
            WORD mx = msg->MouseX;
            WORD my = msg->MouseY;
            ULONG sec = msg->Seconds;
            ULONG micro = msg->Micros;
            char ch = 0;
            bool hasCh = (cls == IDCMP_RAWKEY) ? TranslateKey(msg, ch) : false;
            ReplyMsg(reinterpret_cast<struct Message*>(msg));

            if (cls == IDCMP_CLOSEWINDOW) {
                app.running = false;
                break;
            } else if (cls == IDCMP_NEWSIZE) {
                int innerW = window_->Width - window_->BorderLeft - window_->BorderRight;
                int innerH = window_->Height - window_->BorderTop - window_->BorderBottom;
                cols_ = Clamp(innerW / 8, 40, 80);
                rows_ = Max(12, innerH / charH_);
                listRows_ = rows_ - 7;
                originX_ = window_->BorderLeft;
                originY_ = window_->BorderTop;
                SetAPen(rp_, MapPen(PEN_BG_BAR));
                RectFill(rp_, originX_, originY_,
                         window_->Width - window_->BorderRight - 1,
                         window_->Height - window_->BorderBottom - 1);
                fullRedraw_ = true;
                dirty = true;
            } else if (cls == IDCMP_MENUPICK) {
                UWORD menuNumber = code;
                while (menuNumber != MENUNULL && app.running) {
                    struct MenuItem* item = ItemAddress(menuStrip_, menuNumber);
                    if (!item) break;
                    int cat = MENUNUM(menuNumber);
                    int itm = ITEMNUM(menuNumber);
                    ExecuteMenuAction(app, cat, itm);
                    dirty = true;
                    menuNumber = item->NextSelect;
                }
            } else if (cls == IDCMP_ACTIVEWINDOW) {
                dirty = true;
            } else if (cls == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) {
                int cx = (mx - originX_) / 8;
                int cy = (my - originY_) / charH_;
                if (cx < 0 || cy < 0 || cx >= cols_ || cy >= rows_) continue;
                if (cy == 0) {
                    int cat = (cx < 8) ? 0 : (cx < 15) ? 1 : (cx < 25) ? 2 : (cx < 35) ? 3 : 4;
                    ActionTopMenu(app, cat);
                    dirty = true;
                } else if (cy == 1) {
                    int pIdx = (cx < 40) ? 0 : 1;
                    ActionDriveSelect(app, pIdx);
                    dirty = true;
                } else if (cy == rows_ - 1) {
                    int btn = Clamp(cx / 8, 0, 9);
                    switch (btn) {
                        case 0: ActionHelp(); break;
                        case 1: ActionUserMenu(app); break;
                        case 2: ActionView(app); break;
                        case 3: ActionEdit(app); break;
                        case 4: ActionCopy(app); break;
                        case 5: ActionMoveOrRename(app, (qual & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT)) != 0); break;
                        case 6: ActionMkDir(app); break;
                        case 7: ActionDelete(app); break;
                        case 8: ActionTopMenu(app, 0); break;
                        case 9:
                            if (PromptConfirm("Quit", "Exit mcx Amiga?")) app.running = false;
                            break;
                    }
                    dirty = true;
                } else if (cy >= 3 && cy < 3 + listRows_) {
                    int pIdx = (cx < 40) ? 0 : 1;
                    app.activePanel = pIdx;
                    PanelState& p = app.panels[pIdx];
                    int rowIdx = p.briefMode
                                     ? (p.scroll + ((cx >= (pIdx == 0 ? 20 : 60)) ? 1 : 0) * listRows_ + (cy - 3))
                                     : (p.scroll + (cy - 3));
                    if (rowIdx >= 0 && rowIdx < static_cast<int>(p.entries.Size())) {
                        bool dbl = (lastClickPanel_ == pIdx && lastClickRow_ == rowIdx &&
                                    DoubleClick(lastClickSec_, lastClickMicro_, sec, micro));
                        p.cursor = rowIdx;
                        lastClickSec_ = sec;
                        lastClickMicro_ = micro;
                        lastClickRow_ = rowIdx;
                        lastClickPanel_ = pIdx;
                        if (dbl) ActivateEntry(app);
                    }
                    dirty = true;
                }
            } else if (cls == IDCMP_RAWKEY && !(code & IECODE_UP_PREFIX)) {
                bool ctrl = (qual & IEQUALIFIER_CONTROL) != 0;
                bool shift = (qual & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT)) != 0;
                bool alt = (qual & (IEQUALIFIER_LALT | IEQUALIFIER_RALT)) != 0;
                bool rAmiga = (qual & IEQUALIFIER_RCOMMAND) != 0;
                PanelState& act = app.Active();
                app.statusMsg[0] = '\0';

                // Midnight Commander style Esc + digit -> F1..F10
                if (escPrefix_) {
                    if (code >= 0x60 && code <= 0x67) {
                        continue; // Keep Esc prefix active while modifier is pressed
                    }
                    ULONG dtSec = (sec >= escSec_) ? (sec - escSec_) : 0;
                    bool withinWindow = (dtSec < 2) &&
                        ((dtSec == 0) || (micro <= escMicro_));
                    escPrefix_ = false;
                    if (withinWindow && code == RAW_ESC) {
                        continue; // Double Esc cancels prefix
                    }
                    if (withinWindow && hasCh && ch >= '0' && ch <= '9') {
                        static const UWORD kFKeys[10] = {
                            RAW_F10, RAW_F1, RAW_F2, RAW_F3, RAW_F4,
                            RAW_F5,  RAW_F6, RAW_F7, RAW_F8, RAW_F9
                        };
                        code = kFKeys[ch - '0'];
                        hasCh = false;
                    }
                } else if (code == RAW_ESC && !ctrl) {
                    escPrefix_ = true;
                    escSec_ = sec;
                    escMicro_ = micro;
                    continue;
                }

                // Right Amiga + X -> Attributes (HSPARWED)
                if (rAmiga && hasCh && ToLowerChar(ch) == 'x') {
                    ActionAttributes(app);
                    dirty = true;
                    continue;
                }

                // Alt shortcuts (Classic MC)
                if (alt && !ctrl) {
                    if (code == RAW_F1) { ActionDriveSelect(app, 0); dirty = true; continue; }
                    if (code == RAW_F2) { ActionDriveSelect(app, 1); dirty = true; continue; }
                    if (code == RAW_F9) { ActionUnpackArchive(app); dirty = true; continue; }
                    if (code == RAW_RETURN || code == RAW_ENTER) {
                        const FileEntry* fe = act.CurrentEntry();
                        if (fe && !fe->isParent && !fe->isVolume) {
                            size_t flen = strlen(fe->name);
                            if (app.cmdCursor > 0 && app.commandLine[app.cmdCursor - 1] != ' ' &&
                                app.cmdCursor + 1 < static_cast<int>(sizeof(app.commandLine))) {
                                app.commandLine[app.cmdCursor++] = ' ';
                            }
                            if (app.cmdCursor + flen + 1 < sizeof(app.commandLine)) {
                                strcat(app.commandLine, fe->name);
                                app.cmdCursor = static_cast<int>(strlen(app.commandLine));
                            }
                            dirty = true;
                        }
                        continue;
                    }
                    if (hasCh) {
                        char lc = ToLowerChar(ch);
                        if (lc == '.') {
                            act.hideInfoFiles = !act.hideInfoFiles;
                            RefreshPanel(app, app.activePanel);
                            snprintf(app.statusMsg, sizeof(app.statusMsg),
                                     act.hideInfoFiles ? "Hiding .info files" : "Showing .info files");
                            dirty = true;
                            continue;
                        } else if (lc == 't') {
                            act.briefMode = !act.briefMode;
                            fullRedraw_ = true;
                            dirty = true;
                            continue;
                        } else if (lc == 'i') {
                            ActionSyncPanes(app);
                            dirty = true;
                            continue;
                        } else if (lc == 'o') {
                            const FileEntry* fe = act.CurrentEntry();
                            if (fe && fe->isDir && !fe->isParent && !fe->isVolume) {
                                char full[512];
                                fs::JoinPath(act.path, fe->name, full, sizeof(full));
                                app.Inactive().ftpActive = false;
                                SafeCopy(app.Inactive().path, sizeof(app.Inactive().path), full);
                                app.Inactive().cursor = 0;
                            } else {
                                ActionSyncPanes(app);
                            }
                            RefreshPanel(app, 1 - app.activePanel);
                            dirty = true;
                            continue;
                        }
                    }
                }

                if (ctrl && hasCh) {
                    char lc = ToLowerChar(ch);
                    if (ch == '+' || ch == '=') { ActionSelectMask(app, true); dirty = true; }
                    else if (ch == '-') { ActionSelectMask(app, false); dirty = true; }
                    else if (ch == '*') { ActionInvertSelection(app); dirty = true; }
                    else if (lc == 't') {
                        FileEntry* fe = act.CurrentEntryMut();
                        if (fe && !fe->isParent && !fe->isVolume) fe->selected = !fe->selected;
                        if (act.cursor + 1 < static_cast<int>(act.entries.Size())) ++act.cursor;
                        dirty = true;
                    } else if (lc == 's') {
                        ActionQuickSearch(app);
                        dirty = true;
                    } else if (lc == 'p') {
                        if (app.cmdHistCount > 0) {
                            if (app.cmdHistPos > 0) --app.cmdHistPos;
                            SafeCopy(app.commandLine, sizeof(app.commandLine), app.cmdHistory[app.cmdHistPos]);
                            app.cmdCursor = static_cast<int>(strlen(app.commandLine));
                            dirty = true;
                        }
                    } else if (lc == 'n') {
                        if (app.cmdHistCount > 0) {
                            if (app.cmdHistPos + 1 < app.cmdHistCount) {
                                ++app.cmdHistPos;
                                SafeCopy(app.commandLine, sizeof(app.commandLine), app.cmdHistory[app.cmdHistPos]);
                            } else {
                                app.cmdHistPos = app.cmdHistCount;
                                app.commandLine[0] = '\0';
                            }
                            app.cmdCursor = static_cast<int>(strlen(app.commandLine));
                            dirty = true;
                        }
                    } else if (lc == 'd') { ActionHotlist(app); dirty = true; }
                    else if (lc == 'i') {
                        app.Inactive().viewMode = (app.Inactive().viewMode == PanelViewMode::Info)
                                                      ? PanelViewMode::Normal : PanelViewMode::Info;
                        dirty = true;
                    } else if (lc == 'q') {
                        app.Inactive().viewMode = (app.Inactive().viewMode == PanelViewMode::QuickView)
                                                      ? PanelViewMode::Normal : PanelViewMode::QuickView;
                        quickViewPath_[0] = '\0';
                        dirty = true;
                    } else if (lc == 'u') {
                        char p0[512], p1[512];
                        SafeCopy(p0, sizeof(p0), app.panels[0].path);
                        SafeCopy(p1, sizeof(p1), app.panels[1].path);
                        SafeCopy(app.panels[0].path, sizeof(app.panels[0].path), p1);
                        SafeCopy(app.panels[1].path, sizeof(app.panels[1].path), p0);
                        RefreshPanel(app, 0);
                        RefreshPanel(app, 1);
                        dirty = true;
                    } else if (lc == 'o') {
                        fs::OpenAmigaShell(act.path);
                        dirty = true;
                    } else if (lc == 'r') {
                        RefreshPanel(app, 0);
                        RefreshPanel(app, 1);
                        dirty = true;
                    } else if (lc == 'f') {
                        ActionSearch(app);
                        dirty = true;
                    } else if (lc == 'k') {
                        ActionConnectFtp(app);
                        dirty = true;
                    }
                    continue;
                }

                switch (code) {
                    case RAW_TAB:
                        app.activePanel = 1 - app.activePanel;
                        dirty = true;
                        break;
                    case RAW_UP:
                        if (act.cursor > 0) { --act.cursor; dirty = true; }
                        break;
                    case RAW_DOWN:
                        if (act.cursor + 1 < static_cast<int>(act.entries.Size())) { ++act.cursor; dirty = true; }
                        break;
                    case RAW_LEFT:
                        if (act.cursor > 0) { act.cursor = Max(0, act.cursor - listRows_); dirty = true; }
                        break;
                    case RAW_RIGHT:
                        if (!act.entries.Empty()) {
                            act.cursor = Min(static_cast<int>(act.entries.Size()) - 1, act.cursor + listRows_);
                            dirty = true;
                        }
                        break;
                    case RAW_RETURN:
                    case RAW_ENTER:
                        if (app.commandLine[0]) {
                            FtpConfig ftpCfg;
                            const char* cmdArg = app.commandLine;
                            if (strncmp(cmdArg, "cd ", 3) == 0 && ftp::ParseUri(cmdArg + 3, ftpCfg)) {
                                if (!act.ftpActive) SafeCopy(act.ftpReturnPath, sizeof(act.ftpReturnPath), act.path);
                                act.ftpActive = true;
                                SafeCopy(act.ftpHost, sizeof(act.ftpHost), ftpCfg.host);
                                act.ftpPort = ftpCfg.port;
                                SafeCopy(act.ftpUser, sizeof(act.ftpUser), ftpCfg.user);
                                SafeCopy(act.ftpPass, sizeof(act.ftpPass), ftpCfg.pass);
                                SafeCopy(act.ftpPath, sizeof(act.ftpPath), ftpCfg.path);
                                act.cursor = 0;
                                app.commandLine[0] = '\0';
                                app.cmdCursor = 0;
                                RefreshPanel(app, app.activePanel);
                                dirty = true;
                                break;
                            }
                            app.AddCmdHistory(app.commandLine);
                            char err[128];
                            if (!fs::RunAmigaCommand(app.commandLine, act.path, err, sizeof(err))) {
                                SafeCopy(app.statusMsg, sizeof(app.statusMsg), err);
                            }
                            app.commandLine[0] = '\0';
                            app.cmdCursor = 0;
                            RefreshPanel(app, 0);
                            RefreshPanel(app, 1);
                        } else {
                            ActivateEntry(app);
                        }
                        dirty = true;
                        break;
                    case RAW_BACKSPACE:
                        if (app.cmdCursor > 0) {
                            app.commandLine[--app.cmdCursor] = '\0';
                        } else {
                            char parent[512];
                            fs::ParentPath(act.path, parent, sizeof(parent));
                            SafeCopy(act.path, sizeof(act.path), parent);
                            act.cursor = 0;
                            RefreshPanel(app, app.activePanel);
                        }
                        dirty = true;
                        break;
                    case RAW_SPACE: {
                        if (ctrl) {
                            ActionToggleDiskUsage(app);
                            dirty = true;
                            break;
                        }
                        FileEntry* fe = act.CurrentEntryMut();
                        if (fe && !fe->isParent && !fe->isVolume) {
                            fe->selected = !fe->selected;
                            if (fe->isDir && !fe->sizeCalculated) {
                                char full[512];
                                fs::JoinPath(act.path, fe->name, full, sizeof(full));
                                uint32_t bytes = 0, fc = 0, dc = 0;
                                fs::CalculateDirSize(full, bytes, fc, dc);
                                fe->size = bytes;
                                fe->sizeCalculated = true;
                            }
                        }
                        if (act.cursor + 1 < static_cast<int>(act.entries.Size())) {
                            ++act.cursor;
                        }
                        dirty = true;
                        break;
                    }
                    case RAW_DEL:
                        ActionDelete(app);
                        dirty = true;
                        break;
                    case RAW_F1:
                    case RAW_HELP:
                        ActionHelp();
                        dirty = true;
                        break;
                    case RAW_F2:
                        ActionUserMenu(app);
                        dirty = true;
                        break;
                    case RAW_F3:
                        ActionView(app);
                        dirty = true;
                        break;
                    case RAW_F4:
                        ActionEdit(app, shift);
                        dirty = true;
                        break;
                    case RAW_F5:
                        ActionCopy(app);
                        dirty = true;
                        break;
                    case RAW_F6:
                        ActionMoveOrRename(app, shift);
                        dirty = true;
                        break;
                    case RAW_F7:
                        ActionMkDir(app);
                        dirty = true;
                        break;
                    case RAW_F8:
                        ActionDelete(app);
                        dirty = true;
                        break;
                    case RAW_F9:
                        ActionTopMenu(app, 0);
                        dirty = true;
                        break;
                    case RAW_F10:
                        if (PromptConfirm("Quit", "Exit mcx Amiga?")) app.running = false;
                        dirty = true;
                        break;
                    default:
                        if (hasCh) {
                            if (ch == '+' && !app.commandLine[0]) { ActionSelectMask(app, true); dirty = true; }
                            else if (ch == '-' && !app.commandLine[0]) { ActionSelectMask(app, false); dirty = true; }
                            else if (ch == '*' && !app.commandLine[0]) { ActionInvertSelection(app); dirty = true; }
                            else if (ch == '/' && !app.commandLine[0]) { ActionQuickSearch(app); dirty = true; }
                            else if (ch >= 32 && ch < 127 && app.cmdCursor + 1 < static_cast<int>(sizeof(app.commandLine))) {
                                app.commandLine[app.cmdCursor++] = ch;
                                app.commandLine[app.cmdCursor] = '\0';
                                dirty = true;
                            }
                        }
                        break;
                }
            }
        }

        if (dirty && app.running) {
            RenderAll(app);
        }
    }
}

} // namespace ui
} // namespace mcx
