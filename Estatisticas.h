#pragma once

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>

class Estatisticas {
    std::filesystem::path arquivo;
    std::int64_t totalAcertos = 0;
    std::int64_t totalErros = 0;
    std::int64_t errosDaPartida = 0;
    std::int64_t maiorErrosEmPartida = 0;
    bool salvas = true;

    bool salvar() const {
        auto temporario = arquivo;
        temporario += ".tmp";

        std::ofstream saida(temporario);
        saida << totalErros << '\n' << maiorErrosEmPartida << '\n' << totalAcertos << '\n';
        saida.close();
        if (!saida) {
            return false;
        }

        std::error_code erro;
        std::filesystem::rename(temporario, arquivo, erro);
        return !erro;
    }

public:
    explicit Estatisticas(const std::filesystem::path& caminho = "estatisticas.txt") : arquivo(caminho) {
        std::ifstream entrada(arquivo);
        std::int64_t total = 0;
        std::int64_t maior = 0;
        if (entrada >> total >> maior && maior >= 0 && total >= maior) {
            totalErros = total;
            maiorErrosEmPartida = maior;

            // Os arquivos anteriores têm apenas os dois valores de erros.
            std::int64_t acertos = 0;
            if (entrada >> acertos && acertos >= 0) {
                totalAcertos = acertos;
            }
        }
    }

    void iniciarPartida() {
        errosDaPartida = 0;
    }

    void registrarAcerto() {
        ++totalAcertos;
        salvas = salvar();
    }

    void registrarErro() {
        ++totalErros;
        ++errosDaPartida;
        maiorErrosEmPartida = std::max(maiorErrosEmPartida, errosDaPartida);
        salvas = salvar();
    }

    std::int64_t getTotalAcertos() const { return totalAcertos; }
    std::int64_t getTotalErros() const { return totalErros; }
    std::int64_t getMaiorErrosEmPartida() const { return maiorErrosEmPartida; }
    bool foramSalvas() const { return salvas; }
};
