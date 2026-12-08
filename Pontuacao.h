#pragma once

#include <filesystem>
#include <fstream>

class Pontuacao {
    std::filesystem::path arquivo;
    int pontos = 0;
    int recorde = 0;
    bool novoRecorde = false;
    bool salvo = true;

    bool salvarRecorde() const {
        auto temporario = arquivo;
        temporario += ".tmp";

        std::ofstream saida(temporario);
        saida << recorde << '\n';
        saida.close();
        if (!saida) {
            return false;
        }

        std::error_code erro;
        std::filesystem::rename(temporario, arquivo, erro);
        return !erro;
    }

public:
    explicit Pontuacao(const std::filesystem::path& caminho = "recorde.txt") : arquivo(caminho) {
        std::ifstream entrada(arquivo);
        int valor = 0;
        if (entrada >> valor && valor > 0) {
            recorde = valor;
        }
    }

    void iniciarPartida() {
        pontos = 0;
        novoRecorde = false;
    }

    void registrarAcerto() {
        ++pontos;
        if (pontos > recorde) {
            recorde = pontos;
            novoRecorde = true;
            salvo = salvarRecorde();
        }
    }

    int getPontos() const { return pontos; }
    int getRecorde() const { return recorde; }
    bool superouRecorde() const { return novoRecorde; }
    bool recordeSalvo() const { return salvo; }
};
