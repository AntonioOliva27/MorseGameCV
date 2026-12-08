#pragma once

#include <optional>
#include <string_view>
#include <unordered_map>

namespace Morse {

namespace detalhe {

inline const auto& tabela() {
    static const std::unordered_map<std::string_view, char> entradas = {
        {".-", 'A'},   {"-...", 'B'}, {"-.-.", 'C'}, {"-..", 'D'},
        {".", 'E'},    {"..-.", 'F'}, {"--.", 'G'},  {"....", 'H'},
        {"..", 'I'},   {".---", 'J'}, {"-.-", 'K'},  {".-..", 'L'},
        {"--", 'M'},   {"-.", 'N'},   {"---", 'O'},  {".--.", 'P'},
        {"--.-", 'Q'}, {".-.", 'R'},  {"...", 'S'},  {"-", 'T'},
        {"..-", 'U'},  {"...-", 'V'}, {".--", 'W'},  {"-..-", 'X'},
        {"-.--", 'Y'}, {"--..", 'Z'},
        {"-----", '0'}, {".----", '1'}, {"..---", '2'}, {"...--", '3'},
        {"....-", '4'}, {".....", '5'}, {"-....", '6'}, {"--...", '7'},
        {"---..", '8'}, {"----.", '9'},
    };
    return entradas;
}

}  // namespace detalhe

inline std::optional<char> decodificar(std::string_view sequencia) {
    const auto& tabela = detalhe::tabela();
    const auto entrada = tabela.find(sequencia);
    if (entrada == tabela.end()) {
        return std::nullopt;
    }
    return entrada->second;
}

inline std::optional<std::string_view> codificar(char caractere) {
    for (const auto& [sequencia, letra] : detalhe::tabela()) {
        if (letra == caractere) {
            return sequencia;
        }
    }
    return std::nullopt;
}

}  // namespace Morse
