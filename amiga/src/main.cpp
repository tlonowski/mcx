#include "AmigaUI.hpp"
#include "AmigaFS.hpp"

// Ensure sufficient stack even when launched from Workbench or 4KB CLI
unsigned long __stack = 32768;

struct IntuitionBase* IntuitionBase = nullptr;
struct GfxBase* GfxBase = nullptr;
struct Library* KeymapBase = nullptr;
struct Library* GadToolsBase = nullptr;
struct Library* IconBase = nullptr;

static bool OpenLibraries() {
    IntuitionBase = reinterpret_cast<struct IntuitionBase*>(OpenLibrary("intuition.library", 37));
    if (!IntuitionBase) return false;

    GfxBase = reinterpret_cast<struct GfxBase*>(OpenLibrary("graphics.library", 37));
    if (!GfxBase) {
        CloseLibrary(reinterpret_cast<struct Library*>(IntuitionBase));
        IntuitionBase = nullptr;
        return false;
    }

    KeymapBase = OpenLibrary("keymap.library", 37);
    if (!KeymapBase) {
        CloseLibrary(reinterpret_cast<struct Library*>(GfxBase));
        CloseLibrary(reinterpret_cast<struct Library*>(IntuitionBase));
        GfxBase = nullptr;
        IntuitionBase = nullptr;
        return false;
    }

    GadToolsBase = OpenLibrary("gadtools.library", 37);
    IconBase = OpenLibrary("icon.library", 37);
    return true;
}

static void CloseLibraries() {
    if (IconBase) { CloseLibrary(IconBase); IconBase = nullptr; }
    if (GadToolsBase) { CloseLibrary(GadToolsBase); GadToolsBase = nullptr; }
    if (KeymapBase) { CloseLibrary(KeymapBase); KeymapBase = nullptr; }
    if (GfxBase) { CloseLibrary(reinterpret_cast<struct Library*>(GfxBase)); GfxBase = nullptr; }
    if (IntuitionBase) { CloseLibrary(reinterpret_cast<struct Library*>(IntuitionBase)); IntuitionBase = nullptr; }
}

static bool CheckWbToolTypes(int argc, char** argv) {
    if (argc > 0) {
        for (int i = 1; i < argc; ++i) {
            if (!argv[i]) continue;
            if (mcx::StrCaseCmp(argv[i], "-wb") == 0 ||
                mcx::StrCaseCmp(argv[i], "--wb") == 0 ||
                mcx::StrCaseCmp(argv[i], "-workbench") == 0 ||
                mcx::StrCaseCmp(argv[i], "WB") == 0 ||
                mcx::StrCaseCmp(argv[i], "WORKBENCH") == 0) {
                return true;
            }
        }
        return false;
    }

    if (!IconBase || !argv) return false;
    struct WBStartup* wb = reinterpret_cast<struct WBStartup*>(argv);
    for (LONG i = 0; i < wb->sm_NumArgs; ++i) {
        BPTR oldDir = CurrentDir(wb->sm_ArgList[i].wa_Lock);
        const char* name = reinterpret_cast<const char*>(wb->sm_ArgList[i].wa_Name);
        if (name && *name) {
            struct DiskObject* dobj = GetDiskObject(const_cast<STRPTR>(name));
            if (dobj) {
                bool found = false;
                if (dobj->do_ToolTypes) {
                    if (FindToolType(dobj->do_ToolTypes, const_cast<STRPTR>("WORKBENCH"))) {
                        found = true;
                    } else {
                        UBYTE* mode = FindToolType(dobj->do_ToolTypes, const_cast<STRPTR>("MODE"));
                        if (mode && (mcx::StrCaseCmp(reinterpret_cast<const char*>(mode), "WB") == 0 ||
                                     mcx::StrCaseCmp(reinterpret_cast<const char*>(mode), "WORKBENCH") == 0)) {
                            found = true;
                        }
                    }
                }
                FreeDiskObject(dobj);
                if (found) {
                    CurrentDir(oldDir);
                    return true;
                }
            }
        }
        CurrentDir(oldDir);
    }
    return false;
}

int main(int argc, char** argv) {
    if (!OpenLibraries()) {
        return 20;
    }

    bool wbMode = CheckWbToolTypes(argc, argv);

    mcx::AppState* app = new (std::nothrow) mcx::AppState();
    mcx::ui::AmigaUI* ui = new (std::nothrow) mcx::ui::AmigaUI();
    if (!app || !ui) {
        delete ui;
        delete app;
        CloseLibraries();
        return 20;
    }

    memset(app, 0, sizeof(mcx::AppState));
    app->panels[0].Init("SYS:");
    app->panels[1].Init("RAM:");
    app->activePanel = 0;
    app->commandLine[0] = '\0';
    app->cmdCursor = 0;
    app->statusMsg[0] = '\0';
    app->running = false;
    mcx::fs::LoadPrefs(*app);

    // Load persistent hotlist from ENVARC:mcx.hotlist or fall back to defaults
    app->hotlistCount = 0;
    BPTR hfh = Open("ENVARC:mcx.hotlist", MODE_OLDFILE);
    if (hfh) {
        char line[256];
        while (app->hotlistCount < mcx::AppState::kMaxHotlist &&
               FGets(hfh, line, sizeof(line)) != nullptr) {
            size_t len = strlen(line);
            while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
                line[--len] = '\0';
            }
            if (len > 0) {
                mcx::SafeCopy(app->hotlist[app->hotlistCount++], 256, line);
            }
        }
        Close(hfh);
    }
    if (app->hotlistCount == 0) {
        static const char* const kDefaults[] = {
            "SYS:", "RAM:", "DF0:", "DF1:", "DH0:", "S:", "C:", "LIBS:"
        };
        app->hotlistCount = 8;
        for (int i = 0; i < app->hotlistCount; ++i) {
            mcx::SafeCopy(app->hotlist[i], sizeof(app->hotlist[i]), kDefaults[i]);
        }
    }

    if (ui->Init(*app, wbMode)) {
        ui->Run(*app);
        ui->Shutdown();
    }

    delete ui;
    delete app;
    CloseLibraries();
    return 0;
}
