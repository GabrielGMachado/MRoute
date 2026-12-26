#include <stdbool.h>
#include <stddef.h>

// Dígito verificador do EAN-13: pesos 1 e 3 alternados, soma múltipla de 10.
bool valid_barcode(const char *code, size_t code_len) {
    if (code_len != 13) return false;
    int sum = 0;
    for (size_t i = 0; i < 13; i++) {
        if (code[i] < '0' || code[i] > '9') return false;
        sum += (code[i] - '0') * (i % 2 ? 3 : 1);
    }
    return sum % 10 == 0;
}
