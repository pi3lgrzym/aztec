# Dekoder Aztec - Polski Dowod Rejestracyjny

Aplikacja w C++ z GUI Qt6 do dekodowania kodow Aztec znajdujacych sie na polskich
dowodach rejestracyjnych pojazdow. Skaner 2D wpisuje zawartosc kodu w pole tekstowe
aplikacji jak klawiatura - aplikacja automatycznie dekoduje dane i wyswietla wszystkie
pola dokumentu.

## Format danych

Polskie dowody rejestracyjne (od wersji wprowadzonej przez PWPW) koduja dane wg schematu:

1. Tekst zrodlowy (UCS-2LE / UTF-16LE) z polami rozdzielonymi znakiem `|`
2. Kompresja algorytmem **NRV2E (8-bit)** z biblioteki UCL
3. Prefiks 4-bajtowy (little-endian uint32) = dlugosc nieskompresowanych danych
4. Calosc zakodowana w **Base64**
5. Wynik osadzony w kodzie graficznym **Aztec 2D**

Aplikacja zawiera wlasna implementacje dekompresora NRV2E_8 napisana od podstaw na
podstawie publicznej specyfikacji algorytmu (UCL 1.03, autor Markus F.X.J. Oberhumer).
Nie wymaga bibliotek zewnetrznych poza Qt6.

## Funkcje

- Pole na wklejenie/zeskanowanie surowych danych Base64
- Automatyczne dekodowanie po zakonczeniu skanu (skaner zwykle dodaje Enter)
- Dekodowanie reczne (Ctrl+Enter lub przycisk)
- Wczytywanie z pliku tekstowego
- Kopiowanie zdekodowanego wyniku do schowka
- Tabelaryczny widok ~60+ pol z czytelnymi etykietami (A, B, C.1.1, D.1, E, F.1, ...)
- Dodatkowy CLI (target `aztec_cli`) do testow / skryptow

## Struktura projektu

```
aztec_dr_decoder/
  CMakeLists.txt          - glowny build (Qt6 GUI + CLI)
  src/
    main.cpp              - entry point Qt
    MainWindow.h/cpp      - okno glowne
    AztecDecoder.h/cpp    - rdzen logiki (Base64 + NRV2E_8 + parsing)
  cli_test/
    main.cpp              - prosty CLI (do diagnostyki / pipe'owania)
  README.md
```

## Budowanie - Windows

### Wariant A: Qt Creator (najprosciej)

1. Zainstaluj **Qt 6.x** z [Qt Online Installer](https://www.qt.io/download-qt-installer)
   (komponent: Qt 6.6+ z toolchainem MinGW lub MSVC)
2. Otworz `aztec_dr_decoder/CMakeLists.txt` w Qt Creator
3. Wybierz kit (np. "Desktop Qt 6.6.x MSVC2022 64-bit")
4. Build -> Run (przycisk zielony)

### Wariant B: CMake + MSVC z linii polecen

```cmd
:: Wymagane: Visual Studio 2019/2022 z C++ + Qt 6.x zainstalowany w C:\Qt
mkdir build
cd build
cmake .. -G "Visual Studio 17 2022" -A x64 ^
  -DCMAKE_PREFIX_PATH=C:\Qt\6.6.0\msvc2022_64
cmake --build . --config Release

:: Po build: wynik w build\Release\AztecDR.exe
:: Skopiuj DLL Qt:
C:\Qt\6.6.0\msvc2022_64\bin\windeployqt.exe Release\AztecDR.exe
```

### Wariant C: vcpkg (jesli wolisz)

```cmd
vcpkg install qtbase:x64-windows
mkdir build && cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE=%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake
cmake --build . --config Release
```

## Budowanie - Linux (do testow)

```bash
sudo apt install qt6-base-dev cmake g++
mkdir build && cd build
cmake ..
make -j
./AztecDR        # GUI
./aztec_cli      # CLI
```

## Uzycie skanera 2D

Wiekszosc skanerow 2D (Honeywell, Datalogic, Zebra, Newland, ...) dzialala w trybie
**HID Keyboard Wedge** - po zeskanowaniu wpisuja zawartosc kodu jak klawiatura
i konczy znakiem Enter (CR/LF).

1. Uruchom `AztecDR.exe`
2. Kliknij w pole "Surowe dane ze skanera (Base64)"
3. Zeskanuj kod Aztec z dowodu - zostanie wpisany do pola
4. Po zakonczeniu skanu (Enter ze skanera) aplikacja zdekoduje dane automatycznie
   i wyswietli pola w dolnym panelu

Jesli automatyczne dekodowanie jest wylaczone (checkbox), nacisnij **Ctrl+Enter**
lub przycisk **"Dekoduj"**.

## CLI

```bash
./aztec_cli "<base64-string>"
echo "<base64-string>" | ./aztec_cli
```

## Pole rodzaju paliwa (P.3)

Kod | Znaczenie
----|----------
P   | benzyna
D   | olej napedowy
M   | mieszanka paliwo-olej
LPG | gaz plynny propan-butan
CNG | gaz ziemny sprezony (metan)
H   | wodor
LNG | gaz ziemny skroplony (metan)
BD  | biodiesel
E85 | etanol
EE  | energia elektryczna
999 | inne

## Licencja

Implementacja dekompresora NRV2E_8 jest oparta na bibliotece UCL 1.03 (GPL-2.0+,
Markus F.X.J. Oberhumer). Z tego powodu calosc projektu jest objeta licencja
**GPL-2.0+**.

## Specyfikacja pol

Lista wszystkich pol jest opisana w pliku `src/AztecDecoder.cpp` (tablica
`kFieldLabels`). Format zgodny z dokumentacja:

> https://github.com/dex4er/drpdecompress

## Test

Dla przykladowego kodu z dokumentacji:

```
7wMAANtYAAJDAP8xAHwAQgBBAPtTADMANRq1BjbuAjMq1xY4Ep80UAD/UgBFAFoAWQC/RA5O...
```

Wynik dekodowania (skrocony):

```
Identyfikator formatu:                    XXC1
Seria DR:                                 BAS3515663
A   - Numer rejestracyjny:                RT 2104
D.1 - Marka pojazdu:                      SLEEK
D.2 - Typ pojazdu:                        TDR177Z
D.3 - Model pojazdu:                      SWAN
E   - Numer VIN:                          LCS7FED13H7DKS132
B   - Data pierwszej rejestracji:         2017-09-08
P.3 - Rodzaj paliwa:                      EE  (energia elektryczna)
Rodzaj pojazdu:                           MOTOROWER
Rok produkcji:                            2017
...
```
