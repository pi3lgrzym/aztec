// CLI test do weryfikacji dekodera (Linux/Windows).
// Uzycie:
//   ./aztec_cli "<base64-string>"
//   ./aztec_cli < plik.txt

#include "../src/AztecDecoder.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

int main(int argc, char** argv) {
    std::string input;
    if (argc >= 2) {
        input = argv[1];
    } else {
        std::stringstream ss;
        ss << std::cin.rdbuf();
        input = ss.str();
    }

    auto res = aztecdr::decode(input);
    if (!res.ok) {
        std::cerr << "[BLAD] " << res.error << "\n";
        return 1;
    }

    std::cout << "=== Pola dowodu rejestracyjnego ===\n";
    for (const auto& f : res.fields) {
        std::cout << f.label << ": " << f.value << "\n";
    }
    std::cout << "\n=== Surowe rozpakowane dane (" << res.raw.size() << " bajtow) ===\n";
    std::cout << res.rawText << "\n";

    // Hex dump pierwszych 256 bajtow do diagnostyki
    std::cout << "\n=== Hex dump (256 bajtow) ===\n";
    size_t n = res.raw.size() < 256 ? res.raw.size() : 256;
    for (size_t i = 0; i < n; ++i) {
        printf("%02X ", res.raw[i]);
        if ((i + 1) % 16 == 0) printf("\n");
    }
    printf("\n");
    return 0;
}
