#pragma once

#include <chrono>
#include <optional>

class Timer {
private:
    using Relogio = std::chrono::steady_clock;
    std::optional<Relogio::time_point> inicio;

public:
    std::optional<std::chrono::milliseconds> atualizar(bool punhoFechado) {
        if (punhoFechado) {
            if (!inicio) {
                inicio = Relogio::now();
            }
            return std::nullopt;
        }

        if (!inicio) {
            return std::nullopt;
        }

        const auto duracao = std::chrono::duration_cast<std::chrono::milliseconds>(
            Relogio::now() - *inicio);
        inicio.reset();
        return duracao;
    }

    void cancelar() {
        inicio.reset();
    }
};
