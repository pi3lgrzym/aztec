// Dekoder kodu Aztec z polskiego dowodu rejestracyjnego pojazdu (DR).
//
// Format danych w kodzie Aztec:
//   1) Tekst UCS-2LE (UTF-16LE)
//   2) Skompresowany algorytmem NRV2E (8-bit) z biblioteki UCL
//   3) Z prefiksem 4-bajtowym = dlugosc nieskompresowanych danych (LE uint32)
//   4) Zakodowany Base64
//   5) Pola oddzielone znakiem '|'
//
// Kompresor NRV2E_8 jest zaimplementowany od podstaw na bazie publicznego algorytmu
// z biblioteki UCL 1.03 (autor: Markus F.X.J. Oberhumer, GPL-2.0+).

#include "AztecDecoder.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace aztecdr {

// ---------- Base64 ----------
static int b64val(unsigned char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

std::vector<uint8_t> base64Decode(const std::string& input) {
    std::vector<uint8_t> out;
    out.reserve(input.size() * 3 / 4);

    int buf = 0;
    int bits = 0;

    for (char c : input) {
        if (c == '=') break;                    // koniec danych base64
        int v = b64val(static_cast<unsigned char>(c));
        if (v < 0) continue;                    // ignoruj whitespace, CR/LF, smieci ze skanera
        buf = (buf << 6) | v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<uint8_t>((buf >> bits) & 0xFF));
        }
    }
    return out;
}

// ---------- Dekompresor NRV2E_8 ----------
// Implementacja na bazie ucl/n2e_d.c (GPL-2.0+, Markus F.X.J. Oberhumer).
//
// Zwraca true jesli wszystko ok i out zawiera *expectedSize* bajtow.
static bool nrv2e_decompress_8(const uint8_t* src, size_t src_len,
                               std::vector<uint8_t>& out, size_t expectedSize) {
    out.assign(expectedSize, 0);

    uint32_t bb = 0;
    size_t   ilen = 0;
    size_t   olen = 0;
    uint32_t last_m_off = 1;
    const size_t oend = expectedSize;

#define GETBIT() (                                                                  \
        ((bb = (bb & 0x7F) ? (bb << 1)                                              \
                            : (ilen < src_len ? ((uint32_t)src[ilen++] * 2 + 1)    \
                                              : (uint32_t)1))                       \
         >> 8) & 1)

    for (;;) {
        // Literal run
        while (GETBIT()) {
            if (ilen >= src_len) return false;
            if (olen >= oend) return false;
            out[olen++] = src[ilen++];
        }

        // m_off (match offset) - gamma-like coding
        uint32_t m_off = 1;
        for (;;) {
            m_off = m_off * 2 + GETBIT();
            if (m_off > 0xFFFFFF + 3) return false;
            if (GETBIT()) break;
            m_off = (m_off - 1) * 2 + GETBIT();
        }

        uint32_t m_len;
        if (m_off == 2) {
            m_off = last_m_off;
            m_len = GETBIT();
        } else {
            if (ilen >= src_len) return false;
            m_off = (m_off - 3) * 256 + src[ilen++];
            if (m_off == 0xFFFFFFFFu) {
                // koniec strumienia
                break;
            }
            m_len = (m_off ^ 0xFFFFFFFFu) & 1;
            m_off >>= 1;
            last_m_off = ++m_off;
        }

        if (m_len) {
            m_len = 1 + GETBIT();
        } else if (GETBIT()) {
            m_len = 3 + GETBIT();
        } else {
            m_len = 1;
            do {
                m_len = m_len * 2 + GETBIT();
                if (m_len >= oend) return false;
            } while (!GETBIT());
            m_len += 3;
        }

        m_len += (m_off > 0x500) ? 1 : 0;

        if (olen + m_len + 1 > oend) return false;
        if (m_off > olen) return false;

        // Kopiowanie referencji wstecz: m_len+1 bajtow (pre-decrement jak w UCL)
        size_t m_pos = olen - m_off;
        out[olen++] = out[m_pos++];
        do {
            out[olen++] = out[m_pos++];
        } while (--m_len > 0);
    }

#undef GETBIT

    out.resize(olen);
    return true;
}

// ---------- UTF-16LE -> UTF-8 ----------
static void appendUtf8(std::string& out, uint32_t cp) {
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

std::string utf16leToUtf8(const uint8_t* data, size_t lengthBytes) {
    std::string out;
    out.reserve(lengthBytes);
    size_t i = 0;
    while (i + 1 < lengthBytes) {
        uint16_t w1 = static_cast<uint16_t>(data[i]) |
                      (static_cast<uint16_t>(data[i + 1]) << 8);
        i += 2;
        uint32_t cp;
        if (w1 >= 0xD800 && w1 <= 0xDBFF && i + 1 < lengthBytes) {
            uint16_t w2 = static_cast<uint16_t>(data[i]) |
                          (static_cast<uint16_t>(data[i + 1]) << 8);
            i += 2;
            cp = 0x10000 + ((static_cast<uint32_t>(w1 - 0xD800)) << 10) +
                 (w2 - 0xDC00);
        } else {
            cp = w1;
        }
        appendUtf8(out, cp);
    }
    return out;
}

// ---------- Etykiety pol polskiego dowodu rejestracyjnego ----------
// Kolejnosc i opis pol wg specyfikacji opublikowanej w:
//   https://github.com/dex4er/drpdecompress
// (dane Polskiej Wytworni Papierow Wartosciowych)
static const std::array<const char*, 66> kFieldLabels = {
    "Identyfikator formatu",
    "Seria DR",
    "Kod terytorialny urzedu rejestrujacego",
    "Organ wydajacy (linia 1)",
    "Organ wydajacy (linia 2)",
    "Organ wydajacy (linia 3)",
    "Organ wydajacy (linia 4)",
    "A   - Numer rejestracyjny",
    "D.1 - Marka pojazdu",
    "D.2 - Typ pojazdu",
    "D.2 - Wariant",
    "D.2 - Wersja",
    "D.3 - Model pojazdu",
    "E   - Numer VIN / nadwozia / podwozia / ramy",
    "I   - Data wydania dowodu rejestracyjnego",
    "H   - Okres waznosci dowodu",
    "C.1.1 - Pelne nazwisko / nazwa posiadacza",
    "C.1.1 - Imie posiadacza",
    "C.1.1 - Nazwisko posiadacza",
    "C.1.1 - Nazwa posiadacza",
    "C.1.2 - Numer PESEL / REGON posiadacza",
    "C.1.3 - Kod pocztowy posiadacza",
    "C.1.3 - Miejscowosc posiadacza",
    "C.1.3 - Gmina posiadacza",
    "C.1.3 - Ulica posiadacza",
    "C.1.3 - Nr domu posiadacza",
    "C.1.3 - Nr mieszkania posiadacza",
    "C.2.1 - Pelne nazwisko / nazwa wlasciciela",
    "C.2.1 - Imie wlasciciela",
    "C.2.1 - Nazwisko wlasciciela",
    "C.2.1 - Nazwa wlasciciela",
    "C.2.2 - Numer PESEL / REGON wlasciciela",
    "C.2.3 - Kod pocztowy wlasciciela",
    "C.2.3 - Miejscowosc wlasciciela",
    "C.2.3 - Gmina wlasciciela",
    "C.2.3 - Ulica wlasciciela",
    "C.2.3 - Nr domu wlasciciela",
    "C.2.3 - Nr mieszkania wlasciciela",
    "F.1 - Maks. masa calkowita pojazdu (kg)",
    "F.2 - Dop. masa calkowita pojazdu (kg)",
    "F.3 - Dop. masa calkowita zespolu pojazdow (kg)",
    "G   - Masa wlasna pojazdu (kg)",
    "J   - Kategoria pojazdu",
    "K   - Numer swiadectwa homologacji typu",
    "L   - Liczba osi",
    "O.1 - Maks. masa przyczepy z hamulcem (kg)",
    "O.2 - Maks. masa przyczepy bez hamulca (kg)",
    "Q   - Stosunek mocy do masy wlasnej (kW/kg)",
    "P.1 - Pojemnosc silnika (cm3)",
    "P.2 - Maks. moc netto silnika (kW)",
    "P.3 - Rodzaj paliwa",
    "B   - Data pierwszej rejestracji",
    "S.1 - Liczba miejsc siedzacych",
    "S.2 - Liczba miejsc stojacych",
    "Rodzaj pojazdu",
    "Przeznaczenie",
    "Rok produkcji",
    "Dopuszczalna ladownosc",
    "Najwiekszy dop. nacisk osi (kN)",
    "Numer karty pojazdu",
    "Kod identyfikacyjny",
    "Rodzaj - kod",
    "Podrodzaj - kod",
    "Przeznaczenie - kod",
    "Pole 64",
    "Pole 65",
};

// Mapa: P (paliwo) -> nazwa
static std::string fuelDescription(const std::string& code) {
    if (code == "P") return code + "  (benzyna)";
    if (code == "D") return code + "  (olej napedowy)";
    if (code == "M") return code + "  (mieszanka paliwo-olej)";
    if (code == "LPG") return code + " (gaz plynny propan-butan)";
    if (code == "CNG") return code + " (gaz ziemny sprezony - metan)";
    if (code == "H") return code + "  (wodor)";
    if (code == "LNG") return code + " (gaz ziemny skroplony - metan)";
    if (code == "BD") return code + " (biodiesel)";
    if (code == "E85") return code + " (etanol)";
    if (code == "EE") return code + " (energia elektryczna)";
    if (code == "999") return code + " (inne)";
    return code;
}

// Splituje surowy bufor UTF-16LE po znaku '|' (0x7C 0x00).
static std::vector<std::string> splitFields(const std::vector<uint8_t>& buf) {
    std::vector<std::string> out;
    size_t start = 0;
    for (size_t i = 0; i + 1 < buf.size(); i += 2) {
        if (buf[i] == 0x7C && buf[i + 1] == 0x00) {
            out.push_back(utf16leToUtf8(buf.data() + start, i - start));
            start = i + 2;
        }
    }
    if (start < buf.size()) {
        size_t len = buf.size() - start;
        if (len % 2 == 1) len--;
        if (len > 0) out.push_back(utf16leToUtf8(buf.data() + start, len));
    }
    return out;
}

// ---------- Glowne API ----------
DecodeResult decode(const std::string& scannedInput) {
    DecodeResult r;

    // 1) Base64
    std::vector<uint8_t> bin = base64Decode(scannedInput);
    if (bin.size() < 8) {
        r.error = "Za malo danych po dekodowaniu base64 (otrzymano " +
                  std::to_string(bin.size()) + " bajtow). Czy to na pewno kod z dowodu rejestracyjnego?";
        return r;
    }

    // 2) Pierwsze 4 bajty = dlugosc rozpakowanych danych (little-endian)
    uint32_t expectedSize = static_cast<uint32_t>(bin[0]) |
                            (static_cast<uint32_t>(bin[1]) << 8) |
                            (static_cast<uint32_t>(bin[2]) << 16) |
                            (static_cast<uint32_t>(bin[3]) << 24);

    if (expectedSize == 0 || expectedSize > 1024 * 1024) {
        r.error = "Niepoprawny prefiks dlugosci (" + std::to_string(expectedSize) +
                  " bajtow). Format danych nie jest rozpoznany.";
        return r;
    }

    // 3) NRV2E_8 dekompresja od bajtu 4
    std::vector<uint8_t> raw;
    bool ok = nrv2e_decompress_8(bin.data() + 4, bin.size() - 4, raw, expectedSize);
    if (!ok) {
        r.error = "Blad dekompresji NRV2E. Spodziewana dlugosc: " +
                  std::to_string(expectedSize) + " bajtow, dane wejsciowe: " +
                  std::to_string(bin.size() - 4) + " bajtow.";
        return r;
    }

    r.raw = raw;
    r.rawText = utf16leToUtf8(raw.data(), raw.size());

    // 4) Parsuj pola po '|'
    std::vector<std::string> values = splitFields(raw);

    for (size_t i = 0; i < values.size(); ++i) {
        Field f;
        if (i < kFieldLabels.size()) {
            f.label = kFieldLabels[i];
        } else {
            f.label = "Pole " + std::to_string(i);
        }
        f.value = values[i];
        // Czytelniejsze paliwo
        if (i == 50 && !f.value.empty()) {
            f.value = fuelDescription(f.value);
        }
        r.fields.push_back(std::move(f));
    }

    r.ok = true;
    return r;
}

} // namespace aztecdr
