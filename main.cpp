#include <opencv2/opencv.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <vector>

#include "Camera.h"
#include "DetectorPalma.h"
#include "EstimadorMao.h"
#include "Estatisticas.h"
#include "Morse.h"
#include "Pontuacao.h"
#include "Som.h"
#include "Timer.h"
#include "Interface.h"

using namespace std;

float distancia(cv::Point2f a, cv::Point2f b) {
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y));
}

constexpr char simboloMorse(std::chrono::milliseconds duracao) {
    constexpr std::chrono::milliseconds limiar{350};
    if (duracao < limiar) {
        return '.';
    }
    return '-';
}

int main() {
    Camera camera(0);
    const bool cameraDisponivel = camera.aberta();
    DetectorPalma detPalma("models/palm_detection_mediapipe_2023feb.onnx");
    EstimadorMao estMao("models/handpose_estimation_mediapipe_2023feb.onnx");

    using Relogio = std::chrono::steady_clock;
    constexpr std::chrono::milliseconds tempoConfirmacao{1000};
    constexpr string_view alfabeto = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    string letrasSorteadas(alfabeto);
    array<string_view, 5> palavras = {"SOL", "LUA", "MAR", "CASA", "VENTO"};
    mt19937 sorteio(random_device{}());

    enum class Modo { menu, letrasEmOrdem, letrasAleatorias, palavras, estatisticas };
    constexpr array<Modo, 3> modosDeJogo = {Modo::letrasEmOrdem, Modo::letrasAleatorias, Modo::palavras};
    Modo modo = Modo::menu;
    bool treinamento = true;
    size_t rodada = 0;
    size_t posicaoLetra = 0;
    const auto alvoAtual = [&]() -> string_view {
        if (modo == Modo::palavras) {
            return palavras[rodada];
        }
        const string_view letras = modo == Modo::letrasAleatorias ? string_view(letrasSorteadas) : alfabeto;
        return letras.substr(rodada, 1);
    };
    const auto embaralharProximaRodada = [&sorteio](auto& lista) {
        const auto ultimo = lista.back();
        shuffle(lista.begin(), lista.end(), sorteio);
        if (lista.size() > 1 && lista.front() == ultimo) {
            uniform_int_distribution<size_t> outraPosicao(1, lista.size() - 1);
            swap(lista.front(), lista[outraPosicao(sorteio)]);
        }
    };
    const auto avancarAlvo = [&]() {
        ++rodada;
        const size_t quantidadeDeAlvos = modo == Modo::palavras ? palavras.size() : alfabeto.size();
        if (rodada < quantidadeDeAlvos) {
            return;
        }

        rodada = 0;
        if (modo == Modo::palavras) {
            embaralharProximaRodada(palavras);
        } else if (modo == Modo::letrasAleatorias) {
            embaralharProximaRodada(letrasSorteadas);
        }
    };

//    Timer timer;
  
    string candidato, ultimoRegistrado = "neutro";
    int contagem = 0;
    constexpr int FRAMES = 5;
    

    Pontuacao pontuacao;
    Estatisticas estatisticas;
    Som som;
    

    std::optional<Relogio::time_point> inicioConfirmacao;
    string sequenciaMorse;
    string textoMorse;
    bool mostrarAcerto = false;
    cv::Mat frame;
    const cv::Size tamanhoPainel(640, 480);
    Interface ui("Morse Gestos", tamanhoPainel);
    if (!ui.setImagem("assets/fundobranco.png")) {
        std::cout << "Imagem nao foi encontrada\n";
    }
    const cv::Mat iconeAcerto = cv::imread("assets/acerto.png", cv::IMREAD_UNCHANGED);

    while (true) {
        const bool leuQuadro = cameraDisponivel && camera.ler(frame);
        const bool jogando = modo != Modo::menu && modo != Modo::estatisticas;
        bool maoDetectada = false;
        string gesto = "neutro";
        float certeza = 0.0f;

        if (jogando && leuQuadro) {
            detPalma.detectar(frame);
            certeza = detPalma.getMelhor();
        }

        if (certeza > DetectorPalma::confiancaMinima) {
            maoDetectada = estMao.estimar(frame, detPalma.getCx(), detPalma.getCy(),
                                        detPalma.getW(), detPalma.getH(), detPalma.getPontos());

            detPalma.drawRect(frame);
            detPalma.drawPoints(frame);

            if (maoDetectada) {
                estMao.drawEsqueleto(frame);

                vector<cv::Point2f> p = estMao.getPontos();
                bool polegar   = distancia(p[4], p[17]) > distancia(p[3], p[17]) * 1.1f;
                bool indicador = distancia(p[8], p[0])  > distancia(p[6], p[0]);
                bool medio     = distancia(p[12], p[0]) > distancia(p[10], p[0]);
                bool anelar    = distancia(p[16], p[0]) > distancia(p[14], p[0]);
                bool minimo    = distancia(p[20], p[0]) > distancia(p[18], p[0]);
                int dedos = polegar + indicador + medio + anelar + minimo;
                const bool punhoFechado = dedos == 0;

                /*if (const auto duracao = timer.atualizar(punhoFechado)) {
                    const char simbolo = simboloMorse(*duracao);
                    sequenciaMorse += simbolo;
                    mostrarAcerto = false;
                    textoMorse = "Ultimo gesto: " + string(1, simbolo) +
                                 " (" + to_string(duracao->count()) + " ms)";
                }

                if (dedos == 5 && !sequenciaMorse.empty()) {
                    const auto agora = Relogio::now();
                    if (!inicioConfirmacao) {
                        inicioConfirmacao = agora;
                    }
                    if (agora - *inicioConfirmacao >= tempoConfirmacao) {
                        const string_view alvo = alvoAtual();
                        const auto caractere = Morse::decodificar(sequenciaMorse);
                        mostrarAcerto = caractere && *caractere == alvo[posicaoLetra];
                        som.tocar(mostrarAcerto);
                        if (!mostrarAcerto) {
                            estatisticas.registrarErro();
                        }
                        if (!caractere) {
                            textoMorse = "Sequencia invalida. Tente de novo.";
                        } else if (!mostrarAcerto) {
                            textoMorse = "Voce fez " + string(1, *caractere) +
                                         ". Tente " + alvo[posicaoLetra] + ".";
                        } else {
                            pontuacao.registrarAcerto();
                            estatisticas.registrarAcerto();
                            ++posicaoLetra;
                            if (posicaoLetra == alvo.size()) {
                                textoMorse = "Acertou: " + string(alvo);
                                avancarAlvo();
                                posicaoLetra = 0;
                            } else {
                                textoMorse = "Letra certa: " + string(1, *caractere);
                            }
                        }
                        sequenciaMorse.clear();
                        inicioConfirmacao.reset();
                    }*/
		if (dedos == 0) gesto = "punho";
                else if (dedos == 5) gesto = "aberta";
                else if (polegar && dedos == 1) gesto = "joinha";

                /*} else {
                    inicioConfirmacao.reset();
                }*/
            }
        }

       /* if (!maoDetectada) {
            timer.cancelar();
            inicioConfirmacao.reset();
        }*/

	        // Filtro: o gesto precisa durar FRAMES seguidos (sem mão conta como neutro)
        if (gesto == candidato) contagem++;
        else { candidato = gesto; contagem = 1; }

        if (jogando && contagem == FRAMES) {
            if (gesto == "punho" && ultimoRegistrado == "neutro") {
                sequenciaMorse += '.';
                mostrarAcerto = false;
                textoMorse = "Ultimo gesto: .";
            } else if (gesto == "aberta" && ultimoRegistrado == "neutro") {
                sequenciaMorse += '-';
                mostrarAcerto = false;
                textoMorse = "Ultimo gesto: -";
            } else if (gesto == "joinha" && ultimoRegistrado == "neutro" && !sequenciaMorse.empty()) {
                const string_view alvo = alvoAtual();
                const auto caractere = Morse::decodificar(sequenciaMorse);
                mostrarAcerto = caractere && *caractere == alvo[posicaoLetra];
                som.tocar(mostrarAcerto);
                if (!mostrarAcerto) {
                    estatisticas.registrarErro();
                }
                if (!caractere) {
                    textoMorse = "Sequencia invalida. Tente de novo.";
                } else if (!mostrarAcerto) {
                    textoMorse = "Voce fez " + string(1, *caractere) +
                                 ". Tente " + alvo[posicaoLetra] + ".";
                } else {
                    pontuacao.registrarAcerto();
                    estatisticas.registrarAcerto();
                    ++posicaoLetra;
                    if (posicaoLetra == alvo.size()) {
                        textoMorse = "Acertou: " + string(alvo);
                        avancarAlvo();
                        posicaoLetra = 0;
                    } else {
                        textoMorse = "Letra certa: " + string(1, *caractere);
                    }
                }
                sequenciaMorse.clear();
            }
            ultimoRegistrado = gesto;   // só registra de novo depois de passar pelo neutro
        }

        if (!leuQuadro) {
            frame = cv::Mat::zeros(tamanhoPainel, CV_8UC3);
            cv::putText(frame, "Camera indisponivel", {24, 45}, cv::FONT_HERSHEY_SIMPLEX,
                        0.8, cv::Scalar(255, 255, 255), 2);
        } else if (jogando) {
            cv::putText(frame, cv::format("Certeza: %.0f%%", certeza * 100), {10, 30},
                        cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(0, 255, 255), 2);
        }

        ui.montar(frame);
        const string recorde = "Recorde: " + to_string(pontuacao.getRecorde());
        const string dificuldade = treinamento ? "Treinamento" : "Desafio";
        if (modo == Modo::menu) {
            ui.escreverNoPainel("Morse Gestos", {24, 90}, 1.4, 3);
            ui.escreverNoPainel("1 - Letras em ordem alfabetica", {24, 150});
            ui.escreverNoPainel("2 - Letras aleatorias", {24, 195});
            ui.escreverNoPainel("3 - Palavras", {24, 240});
            ui.escreverNoPainel("4 - Estatisticas", {24, 285});
            ui.escreverNoPainel("T - Treinamento    D - Desafio    Q - Sair", {24, 339}, 0.65);
            ui.escreverNoPainel("Dificuldade: " + dificuldade, {24, 377});
            ui.escreverNoPainel(recorde, {24, 423});
        } else if (modo == Modo::estatisticas) {
            ui.escreverNoPainel("M - Menu    Q - Sair", {24, 35}, 0.65);
            ui.escreverNoPainel("Estatisticas", {24, 115}, 1.4, 3);
            ui.escreverNoPainel("Total de acertos: " +
                                to_string(estatisticas.getTotalAcertos()), {24, 185});
            ui.escreverNoPainel("Total de erros: " +
                                to_string(estatisticas.getTotalErros()), {24, 235});
            ui.escreverNoPainel("Mais erros em uma partida: " +
                                to_string(estatisticas.getMaiorErrosEmPartida()), {24, 285});
            ui.escreverNoPainel(recorde, {24, 335});
            if (!estatisticas.foramSalvas()) {
                ui.escreverNoPainel("Falha ao salvar estatisticas.", {24, 391}, 0.7, 2, {40, 40, 155});
            }
        } else {
            ui.escreverNoPainel("M - Menu    Q - Sair", {24, 35}, 0.65);
            ui.escreverNoPainel(dificuldade, {430, 35}, 0.65);
            ui.escreverNoPainel("Pontos: " + to_string(pontuacao.getPontos()) +
                                "    " + recorde, {24, 75}, 0.75);
            if (!pontuacao.recordeSalvo()) {
                ui.escreverNoPainel("Erro ao salvar recorde", {345, 75}, 0.65, 2, {40, 40, 155});
            } else if (pontuacao.superouRecorde()) {
                ui.escreverNoPainel("Novo recorde!", {345, 75}, 0.75, 2, {45, 110, 25});
            }

            ui.escreverNoPainel(modo == Modo::palavras ? "Palavra" : "Letra", {24, 113});
            const string_view alvo = alvoAtual();
            const char letraAtual = alvo[posicaoLetra];
            ui.escreverNoPainel(string(alvo), {24, 185}, 2.1, 3);
            if (modo == Modo::palavras) {
                ui.escreverNoPainel("Proxima: " + string(1, letraAtual) +
                                    " (" + to_string(posicaoLetra + 1) + "/" +
                                    to_string(alvo.size()) + ")", {24, 225});
            }
            if (treinamento) {
                const auto codigoEsperado = Morse::codificar(letraAtual);
                ui.escreverNoPainel("Morse esperado: " + string(codigoEsperado.value_or("?")), {24, 270});
            }
            ui.escreverNoPainel("Sua sequencia: " + sequenciaMorse, {24, 310},
                                0.8, 2, cv::Scalar(165, 80, 20));
            ui.escreverNoPainel(textoMorse, {24, 348}, 0.7);
            if (mostrarAcerto) {
                ui.desenharIcone(iconeAcerto, {548, 318});
            }
            ui.escreverNoPainel("Punho rapido: ponto (.)   Mao aberta: traco (-)", {24, 402}, 0.65);
            ui.escreverNoPainel("Outro gesto entre simbolos. Joinha para confirma a letra.", {24, 430}, 0.65);
        }

        const int tecla = ui.mostrar();
        if (tecla == 'q' || tecla == 'Q') break;
        if (tecla == 'm' || tecla == 'M') {
            modo = Modo::menu;
        } else if (modo == Modo::menu && (tecla == 't' || tecla == 'T')) {
            treinamento = true;
        } else if (modo == Modo::menu && (tecla == 'd' || tecla == 'D')) {
            treinamento = false;
        } else if (tecla == '4' && modo == Modo::menu) {
            modo = Modo::estatisticas;
        } else if (tecla >= '1' && tecla <= '3') {
            const Modo escolhido = modosDeJogo[tecla - '1'];
            if (escolhido == modo) {
                continue;
            }

            modo = escolhido;
            if (modo == Modo::palavras) {
                shuffle(palavras.begin(), palavras.end(), sorteio);
            } else if (modo == Modo::letrasAleatorias) {
                shuffle(letrasSorteadas.begin(), letrasSorteadas.end(), sorteio);
            }
            pontuacao.iniciarPartida();
            estatisticas.iniciarPartida();
            rodada = 0;
            posicaoLetra = 0;
            sequenciaMorse.clear();
            textoMorse.clear();
            mostrarAcerto = false;
            inicioConfirmacao.reset();
         //   timer.cancelar();
	    candidato.clear();
            ultimoRegistrado = "neutro";
            contagem = 0;
        }
    }
    return 0;
}
