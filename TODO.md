# TODO — mcx

Sugestie dalszego rozwoju na podstawie dotychczasowych prac nad **mcx** (`v1.0.0.2`).

## 1. System plików i wydajność (C++20 / macOS)
- [x] **Płynny postęp kopiowania dużych plików (`copyfile`)** — zastąpić `std::filesystem::copy` w `FileSystemService::transferItemsSync` natywnym dla macOS API `<copyfile.h>` (`COPYFILE_PROGRESS`), aby pasek postępu aktualizował się bajt po bajcie w trakcie kopiowania pojedynczego dużego pliku.
- [x] **Podgląd obrazków w Quick View (`Ctrl+Q`) i Listerze (`F3`)** — ładować tekstury `MTLTexture` przez `MTKTextureLoader` w `MacBridge.mm`, aby pliki `.png`/`.jpg`/`.webp` wyświetlały się bezpośrednio w panelu podglądu.
- [x] **Wątek roboczy dla Quick View (`Ctrl+Q`) i `diff -u`** — przenieść odczyt większych plików i wywołanie `ToolsService::diffFilesSync` poza główny wątek UI (przez `postMain`), żeby przy większych plikach interfejs nigdy nie przyciął klatki.
- [x] **Bezpieczne zamykanie wątków przy wyjściu** — zastąpić odłączone wątki (`std::thread(...).detach()`) przez `std::jthread` / pulę wątków w `CommanderEngine`, aby uniknąć wyścigu z destruktorem przy zamykaniu aplikacji w trakcie operacji w tle.

## 2. Funkcjonalności Total Commander / Midnight Commander
- [x] **Przeglądanie wnętrza archiwów `.7z`/`.zip` jak zwykłych folderów (VFS)** — wejście przez `Enter` do środka archiwum w panelu (z nawigacją `..` i kopiowaniem wybranych plików `F5` ze środka), zamiast od razu okna rozpakowywania.
- [x] **Drag & Drop między panelami i z Findera** — obsługa `NSDraggingDestination` w `MTKView` (`main.mm`), aby przeciągnięte pliki trafiały do aktywnego/wskazanego panelu.
- [x] **Edytowalne Menu Użytkownika (`F2`)** — wczytywanie własnych pozycji użytkownika z `~/.config/mcx/menu.json` (analogicznie do lokalizacji).
- [x] **Szybkie tworzenie pustego pliku (`Shift+F4`)** — klasyczny skrót `mc`/`TC` do utworzenia nowego pliku i otwarcia go od razu w edytorze.

## 3. Lokalizacja i budowanie
- [x] **Dokończyć tłumaczenie treści okien modalnych** — przenieść pozostałe komunikaty z `CommanderEngine.cpp` (toasty, błędy) oraz opisy wewnątrz okien (`MultiRename`, `SearchFiles`, `SyncDirs`, `Help`) do kluczy w `pl.json` / `en.json` / `de.json`.
- [x] **Automatyczny skrypt budujący (`build.sh` / `Makefile`)** — jeden skrypt, który podbija `MCX_BUILD` po kropce, buduje wersję `Release`, aktualizuje `/Applications/mcx.app` i robi commit/push.
- [x] **Wypchnąć zaległy commit `f51c7ea` + `TODO.md` na GitHuba**, gdy serwer GitHub przestanie zwracać błąd 500.

## 4. Kolejny etap rozwoju
- [x] **Zdalne połączenia SFTP / SSH w panelu (`cd sh://user@host`)** — wirtualny system plików (analogiczny do `loadArchiveDirectory`) dla zdalnych hostów (MikroTik, Armbian, serwery w LAN) z użyciem kluczy z `~/.ssh` oraz kopiowaniem `F5` między Makiem a serwerem.
- [x] **Prawdziwy interaktywny terminal (`forkpty`) pod `Ctrl+O`** — żywa sesja `zsh` oparta na pseudoterminalu (`forkpty` z `<util.h>`) z dwukierunkową synchronizacją `cd` między panelami a powłoką.
- [x] **Kolorowanie składni w Listerze (`F3`), Edytorze (`F4`) i Quick View (`Ctrl+Q`)** — lekki tokenizer C++20 dla C/C++, Lua, JSON, Shell/RouterOS, Markdown i XML w palecie Monokai (`AntigravityTheme.cpp`).
- [x] **Analiza rozmiaru katalogów / Mapa dysku (`Ctrl+Space` / widok `ncdu`)** — procentowe paski zajętości w kolumnie rozmiaru bazujące na szybkim skanowaniu `fts_open`/`fts_read`.
- [x] **Kolejka transferów (Background Queue Manager)** — kolejkowanie kolejnych operacji kopiowania/przenoszenia (`F5` → `F2 W kolejkę`), aby wykonywały się sekwencyjnie jedna po drugiej zamiast równolegle obciążać dysk i sieć.

## 5. Podręczne funkcje oryginalnego MC (macOS)

- [x] **Prefiks `Ctrl+X` (klasyczne skróty `mc`)**:
  - `Ctrl+X S` — utwórz symlink (dialog istnieje, brak skrótu), `Ctrl+X L` — hardlink, `Ctrl+X C` — `chmod`.
  - `Ctrl+X P` / `Ctrl+X Ctrl+P` — wstaw ścieżkę aktywnego/nieaktywnego panelu do wiersza poleceń; `Ctrl+X T` — wstaw zaznaczone nazwy.
  - `Ctrl+X D` — porównaj katalogi (`Compare directories`).
- [x] **Nawigacja i zaznaczanie jak w `mc`**:
  - `Insert` / `Ctrl+T` — zaznacz plik pod kursorem i przejdź wiersz niżej.
  - `Ctrl + +` (`Ctrl+=` / `Ctrl+Shift+=` na klawiaturze bez bloku numerycznego), `Ctrl + -`, `Ctrl + *` (`Ctrl+Shift+8`) — zaznacz/odznacz wg maski i odwróć zaznaczenie bez kolizji ze skalowaniem czcionki (`Shift+`/`Shift-`).
  - `Alt+I` — zrównaj drugi panel z bieżącym katalogiem (`Target = Source`).
  - `Home` / `End` (oraz `Alt+G` / `Alt+J`) — skok na początek/koniec listy w panelu.
- [x] **Wiersz poleceń (Command Line)**:
  - Historia wykonanych poleceń (`Alt+P` / `Alt+N`, `Alt+H` lista historii).
  - Dopełnianie nazw plików i ścieżek (`Alt+Tab`).
- [x] **Edytor (`F4`) i Lister (`F3`)**:
  - Lister: skok do linii/offsetu (`F5`), zawijanie wierszy (`F2` Wrap), szukanie wstecz (`Shift+F7`).
  - Edytor: szukaj/zamień (`F7`), skok do linii (`Alt+L`), numeracja linii (`Alt+N`), `Save As` (`Shift+F2`).
- [x] **VFS i Hotlist**:
  - Dodawanie bieżącego katalogu do Hotlisty (`Ctrl+D`) jednym kliknięciem/skrótem + edycja wpisów.
  - Przeglądanie `.tar` / `.tar.gz` w VFS obok `.zip` / `.7z`.

## 6. Funkcje z oryginalnego MC do rozważenia (macOS)
- [ ] **Rozszerzony VFS (`extfs`)** — przeglądanie i wypakowywanie z obrazów `.iso`, paczek `.deb`/`.rpm` oraz obsługa `patchfs` / `gitfs`.
- [ ] **Zaawansowany edytor (`mcedit`)** — zaznaczanie bloków kolumnowych (`F3`), wielopoziomowe cofanie zmian (`Ctrl+U` / `⌘Z` w buforze własnym), makra oraz formatowanie akapitu (`Alt+P`).
- [ ] **Reguły otwierania plików (`~/.config/mcx/ext.json`)** — odpowiednik `mc.ext` pozwalający definiować akcje dla `Enter` i `F3` zależnie od rozszerzenia lub typu pliku.
- [ ] **Skórki / motywy kolorystyczne** — możliwość przełączania palety (np. klasyczny niebieski `MC`, `Monokai`, `Solarized`, `Nord`) obok obecnej palety domyślnej.
- [ ] **Interaktywne uwierzytelnianie zdalne (`SFTP`/`SSH`/`SMB`)** — okienko podania hasła lub frazy klucza SSH (`askpass`), gdy host nie ma wgranego klucza publicznego.
