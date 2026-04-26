#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <utility>

namespace aztecdr {

struct Field {
    std::string label;   // Etykieta z dowodu (np. "A - Numer rejestracyjny")
    std::string value;   // Wartość pola (UTF-8)
};

struct DecodeResult {
    bool ok = false;
    std::string error;                  // Komunikat błędu (jeśli !ok)
    std::vector<uint8_t> raw;           // Surowe rozpakowane bajty
    std::vector<Field> fields;          // Sparsowane pola
    std::string rawText;                // Surowy tekst (UTF-8) z rozpakowanego buforu
};

// Główna funkcja: wejście to surowy string ze skanera (base64).
// Zwraca strukturę z polami i surowymi danymi.
DecodeResult decode(const std::string& scannedInput);

// Pomocnicze (publiczne dla testów):
std::vector<uint8_t> base64Decode(const std::string& input);
std::string utf16leToUtf8(const uint8_t* data, size_t lengthBytes);

} // namespace aztecdr
