# mcx

**mcx** (`v1.0.0.29`) to szybki, dwupanelowy menedżer plików dla macOS napisany w **C++20** z akcelerowanym przez **Metal** interfejsem **Dear ImGui**, łączący klasyczny układ **Total Commandera** i **Midnight Commandera** z paletą **Monokai**.

## Download / Pobierz

**[⬇ Download the latest macOS DMG / Pobierz DMG](https://github.com/tlonowski/mcx/releases/latest)** · [All releases](https://github.com/tlonowski/mcx/releases) · [Report an issue](https://github.com/tlonowski/mcx/issues/new)

> This README describes the current source tree. The downloadable release may be older than the source version shown above; check the version in Releases before downloading.
>
> Ten README opisuje aktualny kod źródłowy. Wersja gotowego DMG może być starsza od wersji podanej powyżej.

## English overview

**mcx** is a native dual-pane file manager for macOS, built in C++20 with a Metal-accelerated Dear ImGui interface. It combines the familiar Total Commander and Midnight Commander workflow with a Monokai theme.

- Tabbed dual panels with drag-and-drop, background copying and transfer queue.
- Remote connections via SSH/SFTP, FTP, TFTP and SMB.
- Virtual filesystem for ZIP, 7z, TAR, LHA and Amiga ADF/ADZ archives; packing and extraction.
- Interactive zsh terminal, text/hex/image viewer, syntax-highlighted editor and Quick View.
- File search, multi-rename, folder comparison, checksums and Polish/English/German localization.

To get started, download the DMG, open it and copy the app to Applications. See the release notes for the available build. The current Xcode project specifies a macOS deployment target of 26.6.2; compatibility with older systems is not established by this README.

**Related projects:** [MCX Amiga](https://github.com/tlonowski/mcx-amiga) ([bootable ADF](https://github.com/tlonowski/mcx-amiga/releases/latest/download/mcx_amiga.adf)) · [Ami the Emu](https://github.com/tlonowski/amiga-emu).

---

## Główne funkcje

- **Dwa panele plików z kartami** (`⌘T`, `⌘W`, `Ctrl+Tab`), przeciąganym podziałem, Drag & Drop z Findera i między panelami, trwałym zapisem szerokości kolumn (`~/.config/mcx/layout.ini`), automatycznym skracaniem rozmiaru (`k`/`M`/`G`/`T`) przy zwężaniu kolumny, podpowiedziami przy najechaniu na przycięte pola oraz przełączaną czcionką (`mcxAmiga` `8×12` / `JetBrains Mono`, skala `Shift+`/`Shift-`).
- **Natywna wydajność C++20 / macOS**: płynne kopiowanie dużych plików przez `<copyfile.h>` (`COPYFILE_PROGRESS`), opcja transferu w tle, **kolejka transferów (`F2`)**, pytania o nadpisanie przy konfliktach (również przy `Rename`) i szybkie zliczanie rozmiarów katalogów (`Ctrl+Space` — widok `ncdu`).
- **Zdalne połączenia w panelu (`⌘K`)**: `sh://` / `ssh://` / `sftp://` (z użyciem kluczy `~/.ssh`), `ftp://`, `tftp://` oraz `smb://`.
- **Archiwa i obrazy w VFS**:
  - Przeglądanie wnętrza `.zip`, `.7z`, `.tar`, `.tar.gz`, `.tgz`, `.tar.bz2`, `.tar.xz`, `.lha`, `.adf`, `.adz` jak zwykłych katalogów (`Enter` do środka, `F5` ze środka).
  - Pakowanie (`⌥F5`) do `.7z` (LZMA2 + szyfrowanie **AES-256** i `-mhe=on`), `.zip`, `.tar.gz` oraz rozpakowywanie (`⌥F9`).
- **Prawdziwy interaktywny terminal (`Ctrl+O`)**: sesja `zsh` na pseudoterminalu (`forkpty`) z dwukierunkową synchronizacją katalogów.
- **Lister (`F3`), Edytor (`F4`) i Quick View (`Ctrl+Q`)**:
  - Podgląd obrazków (`MTLTexture` dla `.png`/`.jpg`/`.webp`), zrzut HEX, zawijanie wierszy (`F2`), skok do linii/offsetu (`F5`), szukanie w przód/wstecz (`F7`/`⇧F7`).
  - Kolorowanie składni Monokai (C/C++, Lua, JSON, Shell/RouterOS, Markdown, XML).
  - Edytor z Zapisz jako (`⇧F2`), szukaj/zamień (`F7`), skokiem do linii (`⌥L`) i numeracją linii (`⌥N`).
- **Pozostałe narzędzia**: Multi-Rename (`⌘M`), wyszukiwarka plików i treści (`⌥F7`), porównywanie/synchronizacja katalogów (`diff -u`), dowiązania POSIX, `chmod`, sumy `SHA-256`/`MD5`, edytowalne Menu Użytkownika (`~/.config/mcx/menu.json`) oraz lokalizacja JSON (`pl`, `en`, `de`).

---

## Krótki manual (skróty)

### Klawisze funkcyjne (`F1`–`F10` oraz `Esc + 1..0`)

Na klawiaturach bez wygodnych klawiszy `F1`–`F10` działa klasyczne `Esc`, a po nim cyfra `1`–`9` (`F1`–`F9`) lub `0` (`F10`).

| Klawisz | Akcja |
| :--- | :--- |
| `F1` | Pomoc i lista skrótów |
| `F2` | Menu użytkownika (`Shift+F2` – zmiana nazwy) |
| `F3` | Lister (Tekst/HEX/Obraz) / podgląd archiwum / rozmiar katalogu |
| `F4` / `⇧F4` | Edytor pliku / Utwórz nowy plik |
| `F5` / `⌥F5` | Kopiuj do drugiego panelu / Pakuj do archiwum |
| `F6` / `⇧F6` | Przenieś do drugiego panelu / Szybka zmiana nazwy |
| `F7` / `⌥F7` | Nowy katalog / Wyszukiwarka plików i treści |
| `F8` / `Delete` | Usuń (do Kosza lub trwale) |
| `F9` / `⌥F9` | Górne menu / Rozpakuj archiwum |
| `F10` | Zakończ program |

### Prefiks `Ctrl+X` i skróty nawigacji

| Akcja | Skrót |
| :--- | :--- |
| Symlink / Hardlink / `chmod` | `Ctrl+X S` / `Ctrl+X L` / `Ctrl+X C` |
| Porównaj katalogi | `Ctrl+X D` (lub `⌥⌘=`) |
| Wstaw ścieżkę aktywnego / drugiego panelu | `Ctrl+X P` / `Ctrl+X Ctrl+P` |
| Wstaw zaznaczone nazwy plików | `Ctrl+X T` |
| Zaznacz i przejdź niżej | `Insert` lub `Ctrl+T` |
| Zaznacz / odznacz maską / odwróć (bez numpada) | `Ctrl+=` (`+`) / `Ctrl+-` (`-`) / `Ctrl+⇧8` (`*`) |
| Zrównaj panele (`Target = Source`) / Zamień | `⌥I` / `⌘U` (`Ctrl+U`) |
| Początek / koniec listy | `Home` / `End` lub `⌥G` / `⌥J` |
| Historia poleceń / Dopełnianie nazw | `⌥P` / `⌥N` / `⌥H` oraz `⌥Tab` |
| Hotlist (z dodawaniem i usuwaniem) / Historia | `⌘D` (`Ctrl+D`) / `⌥↓` |
| Subshell / Quick View / Panel Info / `ncdu` | `Ctrl+O` / `Ctrl+Q` / `Ctrl+I` / `Ctrl+Space` |
| Zdalne połączenie (`SFTP`/`FTP`/`TFTP`/`SMB`) | `⌘K` |
| Skalowanie czcionki | `Shift +` / `Shift -` |

---

## Wymagania i kompilacja

- **macOS** (Apple Silicon / Intel) + **Xcode** (`clang++` C++20, Metal).
- Opcjonalnie dla archiwów `.7z`: `brew install sevenzip` (`/opt/homebrew/bin/7zz`).

Budowanie wersji `Release`, instalacja do `/Applications/mcx.app` i spakowanie DMG:

```zsh
./build.sh
```

## Licencja

Projekt udostępniony na licencji **GNU General Public License v3.0 (GPL-3.0)** — szczegóły w pliku [LICENSE](LICENSE).
