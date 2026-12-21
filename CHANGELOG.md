# Changelog

Wszystkie istotne zmiany w BRICK Framework są opisane w tym pliku.

## [Unreleased]

### Added

- `brick::ui` (`libs/ui`, BRICK::Ui): początek własnej lekkiej biblioteki GUI
  zamiast LVGL. `Canvas` rysuje w dowolnym oknie ekranu RGB565 (cały bufor
  ramki, pas kilku wierszy, wiersze klatki wideo): zaokrąglone prostokąty z
  wygładzonymi krawędziami (osobny promień dla każdego rogu), obrysy, miękkie
  cienie, koła, gradienty z ditheringiem koloru i krycia, przyciemnianie,
  maski a4/a8 barwione dowolnym kolorem, obrazy `rgb565` / `rgb565a8`, tekst
  UTF-8 z wielokropkiem i wyrównaniem. Bez liczb zmiennoprzecinkowych i bez
  sterty; scena rysowana pasami jest identyczna z rysowaną naraz. Ekran
  480×480 z obrazem, przyciemnieniem, półprzezroczystym paskiem z cieniem,
  tekstem i siedmioma ikonami: 1,8 ms na klatkę na PC (12 pasów po 40
  wierszy), jeszcze niezmierzone na mikrokontrolerze,
- `tools/assets/brick_ui_assets.py`: czcionki TrueType (także zmienne, z
  grubością), ikony SVG (np. Lucide, z wybraną grubością linii) i PNG oraz
  obrazy z pliku opisu TOML do jednego nagłówka C++; Inter 17 px z polskimi
  znakami to 129 glifów i 7,9 KB, ikona 22 px w a4 to 242 B. Nowa zależność
  narzędzi: `resvg-py`,
- `brick::ui`: drzewo widżetów bez sterty i bez rekurencji (`Widget`, `Ui`),
  odświeżanie tylko zmienionych prostokątów (z cieniami; rysowanie zaczyna
  się od najwyższego nieprzezroczystego widżetu, który zakrywa dany kawałek),
  dotyk (przycisk pod palcem, przekazanie ruchu liście albo suwakowi,
  zdarzenia przez `IEventListener`), widżety `Box`, `Label`, `Icon`, `Button`,
  `Slider`, `Switch`, `Segmented`, `ListItem`, `ScrollView`, `Scrim`, `Shade`,
  wyjścia `DisplayOutput` (pasy na wyświetlacze SPI / SSD1963, dwa bufory na
  zmianę) i `FrameBufferOutput` (bufory ramki: w miejscu albo przez pas
  kopiowany DMA, dwa i trzy bufory z nadrabianiem zmian). Motywy jako dane
  constexpr przełączane w czasie pracy: Tonalny (domyślny), Szkło, Minimal.
  Na Cortex-M7 cała biblioteka to około 18 KB kodu, widżet 40 B RAM; na PC
  cały ekran 480×480 podglądu kamery rysuje się w 0,1–1,3 ms zależnie od
  motywu, przesunięty suwak w 3–60 µs,
- `brick::ui`: animacje (`Ui::tick()`, `Ui::animate()`, tablica 16 animacji
  bez sterty) położenia, krycia, przewinięcia i własnej wartości widżetu,
  krzywe Béziera liczone przy kompilacji (bez liczb zmiennoprzecinkowych w
  programie), przejścia `slide_in` / `slide_out` / `fade_in` / `fade_out`
  od dowolnej krawędzi, ruchy motywu (`ThemeMotion`); sprężynująca gałka
  przełącznika i znacznik wyboru, bezwładność listy po rzucie palcem.
  Przebieg podglądu kamery na PC (paski, pop-upy, lista z góry, opcje z
  prawej, zmiana motywu) odświeża średnio 19% ekranu na klatkę, a każda
  klatka rysowana z samych zmian jest identyczna z rysowaną od zera
  (sprawdzają to testy),
- biblioteka GUI dostała nazwę **Lico** (w kodzie dalej `brick::ui`), a w niej
  układy i kontenery: kotwice względem rodzica (9 punktów z przesunięciem,
  jak `align` w LVGL), wiersze i kolumny z zawijaniem (`Layout`: odstępy,
  rozkład wzdłuż i w poprzek linii, `space_evenly` itd.), rozmiar według
  treści albo wypełniający rodzica, podział wolnego miejsca (`set_grow`).
  Układ liczy się sam przed następną klatką, tylko po zmianie (dodanie,
  ukrycie, tekst, rozmiar, motyw); ukryte widżety nie zajmują miejsca,
  rozmiar ustawiony przez aplikację nie ginie po rozciągnięciu. Nowy
  kontener `Pressable`: przycisk z dowolną zawartością (dotknięcie
  któregokolwiek dziecka klika kontener; zaznaczanie, przełączanie,
  przytrzymanie `Event::held`), dzieci z `Ink::content` przyjmują kolor jego
  stanu. Akcent dziedziczony w dół drzewa (`set_accent`): kolor wybrany przez
  użytkownika barwi etykiety, ikony, suwak i części powierzchni oznaczone
  `kAccent*`. Kolory widżetów jako `Paint` (rola z palety albo kolor stały),
  własny styl suwaka, własna czcionka etykiety, widżety `Divider` i `Bar`.
  Na Cortex-M7 (`-Os`) układ to 2,0 KB kodu, `Pressable` 0,9 KB; widżet ma
  teraz 56 B RAM zamiast 40,
- Lico: `FrameBufferOutput` z opcjonalnym drugim pasem: jeden pas się
  rysuje, a drugi kopiuje w tym czasie DMA wyświetlacza. Obszary rysowane
  przez pas są poszerzane do wyrównania, którego wymaga kopia
  (`DisplayCapabilities::dma_alignment_bytes`),
- STM32H7: host USB z klasą pamięci masowej (`Stm32UsbHost`) i system plików
  FAT na pendrivie przez FatFs (`Stm32UsbFileSystem`, `IRemovableFileSystem`)
  na rdzeniu OTG HS z wbudowanym PHY full-speed (PB14/PB15). Zegar 48 MHz
  daje PLL3 Q, które `LtdcDisplay` teraz włącza razem z zegarem pikseli.
  ST-1656: pendrive w gnieździe micro-USB zamontowany, 256 B zapisane i
  odczytane w 60 ms,
- `brick::core::format::JsonReader`: czytnik JSON (RFC 8259) token po
  tokenie, bez sterty, bez kopiowania i bez rekurencji (zagnieżdżenie do 32
  poziomów na stosie bitów). Gramatyka sprawdzana w trakcie czytania; błąd
  podaje przyczynę, miejsce i linię. Napisy dekodowane dopiero na żądanie do
  bufora wywołującego (escape'y, `\uXXXX` i pary zastępcze jako UTF-8,
  obcięcie między znakami), porównanie bez bufora (`is()`), `skip()` dla
  nieznanych wartości. Liczby jako całkowite albo stałoprzecinkowe z
  zaokrągleniem (`fixed(value, decimals)`), bez liczb zmiennoprzecinkowych.
  Pod konfigurację paneli zapisywaną jako JSON.
- `brick::core::network::MqttClient`: klient MQTT 3.1.1 na jednym
  `ITcpSocket`, bez sterty (pakiety, do 32 subskrypcji i 4 wiadomości QoS 1
  czekające na potwierdzenie w stałych buforach, ok. 11 KB). Czysta sesja,
  keep-alive, ponowne łączenie po 1, 2, 4 ... 32 s z ponownym wysłaniem
  subskrypcji i niepotwierdzonych wiadomości QoS 1, ostatnia wola, logowanie
  użytkownikiem i hasłem, wiadomości przez `IMqttHandler`; pakiet większy niż
  2 KB jest pomijany i liczony. `MqttTopic` dopasowuje tematy do filtrów z `+`
  i `#`. Sprawdzony z Mosquitto 2.0: QoS 0 i 1, wiadomość 1500 B, wiadomości
  zachowane, keep-alive 5 s, odmowa przy złym haśle (kod 5), ostatnia wola po
  zerwaniu połączenia. Bez TLS.
- `HttpResponse::header()` dopisuje nagłówki po `start()` (np.
  `Content-Encoding: gzip`), a `attach()` kończy treść bajtami wysyłanymi
  prosto z miejsca, w którym leżą (strona spakowana we flashu), bez
  kopiowania do bufora odpowiedzi; `HttpServer` zna też kody 403, 409, 500 i
  503.
- `brick::core::storage::DocumentStore`: jeden dokument (np. plik JSON z
  ustawieniami, do zadanej pojemności) w pamięci bajtowej (EEPROM, partycja
  flasha, plik) w dwóch kopiach z nagłówkiem: numer kolejny, rozmiar i suma
  FNV-1a. Zapis idzie na kopię inną niż ostatnio odczytana, nagłówek na końcu,
  więc zanik zasilania w trakcie zapisu zostawia poprzedni dokument (test
  przerywa zapis po każdym bajcie). Odczyt kawałkami po 512 B, bez sterty.
  `EspPartitionStorage` (ESP32) to `IByteStorage` na partycji danych flasha:
  przepisuje sektory 4 KB, których dotyka zapis, i pomija sektory bez zmian.
  W symulatorze PC `--eeprom PLIK` trzyma EEPROM płytki w pliku między
  uruchomieniami (`PcByteStorage` z plikiem).
- Lico: motywy budowane w czasie pracy z opcjami (`ThemeOptions`): własny
  kolor akcentu (tekst na nim jasny albo ciemny tak, żeby był czytelny; w
  motywie Tonalnym akcent lekko barwi też tła i teksty), zaokrąglenie
  kafelka 0–32 px (pozostałe powierzchnie w tej samej proporcji, kształty
  pigułki zostają pigułkami), przezroczystość kafelków w procentach (Szkło:
  zasłona kafelka, Tonalny: krycie wypełnienia) oraz własne kolory tła,
  kafelków i tekstu (z nich motyw wylicza resztę: powierzchnie podniesione i
  zaznaczone, linie, tekst przygaszony; na jasnym tle albo kafelku tekst
  robi się ciemny, chyba że podano jego kolor). Bez opcji motywy są takie
  same jak wcześniej i dalej dają się liczyć przy kompilacji,
- `INorFlash` umie zapisywać: `erase_sector()` (4 KB do 0xFF) i
  `program()` (dowolna długość, po stronach układu), z ograniczonym czasem
  czekania na układ; zaimplementowane w `SpiNorFlash` STM32F1 i STM32H7 oraz
  w `PcNorFlash`. `NorFlashStorage` (core) daje obszar flasha NOR jako
  `IByteStorage`: zapis sektor po sektorze, sektor zapisywany w całości jest
  kasowany bez czytania, częściowy czytany do bufora od wywołującego i
  kasowany tylko wtedy, gdy jakiś bit musi wrócić do 1,
- płytka Panel 480 (ESP32-S3): podświetlenie ściemniane PWM (`backlight()`,
  LEDC, 5 kHz) zamiast samego włączenia przez sterownik wyświetlacza. Flaga
  `backlight` jest włączona w `Panel480DefaultFeatures`; własne `Features`
  projektu bez tej flagi działają jak dotąd.
- Wi-Fi: `WifiCredentialStore` pamięta kilka sieci (pojemność 1–5 w
  konstruktorze, ostatnio wybrana pierwsza, przy komplecie wypada wybrana
  najdawniej, `forget(ssid)` usuwa jedną). Każdy rekord ma własną sumę
  kontrolną; przy pojemności 1 (domyślnej) układ w pamięci jest taki jak
  dotąd, a sieć zapisaną wcześniej odczytuje też magazyn kilku sieci.
  `WifiSetupPortal` wypisuje zapamiętane sieci z przyciskiem „Forget” przy
  każdej i przekazuje menedżerowi wszystkie; może też działać bez własnego
  serwera (`http_port` 0), w serwerze aplikacji pod swoją ścieżką (np.
  `/wifi/`), gdzie `serves()` mówi, które zapytania są jego (strony pod tą
  ścieżką, a przy otwartym hotspocie wszystko o adres hotspotu albo o nazwę
  z DNS-u portalu). `WifiManager::keep_access_point()` otwiera hotspot na
  żądanie i trzyma go także po połączeniu, np. żeby dodać sieć z telefonu.
- Lico: `FrameBufferOutput::restart(shown)` oddaje ekran z powrotem po kimś,
  kto rysował w tych samych buforach ramki (np. odtwarzacz wideo) i zostawił
  na ekranie bufor `shown`: następne `flush()` rysuje cały ekran w innym
  buforze, po synchronizacji pionowej, a pozostałe bufory nadrabiają całość
  w swojej kolejce.
- aktualizacja programu przez bootloader (`docs/firmware-update.md`), na
  razie STM32H7: program odbiera obraz (`.bfw`, nagłówek 256 B, do czterech
  obszarów, SHA-256) do gniazda w zewnętrznym NOR-ze (`NorFirmwareUpdate`,
  `IFirmwareUpdate`), a mały bootloader w pierwszym sektorze
  (`FirmwareInstaller`) przy następnym starcie robi kopię obecnego programu
  w drugim gnieździe, wgrywa nowy i sprawdza go. Nowy program działa na
  próbę: trzy starty z watchdogiem (`start_watchdog()`), a bez `confirm()`
  bootloader przywraca poprzedni. Stan aktualizacji jest zapisany w dwóch
  kopiach, więc zanik zasilania w dowolnym kroku (odbiór, kopia, wgrywanie,
  powrót) kończy się dobrym programem, co sprawdzają testy na PC. Program
  wgrany programatorem w czasie próby kończy próbę. Nowe części:
  `IInternalFlash`, `Sha256`, `FirmwareImageHeader` / `FirmwareLayout`,
  `UpdateRecordStore`, na STM32H7 `Stm32InternalFlash` i `ProgramStart.h`
  (`program_present()`, `start_program()`, watchdog), obraz z pliku ELF
  robi `tools/firmware/brick_firmware_image.py`; `RttSerialPort::end()`
  chowa blok RTT przed debuggerem, zanim bootloader uruchomi program.
  Na ST-1656 (STM32H743, 2 MB): bootloader 26 KB, start programu bez
  aktualizacji bez opóźnienia, obraz panelu kafelków 475 KB wysłany przez
  Wi-Fi i zapisany w NOR-ze w 2,2–4,0 s (ok. 120 KB/s; do 6,8 s przy słabym
  Wi-Fi komputera), wgranie przez bootloader 5,4 s, panel wraca po
  14–16 s, cała aktualizacja ok. 22 s. Sprawdzone na płytce: program, który
  się nie potwierdza, po trzech startach przerwanych przez watchdog (co
  ok. 33 s) bootloader zastępuje poprzednim (2 min 12 s od wysłania); po
  resecie w trakcie wgrywania bootloader wgrywa program od nowa; program
  wgrany programatorem w czasie próby kończy próbę.
- `brick::ui`: przytrzymanie widać, zanim zadziała. `Widget::holding()`
  dostaje od `TouchRouter` postęp przytrzymania (w tysięcznych
  `kHoldMs`, 0 po ruchu palca, puszczeniu albo odwołaniu dotyku), a
  `Pressable` z `set_holds(true)` napełnia się od dołu kolorem akcentu:
  półprzezroczysty odcień i obrys, ucięte na tej samej wysokości.
  Wypełnienie pojawia się po 30% czasu (180 ms), więc zwykłe stuknięcie
  nie mruga, i rośnie w 24 krokach, czyli kafel rysuje się ponownie
  najwyżej 24 razy na przytrzymanie.
- `tools/assets/brick_ui_assets.py`: opcjonalne `min_space` czcionki,
  najmniejsza szerokość spacji (zwykłej i nierozdzielającej) jako część
  rozmiaru. Spacja w Plus Jakarta Sans ma 0,175 rozmiaru, czyli 2 px przy
  12 i 13 px, i słowa się zlewały; z `min_space = 0.25` ma tam 3 px, a przy
  15 i 17 px 4 px zamiast 3. Bez ustawienia wynik jest taki jak dotąd.
- Rozgłoszenia UDP na każdej platformie: `IUdpSocket` opisuje wysyłanie na
  adres rozgłoszeniowy i odbiór rozgłoszeń na swoim porcie;
  `NetworkTypes.h` ma `kLimitedBroadcast` (255.255.255.255),
  `subnet_broadcast(IpInfo)` (np. 192.168.1.255) i `is_broadcast`.
  `PcUdpSocket` ustawia `SO_BROADCAST` (Linux i Windows bez niego odrzucają
  datagram na adres rozgłoszeniowy; z tego gniazda korzysta też T113),
  `EspUdpSocket` i `Esp8266UdpSocket` także (lwIP w ESP-IDF jest zbudowany
  bez `IP_SOF_BROADCAST` i `IP_SOF_BROADCAST_RECV`, więc rozgłoszenia
  przechodziły i bez tego; opcja ma znaczenie dopiero przy włączonym
  sprawdzaniu). Na STM32H7 z koprocesorem (`RemoteNetworkHost`) adres
  docelowy przechodzi przez protokół bez zmian, a rozgłoszenia odbiera
  gniazdo ESP32-S2 związane z `INADDR_ANY`: bez nowej wersji protokołu i bez
  nowego programu koprocesora. Test PC: rozgłoszenie na 127.255.255.255
  (Linux) i 255.255.255.255 (gdy jest sieć) wraca do gniazda na tym porcie.
- `HttpServer`: odpowiedź podawana kawałkami. `IHttpBodySource` daje
  kolejne kawałki treści na żądanie serwera (`next()`: wskaźnik i rozmiar,
  bez kopiowania; `no_data`, gdy jeszcze nic nie ma), po buforze odpowiedzi
  i bajtach z `attach()`; `finish()` mówi, jak odpowiedź się skończyła
  (wysłana, limit czasu `kRequestTimeoutMs` bez postępu, klient odszedł,
  serwer zatrzymany albo błąd źródła), raz na każde `HttpResponse::stream()`.
  `HttpResponse::bytes()` wpisuje dane binarne (np. nagłówek pliku BMP) do
  bufora. Pierwszy użytkownik: zrzut ekranu paneli brick-home
  (`GET /api/screenshot`, kahard/brick-home#37); przyda się też dla logu i
  zmniejszonego zrzutu. `FakeTcpSocket` ma `send_budget` (wolny klient).
- `brick::ui::FrameBufferOutput::hold(index)` / `release()`: bufor ramki
  zostaje taki, jaki jest (np. wysyłany zrzut ekranu): `flush()`, który
  miałby w nim rysować, nic nie rysuje i zostawia zmiany na później. Przy
  dwóch buforach ekran dostaje jeszcze jedną klatkę, przy trzech dwie, przy
  jednym stoi; jak długo, decyduje wywołujący.

### Changed

- Lico: zaokrąglone kształty (prostokąty, obrysy, cienie, koła) liczą
  pokrycie tylko w pikselach krawędzi, resztę wiersza wypełniają od razu;
  piksele są takie same jak wcześniej (4000 losowych scen). Na ESP32-S3 cały
  ekran 480×480 z dziewięcioma kołami 96 px rysuje się w 10,3 ms zamiast
  29,3 ms, ekran z sześcioma kafelkami w 13,4 ms zamiast 20,2 ms (pasy
  480×40, bez kopii do bufora ramki),
- Lico: pod stroną wsuwaną albo zsuwaną nic się nie rysuje także wtedy, gdy
  zakrywa ona tylko część odświeżanego prostokąta: nieprzezroczysty widżet
  przez całą jego wysokość albo szerokość dzieli go na paski. Na ESP32-S3
  ekran z paletą kolorów w połowie drogi rysuje się w 15,1 ms zamiast
  18,7 ms; prostokąty bez podziału kosztują tyle co wcześniej,
- ESP32-S3 (ST7701S RGB): przy dwóch lub trzech buforach ramki i buforach
  bounce `copy_to_frame_buffer()` kopiuje kanałem GDMA w tle zamiast `memcpy`
  procesora (piksele w wewnętrznym RAM-ie DMA, wiersze obszaru wyrównane do
  linii cache 64 B; pozostałe kopie dalej robi procesor). Cały ekran 480×480
  przez `FrameBufferOutput` z dwoma pasami (z buforami bounce): strona
  presetów 16,8 ms zamiast 25,7 ms, strona kolorów w połowie drogi 18,4 ms
  zamiast 27,7 ms; najdłuższa klatka przy przesuwaniu i zmianie motywu
  22,6 ms, więc każda mieści się w jednym odświeżeniu panelu (42 Hz, 23,7 ms).
  Kopie obciążają PSRAM pełną prędkością, a DMA panelu czytające bufor ramki
  wprost gubi wtedy dane i obraz przesuwa się w bok. Dlatego profil płytki
  480×480 z dwoma buforami ma teraz bufory bounce (10 linii, ok. 6–7% CPU),
  a bez nich sterownik kopiuje procesorem.
- ESP32: `EspNvsStorage` mieści blob do 1 KB (`kMaxSize`, kopia w RAM-ie
  tej wielkości); domyślny rozmiar zostaje 256 B (`kDefaultSize`), a blob
  zapisany dłuższy przez inny program jest czytany zamiast traktowany jako
  pusty.
- STM32H7: `SpiNorFlash` po skasowaniu sektora czyta go z powrotem i kasuje
  jeszcze raz (do trzech razy), gdy nie jest pusty. FM25Q64 na ST-1656 co
  jakiś czas ignoruje polecenie kasowania (3 na ok. 117 przy zapisie obrazu
  programu): kasowanie kończy się od razu, stare dane zostają, a zapisane na
  nie bajty wychodzą błędne. Odczyt sektora 4 KB do sprawdzenia trwa poniżej
  1 ms.
- zdalna sieć (`RemoteNetworkDevice`): gdy host zaczyna od nowa (np. STM32
  po restarcie albo aktualizacji programu), koprocesor zamyka jego
  połączenia od razu, a Wi-Fi i hotspot wyłącza dopiero po 200 ms; do tego
  czasu nie zgłasza hostowi stanu. Wcześniej wyłączał Wi-Fi zaraz po
  zamknięciu i pakiet zamykający (przy nieodczytanych danych RST, wysyłany
  tylko raz) przepadał. Serwer kamer trzymał wtedy połączenie panelu, który
  już nie słuchał, i dalej odtwarzał dla niego źródło.
- `EspFirmwareUpdate::begin()` zwraca `busy`, gdy program w użyciu jest na
  próbie (po aktualizacji, przed `confirm()`), jak `NorFirmwareUpdate`.
  Wcześniej `esp_ota_begin` odmawiał wtedy z
  `ESP_ERR_OTA_ROLLBACK_INVALID_STATE`, co dawało ogólne `error`, więc
  aplikacja nie mogła odróżnić „jeszcze nie” od błędu. Kontrakt `busy` w
  `IFirmwareUpdate` opisuje teraz oba przypadki.

## [0.3.0] - 2026-12-06

Sprawdzone na sprzęcie: kandydat 0.3.0-rc.3 na każdej płytce (aplikacje
testowe, 2026-11-29 do 2026-12-03), kandydat 0.3.0-rc.4 w zmienionych
częściach (hotspot ESP32, nazwy układów flash NOR; 2026-12-06). Wyniki są
w `TEST_MATRIX.md` repozytorium
[`brick-test-apps`](https://github.com/kahard/brick-test-apps/blob/master/TEST_MATRIX.md).

### Changed (niekompatybilne z 0.2.x)

- operacje, które mogą się nie udać, zwracają `brick::Status` zamiast `bool`
  (interfejsy, sterowniki, płytki, core); kontrakt aplikacji to
  `Status initialize(); void update();`,
- `IFileSystem` nie alokuje: `list_files()` wypełnia tablicę wywołującego,
  `open()` wiąże `FileHandle` z jednym z `kMaxOpenFiles` plików,
- `AudioBuffer` i `WavDecoder` wskazują na próbki wywołującego,
  `Screen::create_canvas()` rysuje w pikselach wywołującego,
- `Stm32UsbHost::read_blocks()` / `write_blocks()` zwracają `Status`,
- sterowniki STM32F1 biorą całe okablowanie z konfiguracji (`GpioPin`,
  instancje peryferiów, timingi panelu SSD1963) i nie mają domyślnych pinów
  żadnej płytki; `SpiNorFlash` implementuje `INorFlash`,
- `Stm32UsbFileSystem` jest `IRemovableFileSystem`, a `mount()` nie czeka
  na urządzenie (zwraca `not_ready` / `busy`),
- `IRemovableFileSystem::probe()` przyjmuje też katalog,
- definicje płytek z repozytorium `brick-boards` są częścią frameworka (`boards/`).

### Added

- platforma PC: symulator z oknem SDL2 lub bez okna (testy w CI),
  `SimulatorBoard`, mocki `BRICK::Mocks`,
- `IMemoryProvider` i `MemoryBlock`, `ISerialPort`, `IRemovableFileSystem`,
  `PcFileAssetSource`, przenośne adaptery LVGL w `libs/lvgl`,
- `DragSlider`, profile kolorów RGB565 i interfejs podświetlenia,
- `SerialLogger` i `NullLogger`, `BeepSequence` (sygnalizacja piknięciami
  bez blokowania), `Screen::fill_area()`, interfejs `INorFlash`,
- STM32F1: `Stm32I2cBus`, `Stm32SpiBus`, `Stm32Uart`, `Stm32HalTime`,
- symulator PC: buzzer, EEPROM i flash NOR w `SimulatorBoard`,
- płytka ESP-12F ST7789 (ESP8266), karta SD i podświetlenie CYD, dotyk
  i obrót DMA2D dla JC8012,
- adaptery STM32F1: SSD1963, dotyk rezystancyjny i FT5x06, EEPROM I2C,
  SPI NOR, buzzer, podświetlenie PWM, host USB MSC z FatFs,
- zasady pisania kodu embedded (`docs/embedded-coding-rules.md`) i ich
  sprawdzanie w CI (`libs/rules/brick_rules.py --strict`),
- sieć (`docs/network.md`): interfejsy `INetworkInterface`, `IWifiStation`,
  `IWifiAccessPoint`, `IDnsResolver`, `ITcpSocket`; przenośne `WifiManager`
  (najsilniejsza znana sieć, ponawianie z rosnącą przerwą, hotspot zapasowy),
  `NetworkSelector` (wspólny interfejs dostępu do internetu, np. Ethernet
  przed Wi-Fi) i `HttpProbe` (sprawdzenie internetu),
- ESP32: `EspWifi` (stacja i hotspot; na ESP32-P4 przez koprocesor ESP32-C6,
  `esp_wifi_remote` + `esp_hosted`), `EspEthernet` (EMAC + PHY RMII),
  `EspDnsResolver`, `EspTcpSocket`; ESP8266: `Esp8266Wifi`,
  `Esp8266DnsResolver`, `Esp8266TcpSocket`,
- symulator PC w przeglądarce: `--web [PORT]` uruchamia wbudowany serwer
  HTTP + WebSocket (`WebScreen`), który pokazuje ekran na stronie i przyjmuje
  dotyk i przycisk z przeglądarki; `--web-lan` udostępnia go w sieci lokalnej,
- przycisk symulatora (strona web, spacja w oknie, `--press`) tylko dla
  płytek, które go mają: `SimulatorBoardConfig::button`, ustawione dla
  ESP-12F ST7789,
- opis symulatora PC i pisania aplikacji pod niego (`docs/pc-simulator.md`),
- płytki: flaga `wifi` (CYD, Panel 480, JC1060, JC8012, ESP-12F) i `ethernet`
  (JC1060, IP101), domyślnie wyłączone; `SimulatorBoard` ma symulowane
  Wi-Fi (`--wifi`) i sieć komputera jako Ethernet (`--offline`),
- `IDisplayDevice::fill_rect()`: wypełnienie kolorem bez bufora pikseli
  (DMA/PPA), z którego korzysta `Screen::fill_area()`; mają je ILI9341
  (jeden przygotowany bufor DMA wysyłany wielokrotnie), MIPI DSI (wypełnienie
  PPA), ST7789 na ESP8266 (`fillRect` TFT_eSPI), SSD1963 i symulator PC,
- `brick/core/display/Rgb565Pixels.h`: `fill_rgb565()` i
  `copy_rgb565_swapped()` przetwarzają dwa piksele na słowo 32-bit,
- `MipiDsiDisplay` jest `IFrameBufferDisplay` (przy obrocie 0): LVGL lub
  aplikacja rysuje wprost w bufory skanowania, bez kopiowania,
- `LvglDisplayAdapter::create_framebuffer()` przyjmuje też tryb FULL,
- `St7701sRgbPanelConfig::bounce_buffer_lines`: liczba linii buforów bounce
  przy dowolnej liczbie framebufferów; 0 wyłącza je (DMA czyta PSRAM bez
  pracy CPU), a profil dwubuforowy panelu 480 ma 0; aplikacja, która czyta
  flash lub PSRAM pełną prędkością, włącza je, żeby obraz się nie przesuwał,
- `IFrameBufferDisplay::copy_to_frame_buffer()` i
  `copy_between_frame_buffers()` (domyślnie `not_supported`): kopia pikseli
  do bufora skanowania i między buforami, także do bufora poza ekranem;
  MIPI DSI kopiuje przez PPA w kolejce (do 8 kopii, wywołanie wraca po
  zleceniu, `wait_for_transfer_complete()` czeka na wszystkie), ST7701S
  i symulator PC przez CPU (`brick/core/display/FrameBufferCopy.h`),
- `LvglDisplayAdapter::create_buffered()`: rysowanie bez rwania z szybkiej
  pamięci: LVGL rysuje w trybie PARTIAL w bufory w RAM, adapter kopiuje
  obszary do bufora poza ekranem i pokazuje go page flipem raz na klatkę;
  przed klatką dokopiowuje z bufora na ekranie to, co zmieniła poprzednia
  klatka, a ta nie rysuje (jak synchronizacja LVGL w trybie DIRECT,
  `lv_area_diff`); JC8012 800x1280 z buforami 2 × 80 linii w SRAM: demo
  benchmarku średnio 30 fps zamiast 23 fps w trybie DIRECT (widżety 52 fps
  zamiast 26, obrazy 48 zamiast 26; 60 minut bez zawieszenia PPA),
- strona konfiguracji Wi-Fi (`docs/network.md`): `WifiSetupPortal` pokazuje
  sieci z ostatniego skanu, przyjmuje sieć (także ukrytą) i hasło, zapisuje
  je i łączy się; „Forget” (albo `forget_network()`, np. przycisk
  przytrzymany) zapisuje „brak sieci” i otwiera hotspot; strona działa na
  hotspocie i pod adresem urządzenia w sieci, a na hotspocie `CaptiveDns`
  kieruje każdą nazwę na urządzenie, więc telefon sam ją otwiera; w core
  także `HttpServer` (jedno połączenie naraz, stałe bufory),
  `WifiCredentialStore` (jeden sprawdzany rekord w `IByteStorage`) i
  `WifiManager::set_networks()` (zmiana sieci w trakcie pracy, hotspot
  zostaje do połączenia); interfejsy `ITcpListener` i `IUdpSocket`; ESP32:
  `EspTcpListener`, `EspUdpSocket`, `EspNvsStorage`, a DHCP hotspotu podaje
  urządzenie jako serwer DNS; ESP8266: `Esp8266TcpListener`,
  `Esp8266UdpSocket`, `Esp8266EepromStorage`; PC: `PcTcpListener` (port
  urządzenia można przenieść, np. 80 na 8081), `PcUdpSocket`,
- odtwarzanie dźwięku strumieniem PCM 16-bit (`docs/audio.md`): interfejs
  `IPcmOutput` (zapis bez czekania, głośność 0–100%); w core `ToneSource`
  (sinus/prostokąt z wygaszaniem 5 ms), `WavSource` (WAV 8/16-bit mono/stereo
  czytany kawałkami z dowolnego `IByteStorage`, np. `MemoryBytes` z pliku
  wkompilowanego w firmware) i `PcmPlayer` (dokłada próbki w `update()`);
  ESP32: `I2sPcmOutput` (I2S z kodekiem albo wzmacniaczem I2S, sterowanie
  wzmacniaczem z GPIO), `Es8311Codec` (głośność 0,5 dB na krok, 100% to
  -10 dB, bo głośniej przesterowuje NS4150) przez `LegacyI2cRegisters` albo
  `MasterI2cRegisters`, `DacPcmOutput` (8-bitowy DAC ESP32 z DMA w pierścieniu,
  zegar APLL, łagodny start i stop bez pyknięcia); `audio()` na płytkach
  JC1060, JC8012 (ES8311 + NS4150), ESP32-S3 480x480 (wzmacniacz I2S) i CYD
  (DAC, GPIO26) po włączeniu `audio = true`; PC: `PcPcmOutput` (liczy ramki
  w tempie częstotliwości próbkowania, bez dźwięku),
- sieć zdalna przez port szeregowy (`brick/core/network`): `SerialPacketLink`
  (niezawodne pakiety: ramki SLIP, CRC-16, potwierdzenia, selektywne
  powtarzanie z NAK, synchronizacja po restarcie którejkolwiek strony),
  `RemoteNetworkDevice` dla koprocesora Wi-Fi i `RemoteNetworkHost` dla
  procesora aplikacji, który dostaje zwykłe interfejsy sieciowe BRICK
  (stacja i hotspot Wi-Fi, DNS, połączenia TCP, nasłuch TCP, gniazdo UDP)
  wykonywane przez koprocesor; test `brick_remote_network_tests` także na
  linii psującej bajty,
- platforma STM32H7 (`brick::platform::stm32::h7`, nagłówki `h7/`, źródła
  `src/h7/`): zegar z HSE przez PLL1 (domyślnie 400 MHz), MPU (pamięć
  zewnętrzna write-through, pusty bank FMC zamknięty) i cache, SDRAM na FMC
  ze sprawdzeniem wzorca, panel RGB na LTDC (`LtdcDisplay`: jedna warstwa
  RGB565 na jednym lub dwóch buforach, przełączanie w przerwie pionowej,
  `IFrameBufferDisplay`), `Stm32I2cBus`, `CapacitiveTouchscreen` (FT6x36 albo
  GT911, do 5 palców), `RttSerialPort` (log przez programator SWD, SEGGER
  RTT), `Stm32Pwm` z `Stm32PwmBacklight` i `Stm32PwmBuzzer`, `I2cEeprom`,
  `Stm32SpiBus`, `SpiNorFlash` i `Stm32Uart` (UART do 12,5 Mbaud, powyżej
  zegar/16 z 8-krotnym próbkowaniem, na DMA w obie strony bez przerwań,
  zmiana prędkości w locie, liczniki błędów linii, bufory z podanej pamięci
  np. SRAM domeny D2, wznawianie zatrzymanego transferu nadawczego);
  `Stm32JpegDecoder` konwertuje ostatni pas w pełnych wierszach MCU; płytka
  ST-1656 (panel 5" 800x480 projektu
  9785) jest w prywatnym `brick-boards-private`,
- STM32H7, strumień obrazu (2026-11-28): `Stm32JpegDecoder` sam przenosi dane
  kodeka (słowami między FIFO a pamięcią, bez pętli HAL-a) i w trybie
  pasmowym konwertuje jeden pas przez DMA2D, gdy kodek wypełnia następny:
  800x480 4:2:0 w 15,4 ms zamiast 32,4 ms; `IJpegBandObserver` dostaje
  wywołanie między pasmami; `LtdcDisplay` ma do trzech buforów ramki, a
  `wait_for_vsync()` po przełączeniu, które już nastąpiło, wraca od razu;
  `LtdcDisplay::set_vsync_front_porch()` zmienia w locie wygaszanie po
  obrazie, czyli częstotliwość odświeżania przy tym samym zegarze pikseli,
- zdalna sieć (2026-11-28): `SerialPacketLink` koduje ramkę i liczy sumę w
  jednym przebiegu, a o pakiet, który nie doszedł także za drugim razem,
  pyta ponownie z `poll()` (przy pełnym oknie drugiej strony łącze stało do
  końca czasu retransmisji); `RemoteNetworkDevice` czyta połączenie po
  cztery pakiety naraz,
- nowy program dla koprocesora przez łącze (2026-11-28): interfejs
  `IFirmwareUpdate` (`brick/interfaces/system`: `begin()`, `write()`,
  `finish()`, `abort()`, `restart()`, `description()`); `EspFirmwareUpdate`
  (ESP-IDF: obraz trafia do drugiej partycji programu, sektory są kasowane w
  miarę zapisu, `finish()` sprawdza obraz, a program, który nie wywoła
  `confirm()`, bootloader zastępuje poprzednim); w zdalnej sieci
  `RemoteNetworkHost::update()` wysyła obraz koprocesorowi
  (`RemoteNetworkDevice` z `update` w konfiguracji), wyprzedzając jego zapis
  najwyżej o dwa pakiety, i podaje nazwę programu, który koprocesor
  uruchomił; test także na linii psującej bajty,
- `HttpServer` przyjmuje treść większą niż bufor zapytania (np. wysyłany
  plik) kawałkami: `IHttpHandler::body_sink()` wskazuje `IHttpBodySink`,
  który bierze ją w tempie, w jakim nadąża (`take()`), i odpowiada po końcu
  albo po przerwaniu (`finish()`); `HttpRequest::content_type`,
- dokumentacja: README opisuje funkcje, platformy i płytki (tabele), wersja
  polska w `README.pl.md`, `CLAUDE.md` z mapą repozytoriów BRICK, miejscem
  na kod, komendami i zasadami,
- `NorFlashCatalog` (`brick/core/storage`): producent, model i rozmiar
  pamięci NOR z jej ID JEDEC; tabela układów do rozszerzania, w niej oba
  układy spotkane na ST-1656 (Winbond W25Q64, EF 40 17, i Fudan FM25Q64,
  A1 40 17); rozmiar nieznanego modelu z bajtu pojemności; sterowniki nadal
  nie sprawdzają ID, a diagnostyka nazywa układ,

### Changed (wydajność grafiki, bez zmiany API)

- ILI9341: `draw_buffer()` wraca po skopiowaniu pikseli do buforów DMA,
  ostatnie transfery idą w tle (kolejna operacja na nie czeka); wiersze
  z paddingiem są pakowane w pełne transfery 4 KB; zamiana bajtów słowami
  32-bit,
- MIPI DSI: pełna klatka jest kopiowana do ukrytego bufora przez PPA (2D-DMA)
  zamiast `memcpy` CPU, a klatka narysowana w buforze skanowania jest
  pokazywana bez kopii; przy obrocie PPA obraca tylko rysowany obszar, prosto
  do bufora skanowania (bez dwóch dodatkowych buforów pełnoekranowych
  w PSRAM, CPU nie obraca całego ekranu przy każdej zmianie); po częściowym
  transferze sterownik czeka tylko na koniec DMA, nie na kolejne odświeżenie;
  konstruktor nie potrzebuje już `IMemoryProvider`; `dma_alignment_bytes` to
  linia cache L2 (było stałe 64); JC1060 1024x600: `fill_area()` całego ekranu
  429 → 3,5 ms, 15 pasów z SRAM 118 → 2,9 ms (CPU 98% → 23%), LVGL PARTIAL
  pełna klatka 330 → 41 ms, kopia pełnej klatki z PSRAM bez udziału CPU,
- JC1060: zegar pikseli 52 MHz (odświeżanie 59 Hz zamiast 45 Hz),
- `LvglDisplayAdapter`: flush jest asynchroniczny (`flush_wait_cb` LVGL):
  przy dwóch buforach LVGL renderuje kolejny obszar, gdy DMA wysyła
  poprzedni; w trybie DIRECT z buforami skanowania jeden page flip na klatkę,
  a czekanie na VSYNC dopiero przed następnym rysowaniem (ESP32-S3 480x480:
  klatka z czterema zmienionymi obszarami 94 → 23,5 ms),
- `AssetStreamer::stream()` przy wyświetlaczu asynchronicznym czyta kolejny
  pas do drugiej połowy bufora, gdy poprzedni jest wysyłany;
  `stream_to_buffer()` czyta upakowane wiersze wprost do bufora docelowego
  (bez kopii przez scratch),
- `Screen::fill()` zapisuje dwa piksele naraz (ESP32-S3: ×2 wobec `-O2`),
  `Screen::draw_text()` przycina glif raz i odwiedza tylko zapalone piksele
  (kolejny bit jedną instrukcją, NSAU/CLZ), zamiast sprawdzać każdy piksel
  (ESP32-S3: ×1,7 wobec `-O2`),
- `PartitionAssetSource` mapuje partycję w `begin()` i czyta assety przez
  cache flasha (`memcpy`) zamiast `esp_partition_read()`, który przesyła
  najwyżej 64 bajty na komendę i wstrzymuje cache obu rdzeni; bez miejsca
  w MMU zostaje `esp_partition_read()`,
- SSD1963: piksele idą jedną serią (CS i RS ustawione raz), trzy zapisy
  portu na bajt zamiast sześciu,
- ST7701S: `wait_for_transfer_complete()` bez semafora (esp_lcd kopiuje
  synchronicznie),
- ST7789 (ESP8266): własne wysyłanie pikseli zamiast `pushImage()` TFT_eSPI;
  `draw_buffer()` wypełnia jedną połowę bufora HSPI, gdy druga jest wysyłana,
  i zamienia bajty słowami 32-bit; `submit_buffer()` wraca po pierwszych
  64 bajtach, a resztę wysyła przerwanie HSPI (`async_transfer`), więc
  wywołujący przygotowuje w tym czasie kolejny bufor (bufor w DRAM,
  wyrównany do słowa; inny idzie od razu jak w `draw_buffer()`); ESP-12F
  240x240, SPI 40 MHz: benchmark SPI 15,9 → 31,8 fps (z flashem QIO
  80 MHz), obraz z flasha przez `AssetStreamer` 62,3 → 30,5 ms,

### Fixed

- ESP8266: `Esp8266TcpListener::listen()` ustawia `SO_REUSEADDR`; bez tego
  zamknięte połączenia na porcie (TIME_WAIT, 2 minuty) blokowały ponowne
  nasłuchiwanie (`busy`), np. gdy po stronie konfiguracji Wi-Fi na porcie 80
  startuje inna strona,
- ESP32-P4 (JC1060, JC8012): Wi-Fi przez ESP32-C6 nie startowało
  („Transport not initialized”): konstruktor esp_hosted leży w pliku
  obiektowym, do którego nic się nie odwołuje, więc linker go pomijał;
  `EspWifi::begin()` wywołuje teraz `esp_hosted_init()`; przy firmware C6
  2.3.0 (fabryczny na płytkach Guition) skan był zawsze pusty, bo C6 nie zna
  odczytu wyników po jednym rekordzie: `EspWifiStation` czyta wtedy całą
  listę,
- ESP32-P4 JC8012: firmware C6 2.1.0 ignoruje ustawienia hotspotu (odpowiada
  OK i zostawia własny, otwarty hotspot `ESP_xxxxxx`); `EspWifiAccessPoint`
  sprawdza teraz ustawienia po zapisie, taki hotspot zamyka i zwraca
  `not_supported`, zamiast zostawić otwartą stronę konfiguracji,
- ESP32 (widziane na CYD i na ESP32-S2, koprocesorze ST-1656): hotspot
  włączony przy działającej stacji Wi-Fi zostawał w stanie `down`.
  Ustawienia hotspotu restartują go (`AP_STOP`, `AP_START`), a drugie
  `AP_START` było pomijane. Adres hotspotu był wtedy niedostępny (0.0.0.0),
  a strona konfiguracji Wi-Fi nie uruchamiała swojego DNS-a
  przechwytującego. `EspWifiAccessPoint` pamięta teraz, że hotspot ma
  działać, od `start()` do `stop()`,
- ILI9341: oczekiwanie na transfer SPI ma limit czasu, a kolejkowane
  deskryptory SPI nie leżą już na stosie (po błędzie DMA czytał nadpisaną pamięć),
- GT911: flaga nowej próbki jest czyszczona po odczycie punktów,
- MIPI DSI: flaga odświeżenia współdzielona z przerwaniem jest atomowa,
- ST7701S: po page flipie `wait_for_vsync()` mógł wrócić od razu przez VSYNC
  sprzed flipu, a rysowanie trafiało do bufora wciąż na ekranie,
- ST7701S: flip pod koniec klatki (DMA czyta z wyprzedzeniem i minęło już
  koniec bufora) wchodzi dopiero klatkę później, a stary bufor jest wysyłany
  jeszcze raz; `wait_for_vsync()` czekał na jeden VSYNC i LVGL w trybie DIRECT
  rysował w buforze na ekranie (artefakty w demo benchmarku); po takim flipie
  czeka teraz dwa VSYNC,
- MIPI DSI: przy obrocie PPA czasem nie kończy kopii obszaru (na JC8012
  przy 90° z obszarami LVGL od kilkudziesięciu do kilkuset pikseli; esp_lcd
  przyjmuje je bez błędu), a blokujące wywołanie czekało bez końca: demo
  benchmarku w trybie PARTIAL stawało po kilku do kilkuset klatkach; sterownik
  czeka teraz z limitem 200 ms, loguje taki obszar i do końca spóźnionej kopii
  kopiuje przez CPU,
- MIPI DSI: PPA zawieszało się na stałe także przy obrocie 0, na niektórych
  blokach: obejście DIG-734 w ESP-IDF (do 5.5.5) obejmuje tylko blok, którego
  ostatnia jednostka (64 × 16 pikseli) ma mniej niż 1536 bitów, a na JC8012
  (rev 1.3) stawały też 198x256, 198x80 (6 × 16 pikseli, 1536 bitów)
  i 135x127 (7 × 15, 1680 bitów); po kilku do kilkunastu minutach pracy
  wszystkie kopie szły przez CPU (demo benchmarku: 31 → 18 fps); sterownik
  dzieli teraz każdy blok z ostatnią jednostką do 2048 bitów na pasy, dla
  których ESP-IDF włącza obejście (przy obrocie 90/270 jak dotąd: pasy,
  dla których jego decyzja jest właściwa); timeout przy pełnej kolejce kopii
  też jest logowany, z rozmiarem i adresami kopii, która utknęła,
- adapter LVGL w trybie DIRECT pokazywał bufor i czekał na VSYNC po każdym
  zmienionym obszarze, a nie raz na klatkę,
- `AssetStreamer` czyta assety z paddingiem wierszy (stride większy niż
  szerokość) wiersz po wierszu zamiast z przesunięciem,
- `FreeRtosTime::delay_ms()`: przy domyślnym takcie 100 Hz opóźnienie 1–9 ms
  dawało 0 taktów i nie usypiało zadania; pętla z `delay_ms(1)` zajmowała
  rdzeń w 100% i głodziła zadanie IDLE (ostrzeżenia task watchdog na CYD);
  każde niezerowe opóźnienie śpi teraz co najmniej jeden takt, a `millis()`
  liczy z `esp_timer` (dokładnie przy każdym `CONFIG_FREERTOS_HZ`),
- `PartitionAssetSource(const esp_partition_t*)`: `begin()` nie zastępuje już
  podanej partycji pierwszą partycją danych (szukał po pustej etykiecie),
  a odczyt za końcem partycji jest odrzucany także przy dużym przesunięciu,
- host USB STM32: przełączanie VBUS po odłączeniu urządzenia nie używa
  niezdefiniowanego pinu zasilania,
- WAV bez bajtu wyrównania po ostatnim chunku jest akceptowany; BMP
  z uszkodzonymi wymiarami nie przepełnia obliczeń offsetów,
- adapter LVGL zachowuje błąd wysyłania obrazu (`flush_status()`),
- `Stm32PwmBacklight` implementuje `IBacklight`,
- porównania czasu są odporne na przepełnienie licznika milisekund,
- linia bazowa i przesunięcie glifów w generowanych fontach.

## [0.2.1] - 2026-08-21

### Fixed

- poprawiono kolejność bajtów RGB565 podczas transmisji do ILI9341,
- wyłączono nieobsługiwane wewnętrzne podciąganie dla wejściowych GPIO ESP32,
- ustabilizowano obsługę dotyku XPT2046 na profilach CYD.

### Tests

- zweryfikowano profile CYD z PSRAM i bez PSRAM,
- dodano testy assetów z oddzielnej partycji flash oraz benchmark pełnego framebufferu.

## [0.2.0] - 2026-08-17

### Added

- obsługę wyświetlaczy i dotyku dla paneli JC1060 1024x600 na ESP32-P4,
- profile ST7701S RGB 480x480 i GT911 dla ESP32-S3,
- profile CYD z ILI9341 i XPT2046 dla ESP32-WROOM-32,
- adaptery ST7789 i przycisku GPIO dla ESP8266,
- interfejsy wyświetlacza, dotyku, podświetlenia, audio i systemu plików,
- dekodery BMP/WAV oraz prezentację obrazów dla LVGL,
- zewnętrzne repozytorium aplikacji testowych `brick-test-apps`.

### Changed

- uporządkowano profile sprzętowe według platform i wariantów układów,
- profile CYD przeniesiono do `platforms/esp32/.../wroom32/profiles`.

### Documentation

- dodano dokumentację architektury i procesu wersjonowania,
- przykłady sprzętowe opisano w `examples/README.md` i przeniesiono do osobnego repozytorium.
