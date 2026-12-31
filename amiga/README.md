# mcx Amiga (`AmigaOS 2.04+ / 3.x`)

Natywny, dwupanelowy menedżer plików dla Amigi (`68000+`, Kickstart 2.04+/3.1) napisany w **C++17** (`m68k-amigaos-g++` / `-noixemul`), inspirowany **Midnight Commanderem** i **Total Commanderem**.

> Wersja macOS projektu znajduje się w katalogu głównym repozytorium ([`../README.md`](../README.md)).

## Dwa tryby uruchomienia

1. **Własny ekran 16-kolorowy (`mcx`)** — domyślny tryb pełnoekranowy (`640×480` VGA Productivity na AGA/RTG lub `640×512` PAL / `640×400` NTSC) z paletą **Monokai + MC**, osadzoną czcionką terminalową `mcxterm.font` (`8×12`) i rozwijanym górnym menu reagującym na ruch myszy.
2. **Okno na Workbenchu (`mcx -wb` / `mcx_wb.info`)** — osobna ikonka Projektu z ToolType `WORKBENCH` (lub flaga `-wb` / `--wb` / `WORKBENCH` z CLI). Otwiera przesuwane i skalowalne okno bezpośrednio na ekranie Workbencha z natywnym menu `gadtools.library` pod prawym przyciskiem myszy i dopasowaniem kontrastu do palety WB.

## Główne funkcje

- **System plików AmigaDOS**: nawigacja po wolumenach i przypisaniach (`<Volumes & Assigns>`), bity ochrony `HSPARWED`, klikalne okno `Attributes` pod `RAmiga+X`, szybkie `Assign` z bieżącego katalogu, uruchamianie programów i skryptów z bitem `S` (`Execute`), klikalne przyciski 3D w oknach dialogowych oraz pytania o nadpisanie przy `Copy`/`Move`/`Rename`.
- **VFS dla `.lha` / `.lzh` i pakowanie**: wejście przez `Enter` do środka archiwum `.lha`, podgląd pliku z wnętrza oraz kopiowanie `F5` wybranych plików/katalogów na zewnątrz; pakowanie do `.lha` (`lha -r a`) i rozpakowywanie `.lha`/`.lzx` (`Alt+F9`).
- **Klient FTP (AmiTCP / `bsdsocket.library`)**: przeglądanie zdalnych serwerów przez `Ctrl+K` lub `cd ftp://user:haslo@host/sciezka` oraz transfer `F5` między Amigą a serwerem.
- **Podgląd formatów AmigaOS (`F3` / `Ctrl+Q` / `F4`)**:
  - **Pliki `.info`**: podgląd grafiki ikony (`DrawImage`), wymiarów i metadanych oraz pełny edytor (`F4`) typu (`Disk`/`Drawer`/`Tool`/`Project`/`Trashcan`), `Stack Size`, `Default Tool` i `ToolTypes` przez `icon.library`.
  - **Moduły ProTracker (`.mod` / `mod.*`)**: tytuł, format (`M.K.`, `4CHN`, `6CHN`, `8CHN`), długość songu i przewijana tabela 31 sampli z rozmiarami.
  - **Obrazy `IFF ILBM` (`.iff` / `.ilbm` / `.lbm`)**: odczyt `BMHD` (rozdzielczość, bitplany, kolory, kompresja) i szybkie otwarcie w `SYS:Utilities/MultiView`.
  - **Lister (`F3`) i Edytor (`F4`)**: kolorowanie składni, tryb HEX (`H`/`F4`), zawijanie (`W`), skok do linii/offsetu (`G`/`F5`), szukanie (`/` / `F7`) i szybka edycja `S:Startup-Sequence` / `S:User-Startup` z `F2`.
- **Zapisywana konfiguracja**: Hotlist w `ENVARC:mcx.hotlist` (`Ctrl+D`) oraz ustawienia paneli (`Brief`, ukrywanie `.info`, sortowanie, ścieżki) w `ENVARC:mcx.prefs`.

## Skróty klawiszowe

- `F1`..`F10` lub klasyczne `Esc` + `1`..`9`, `0`
- `Space` / `Ctrl+T` — zaznacz i przejdź w dół; `Ctrl++` / `Ctrl+-` / `Ctrl+*` — maska i odwrócenie wyboru
- `Ctrl+S` / `/` — szybkie szukanie w panelu; `Ctrl+F` — szukanie plików i treści
- `Alt+F1` / `Alt+F2` (lub kliknięcie paska ścieżki) — wybór napędu/wolumenu
- `Alt+.` — ukryj/pokaż pliki `.info`; `Alt+T` — tryb dwukolumnowy (`Brief`)
- `Alt+I` / `Alt+O` — `Target = Source` / otwórz katalog w drugim panelu
- `Alt+Enter` / `Ctrl+P` / `Ctrl+N` — wklej nazwę do `MCX:>` i historia komend
- `RAmiga+X` — klikalne atrybuty `HSPARWED`
- `Ctrl+Space` (`ncdu`), `Ctrl+Q` (`QuickView`), `Ctrl+I` (`Info`), `Ctrl+K` (`FTP`), `Ctrl+O` (`AmigaShell`), `Ctrl+U` (zamiana paneli)

## Kompilacja i obrazy dyskietek ADF

Wymagany cross-kompilator `m68k-amigaos-g++` (`~/opt/amiga`) oraz `xdftool` (`amiga/.venv`):

```zsh
cd amiga
make adf
```

Polecenie buduje binarkę `build/mcx`, generuje ikony (`mcx.info`, `mcx_wb.info`, `README.txt.info`) i tworzy bootowalny obraz `build/mcx_amiga.adf` (kopiowany też do `/Users/tomasz/AmigaEmu/Floppies/Tools/`).
