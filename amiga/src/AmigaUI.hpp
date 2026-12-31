#pragma once

#include "Models.hpp"
#include "Tools.hpp"

namespace mcx {
namespace ui {

// 16-color Monokai + MC palette indices
enum Pen : UBYTE {
    PEN_BG_BAR      = 0,  // #1E1F1C Monokai dark bar
    PEN_PANEL_ACT   = 1,  // #0E358A MC vivid blue
    PEN_PANEL_INACT = 2,  // #121E36 Muted navy
    PEN_CURSOR      = 3,  // #22989C Teal cursor & active path
    PEN_WHITE       = 4,  // #E8F0FA Crisp white
    PEN_YELLOW      = 5,  // #F5E86B Monokai yellow (headers, marked)
    PEN_CYAN        = 6,  // #66D9EF Monokai cyan (active border, accents)
    PEN_RED         = 7,  // #F92672 Monokai pink/red
    PEN_GREEN       = 8,  // #A6E22E Monokai green (executables)
    PEN_ORANGE      = 9,  // #FD971F Monokai orange (archives)
    PEN_PURPLE      = 10, // #AE81FF Monokai purple
    PEN_MUTED       = 11, // #90A6C2 Muted text
    PEN_POPUP       = 12, // #2D2E27 Modal background
    PEN_BTN         = 13, // #383830 Elevated button
    PEN_BORDER      = 14, // #49483E Subtle border
    PEN_GRID        = 15  // #6B9CE2 Active grid border
};

class AmigaUI {
public:
    AmigaUI();
    ~AmigaUI();

    bool Init(AppState& app, bool wbMode = false);
    void Shutdown();
    void Run(AppState& app);

private:
    struct Screen* screen_;
    struct Window* window_;
    struct RastPort* rp_;
    struct TextFont* font_;
    bool wbMode_;
    int originX_;
    int originY_;
    UWORD wbPens_[4]; // [0]=bg, [1]=text/shadow, [2]=shine/white, [3]=fill/blue
    APTR visualInfo_;
    struct Menu* menuStrip_;

    int cols_;     // 80
    int rows_;     // 31 (PAL LACE 8x16) or 24 (NTSC LACE 8x16)
    int listRows_; // rows_ - 7
    int charH_;    // 16 or 8
    int baseline_; // 12 or 6
    bool customFont_;
    uint8_t* chipFontData_;
    uint16_t* fontLocData_;
    bool fullRedraw_;
    int lastActivePanel_;
    int lastCursor_[2];
    int lastScroll_[2];

    ULONG lastClickSec_;
    ULONG lastClickMicro_;
    int lastClickRow_;
    int lastClickPanel_;
    bool escPrefix_;
    ULONG escSec_;
    ULONG escMicro_;

    tools::ViewerState viewer_;
    tools::EditorState editor_;
    char quickViewPath_[512];

    // Drawing primitives (character grid 8x8)
    UBYTE MapPen(UBYTE pen) const;
    void MapColorPair(UBYTE fg, UBYTE bg, UBYTE& outFg, UBYTE& outBg) const;
    void FillRectChars(int cx, int cy, int cw, int ch, UBYTE pen);
    void DrawTextAt(int cx, int cy, const char* text, int maxChars, UBYTE fg, UBYTE bg);
    void DrawSyntaxLine(int cx, int cy, const char* text, int maxChars, UBYTE bg);
    void DrawBorderOnly(int cx, int cy, int cw, int ch, UBYTE borderPen);
    void DrawBox(int cx, int cy, int cw, int ch, UBYTE borderPen, UBYTE fillPen, const char* title = nullptr);
    void DrawButton(int cx, int cy, int cw, const char* label, bool highlighted = false, bool pressed = false);
    bool HitButton(WORD mx, WORD my, int cx, int cy, int cw) const;

    // Main UI rendering
    void RenderAll(AppState& app);
    void RenderPanelRow(const AppState& app, int panelIdx, int row);
    void RenderTopBar(const AppState& app);
    void RenderPanel(AppState& app, int panelIdx);
    void RenderInfoSubpanel(const AppState& app, int cx, int cw);
    void RenderQuickViewBox(AppState& app, int cx, int cw);
    void RenderStatusAndCmd(const AppState& app);
    void RenderFKeyBar();

    // Key translation
    bool TranslateKey(const struct IntuiMessage* msg, char& outChar);

    // Modals & Interactive tools
    bool PromptInput(const char* title, const char* label, char* buf, int bufSize);
    bool PromptConfirm(const char* title, const char* msg1, const char* msg2 = nullptr);
    void ShowMessage(const char* title, const char* msg1, const char* msg2 = nullptr);
    int ShowMenuModal(const char* title, const char* const* items, int count, int initialIdx = 0);

    // Actions
    void RefreshPanel(AppState& app, int idx);
    void ActivateEntry(AppState& app);
    void ActionHelp();
    void ActionUserMenu(AppState& app);
    void ActionView(AppState& app);
    void ActionEdit(AppState& app, bool createNew = false);
    void ActionToggleDiskUsage(AppState& app);
    void ActionConnectFtp(AppState& app);
    void ActionCompareDirs(AppState& app);
    void ActionChecksums(AppState& app);
    void ActionPackLha(AppState& app);
    void ActionUnpackArchive(AppState& app);
    void ActionSyncPanes(AppState& app);
    void ActionDriveSelect(AppState& app, int panelIdx);
    void ActionQuickSearch(AppState& app);
    void ActionAssign(AppState& app);
    void ActionCopy(AppState& app);
    void ActionMoveOrRename(AppState& app, bool renameOnly);
    void ActionMkDir(AppState& app);
    void ActionDelete(AppState& app);
    void ActionTopMenu(AppState& app, int initialMenu = 0);
    void ExecuteMenuAction(AppState& app, int cat, int item);
    void ActionSearch(AppState& app);
    void ActionMultiRename(AppState& app);
    void ActionAttributes(AppState& app);
    void ActionHotlist(AppState& app);
    void ActionSelectMask(AppState& app, bool select);
    void ActionInvertSelection(AppState& app);

    void RunViewerLoop(const char* path);
    void RunEditorLoop(const char* path);
    void RunIconEditorLoop(const char* path, bool readOnly);
    void RunModViewerLoop(const char* path);
    void RunIlbmViewerLoop(const char* path);
};

} // namespace ui
} // namespace mcx
