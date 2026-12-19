# BRICK Framework

**BRICK** to **Building Reusable Interfaces, Components and Kits**.

BRICK to modułowy framework C++17 do przenośnego oprogramowania embedded.
Małe interfejsy oddzielają logikę aplikacji od sprzętu i SDK producentów,
dzięki czemu ta sama aplikacja działa na płytkach z ESP32, ESP8266 i STM32,
a bez zmian także w symulatorze na PC i w testach na PC.

English version: [README.md](README.md).

## Stan

- Aktualne wydanie: **v0.3.0** (2026-12-06), sprawdzone na każdej płytce.
  Zmienia API z 0.2 (wyniki jako `brick::Status`, systemy plików bez
  alokacji); szczegóły w [CHANGELOG.md](CHANGELOG.md).
- Na `develop` trwają prace nad **0.4.0**: `VERSION` to `0.4.0-dev`.
- Poprzednie wydanie: v0.2.1 (2026-08-21).
- Sprawdzenie płytki (każda część w jednej rundzie) i dema dla każdej płytki
  są w
  [`brick-test-apps`](https://github.com/kahard/brick-test-apps).

## Co dostaje aplikacja

| Obszar | Interfejsy (`libs/interfaces`) | Części przenośne (`libs/core`, `libs/ui`, `libs/lvgl`) |
|---|---|---|
| Aplikacja i płytka | `IBoard`, `BoardDescriptor` | kontrakt `Status initialize(); void update();`, płytki jako `<Nazwa>BoardTemplate<Features>` |
| Wyświetlacz | `IDisplayDevice`, `IFrameBufferDisplay`, `IBacklight`, bufory pikseli | `Screen` (wypełnianie, tekst, kanwy), profile kolorów RGB565, kopie między buforami ramki, assety (`AssetBundle`, `AssetRepository`, `AssetStreamer`, BMP), adaptery LVGL 9 (PARTIAL, DIRECT, FULL, bez rwania: RAM + flip); własne GUI Lico (`brick::ui`) w budowie: `Canvas` (wygładzone zaokrąglone kształty, cienie, gradienty z ditheringiem, przyciemnianie, barwione ikony, tekst UTF-8), drzewo widżetów z odświeżaniem zmienionych prostokątów, układy (kotwice, wiersze i kolumny z zawijaniem, rozmiar według treści i wypełniający), dotyk, widżety (przyciski, kontenery-przyciski, suwaki, przełączniki, wybory, listy, przyciemnienie, poziomy), trzy motywy przełączane w czasie pracy, animacje i przejścia ekranów, wyjścia na wyświetlacze pasami i z buforami ramki oraz `brick_ui_assets.py` (czcionki, ikony SVG/PNG, obrazy) |
| Wejścia | `ITouchscreen`, `IButton` | `TouchMapper` (kalibracja, obrót), `DragSlider` |
| Dźwięk | `IPcmOutput`, `IAudioOutput`, `IAudioPlayer`, `IBuzzer` | strumień PCM (`ToneSource`, `WavSource`, `PcmPlayer`), dekodowanie WAV, `BeepSequence` |
| Pamięć trwała | `IFileSystem`, `IRemovableFileSystem`, `IFile`, `IByteStorage`, `INorFlash`, `IInternalFlash` | `StorageWriteVerify`, uchwyty plików bez alokacji, `NorFlashCatalog` (producent, model i rozmiar z ID JEDEC), `DocumentStore` (dokument w dwóch sprawdzanych kopiach w EEPROM albo flashu, odporny na zanik zasilania) |
| Sieć | `INetworkInterface`, `IWifiStation`, `IWifiAccessPoint`, `IDnsResolver`, `ITcpSocket`, `ITcpListener`, `IUdpSocket` | `WifiManager` (najsilniejsza znana sieć, ponawianie, hotspot zapasowy), `NetworkSelector` (Ethernet przed Wi-Fi), `HttpProbe`, `HttpServer` (także duże treści zapytań i odpowiedzi podawane kawałkami), `MqttClient` (MQTT 3.1.1: QoS 0/1, wiadomości zachowane, ostatnia wola, ponowne łączenie; bez sterty), strona konfiguracji Wi-Fi (`WifiSetupPortal`, `CaptiveDns`, `WifiCredentialStore`) |
| Koprocesor Wi-Fi | powyższe interfejsy sieciowe, `ISerialPort` | `SerialPacketLink` (SLIP, CRC-16, selektywne powtarzanie), `RemoteNetworkHost` / `RemoteNetworkDevice`: mikrokontroler bez radia używa ESP32 na UART-cie jako swojej sieci |
| Formaty danych | | `JsonReader` (JSON token po tokenie: bez sterty, bez rekurencji, liczby stałoprzecinkowe) |
| System | `IFirmwareUpdate`, `IMemoryProvider`, `ILogger`, `IClock`, `ITimeProvider` | aktualizacja programu koprocesora przez łącze, aktualizacja programu przez bootloader (`NorFirmwareUpdate`, `FirmwareInstaller`: obrazy z SHA-256 we flashu NOR, starty próbne i powrót do poprzedniego programu, odporne na zanik zasilania; `brick_firmware_image.py`), `MemoryBlock`, `SerialLogger`, `NullLogger`, `PeriodicTimer`, `Timer` |

Przewodniki (po angielsku): [sieć](docs/network.md), [dźwięk](docs/audio.md),
[symulator PC](docs/pc-simulator.md),
[architektura aplikacji](docs/application-architecture.md),
[aktualizacja programu](docs/firmware-update.md).

## Platformy

| Platforma | Katalog, przestrzeń nazw | Układy | SDK | Sterowniki i usługi |
|---|---|---|---|---|
| ESP32 | `platforms/esp32`, `brick::platform::esp32` | ESP32, ESP32-S3, ESP32-P4, ESP32-S2 | ESP-IDF 5 (PlatformIO, pioarduino) | MIPI DSI z kopiami i obrotem przez PPA (P4), ST7701S RGB (S3), ILI9341 SPI; dotyk GT911, GSL3680, XPT2046; karta SD przez SPI i SDMMC, NVS, assety w partycjach flasha; I2S z ES8311 albo wzmacniaczem I2S, DAC, dźwięk PWM; Wi-Fi (na P4 przez ESP32-C6), Ethernet, DNS, TCP, UDP; UART; aktualizacja programu z powrotem do poprzedniego (`EspFirmwareUpdate`) |
| ESP8266 | `platforms/esp8266`, `brick::platform::esp8266` | ESP-12F | Arduino | ST7789 przez TFT_eSPI, przycisk GPIO, Wi-Fi (stacja i hotspot), DNS, TCP i UDP na surowym API lwIP, pamięć w EEPROM, logger szeregowy |
| STM32F1 | `platforms/stm32` (`f1/`), `brick::platform::stm32::f1` | STM32F105 | STM32Cube HAL | równoległy wyświetlacz SSD1963, dotyk rezystancyjny i FT5x06, magistrale I2C i SPI, EEPROM I2C, flash SPI NOR, buzzer, podświetlenie PWM, UART, host USB pamięci masowej z FatFs |
| STM32H7 | `platforms/stm32` (`h7/`), `brick::platform::stm32::h7` | STM32H743 | STM32Cube HAL | zegar, MPU i cache; SDRAM na FMC; panel RGB na LTDC z maksymalnie trzema buforami ramki; dotyk FT6x36 / GT911; sprzętowe dekodowanie JPEG z DMA2D; UART na DMA do 12,5 Mbaud; podświetlenie i buzzer PWM; EEPROM I2C, flash SPI NOR; host USB pamięci masowej z FatFs; log przez SEGGER RTT; zapis wewnętrznego flasha, start programu z bootloadera, watchdog |
| PC | `platforms/pc`, `brick::platform::pc` | Windows, Linux | CMake, SDL2 (opcjonalnie) | symulator: ekran w oknie albo w przeglądarce, dotyk i przycisk, katalog jako karta SD, gniazda sieciowe, symulowane Wi-Fi, buzzer, EEPROM, flash NOR, testy dymne bez okna |

Szczegóły: [ESP32](platforms/esp32/README.md), [ESP8266](platforms/esp8266/README.md),
[STM32](platforms/stm32/README.md).

## Płytki

Pakiety płytek w `boards/include/brick/boards/` łączą sterowniki platformy
z okablowaniem konkretnej płytki. Każda płytka to klasa
`<Nazwa>BoardTemplate<Features>` z aliasem `<Nazwa>Board` dla domyślnego
zestawu; okablowanie jest w `<nazwa>/Profile.h`. Aplikacja włącza to, czego
potrzebuje (`wifi`, `audio`, `sd`, ...), we własnej strukturze `Features`,
a płytka kompiluje tylko to. Użycie: `BRICK::Boards` w CMake (albo
`boards/include` w ścieżce nagłówków).

| Płytka | Nagłówek | Układ | Ekran | Dotyk | Inne |
|---|---|---|---|---|---|
| JC1060 (Guition JC1060P470C) | `esp32/p4/Jc1060Board.h` | ESP32-P4 + ESP32-C6 | 7" 1024x600 MIPI DSI | GT911 | SD (SDMMC), Ethernet, Wi-Fi, dźwięk ES8311 |
| JC8012 | `esp32/p4/Jc8012Board.h` | ESP32-P4 + ESP32-C6 | 10,1" 800x1280 MIPI DSI | GSL3680 | SD (SDMMC), Wi-Fi, dźwięk ES8311 |
| Panel 480 | `esp32/s3/Panel480Board.h` | ESP32-S3 | 4" 480x480 ST7701S RGB | GT911 | podświetlenie PWM, SD (SPI), Wi-Fi, wzmacniacz I2S |
| CYD (Cheap Yellow Display) | `esp32/wroom32/CydBoard.h` | ESP32 | 2,8" 320x240 ILI9341 | XPT2046 | SD, Wi-Fi, dźwięk z DAC; z PSRAM albo bez |
| ESP-12F ST7789 | `esp8266/Esp12fSt7789Board.h` | ESP8266 | 240x240 ST7789 SPI | przycisk | Wi-Fi |
| Symulator | `pc/SimulatorBoard.h` | PC | profil dowolnej płytki | mysz | wszystko powyżej, symulowane |

Płytki niepublicznego sprzętu są zbudowane tak samo, w osobnych prywatnych
repozytoriach (`brick-boards-private`).

## Układ repozytorium

```text
brick-framework/
├── libs/
│   ├── interfaces/   małe kontrakty (same nagłówki, BRICK::Interfaces)
│   ├── core/         przenośne algorytmy i komponenty (BRICK::Core)
│   ├── ui/           własne lekkie GUI: rysowanie, czcionki, obrazy (BRICK::Ui)
│   ├── lvgl/         adaptery LVGL 9 dla wyświetlacza i dotyku (BRICK::Lvgl)
│   ├── mocks/        atrapy testowe zapisujące wywołania (BRICK::Mocks)
│   └── rules/        sprawdzanie zasad kodu embedded (brick_rules.py)
├── platforms/        esp32, esp8266, stm32 (f1, h7), pc
├── boards/           pakiety płytek (BRICK::Boards)
├── tests/            testy na PC: brick/ (core), pc/ (platforma PC)
├── tools/            generator assetów (tools/assets), obrazy programu (tools/firmware), formatowanie
├── cmake/            BrickSimulator.cmake: brick_add_simulator()
├── docs/             przewodniki i zasady
└── examples/         odnośnik do brick-test-apps
```

Kod core zależy tylko od interfejsów, nigdy od ESP-IDF, Arduino, HAL-a STM32
ani LVGL. Kod platform kompilują tylko aplikacje, które go używają: własny
CMake frameworka buduje interfejsy, core, platformę PC i testy; buildy na
mikrokontrolery robią repozytoria aplikacji (PlatformIO).

## Build i testy na PC

Wymagania: CMake 3.20+, kompilator C++17; Python 3 do formatowania i
sprawdzania zasad.

```text
cmake -S . -B build -DBRICK_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

```text
make setup          # .venv z clang-format 17 i Pillow (narzędzia assetów)
make format         # albo: make format-check
python libs/rules/brick_rules.py --strict libs boards platforms
```

CI (`.github/workflows/ci.yml`) uruchamia testy, sprawdzenie formatowania
i zasad przy każdym pushu i pull requeście.

## Symulator PC

`platforms/pc` implementuje interfejsy na Windows i Linux, a
`boards/include/brick/boards/pc/SimulatorBoard.h` składa je jak prawdziwą
płytkę. Z SDL2 ekran jest oknem (mysz = dotyk, spacja = przycisk);
`--web [PORT]` pokazuje go w przeglądarce (domyślnie http://localhost:8080/,
`--web-lan` dla telefonu w tej samej sieci); `--headless` działa bez ekranu,
tak CI uruchamia testy dymne aplikacji. Aplikacja linkuje `BRICK::PlatformPC`
i używa `brick_add_simulator()` z `cmake/BrickSimulator.cmake`. Pełny opis:
[docs/pc-simulator.md](docs/pc-simulator.md).

## Zasady

Kod działający na mikrokontrolerze stosuje
[zasady kodu embedded](docs/embedded-coding-rules.md): bez sterty po
inicjalizacji, bez alokujących kontenerów standardowych, bez lambd, wyjątków
i RTTI, bez `double`, oczekiwanie zawsze ograniczone w czasie, wyniki jako
`brick::Status`, klasy `final`. [`libs/rules`](libs/rules/README.md)
sprawdza to, co da się sprawdzić automatycznie; uzasadniony wyjątek oznacza
się komentarzem `// brick-rules: allow(<reguła>) <powód>`.

## Sposób pracy

- `develop` to gałąź integracyjna, `master` zawiera tylko wydania.
- Praca idzie na gałęziach od `develop` (`feat/...`, `fix/...`, `docs/...`)
  i trafia do `develop` przez pull requesty.
- Pull requesty scala się **merge commitem**, nie squashem ani rebase'em:
  repozytoria aplikacji wskazują ten framework jako submoduł na commitach
  z tych gałęzi, a nowe hashe zostawiłyby te wskaźniki bez celu.
- Opisy commitów: Conventional Commits, `typ(zakres): opis`, np.
  `feat(stm32): ...`, `fix(network): ...`.
- Każda zmiana dostaje wpis w [CHANGELOG.md](CHANGELOG.md) (po polsku).
- Wydania według [VERSIONING.md](VERSIONING.md): kandydaci `vX.Y.Z-rc.N`
  są sprawdzani na każdej płytce, potem `vX.Y.Z` na `master`.

Zobacz też [CONTRIBUTING.md](CONTRIBUTING.md).

## Dokumentacja

| Dokument | Co zawiera |
|---|---|
| [docs/application-architecture.md](docs/application-architecture.md) | warstwy, przenośne aplikacje, symulator PC, stan migracji |
| [docs/pc-simulator.md](docs/pc-simulator.md) | okno, ekran w przeglądarce, uruchomienia bez okna, pisanie aplikacji pod symulator |
| [docs/embedded-coding-rules.md](docs/embedded-coding-rules.md) | zasady kodu na mikrokontroler i ich powody |
| [docs/network.md](docs/network.md) | interfejsy sieciowe, menedżer Wi-Fi, strona konfiguracji, platformy, ograniczenia |
| [docs/audio.md](docs/audio.md) | odtwarzanie strumienia PCM, wyjścia na poszczególnych płytkach |
| [docs/firmware-update.md](docs/firmware-update.md) | aktualizacja programu przez bootloader: obraz, rekord, instalacja, powrót |
| [docs/architecture-pl.md](docs/architecture-pl.md), [docs/display-architecture-pl.md](docs/display-architecture-pl.md) | pierwotne notatki projektowe (po polsku) |
| [tools/assets/README.md](tools/assets/README.md) | generowanie assetów obrazów i fontów |
| [platforms/stm32/README.md](platforms/stm32/README.md) | sterowniki STM32F1 i STM32H7, kolejność startu |

## Zasady projektowe

- interfejsy małe i wynikające z rzeczywistych zastosowań,
- kod przenośny niezależny od SDK producentów,
- implementacje platform i atrapy wstrzykiwane z zewnątrz,
- przewidywalna pamięć i czas działania w kodzie embedded,
- nowa abstrakcja tylko wtedy, gdy ułatwia ponowne użycie albo testowanie.
