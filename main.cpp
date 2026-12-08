#include <opencv2/opencv.hpp>
#include <chrono>
#include <iostream>
#include <string>
#include <vector>

#include "Camera.h"
#include "DetectorPalma.h"
#include "EstimadorMao.h"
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
    DetectorPalma detPalma("models/palm_detection_mediapipe_2023feb.onnx");
    EstimadorMao estMao("models/handpose_estimation_mediapipe_2023feb.onnx");

    if (!camera.aberta()) return 1;

    Timer timer;
    string textoDuracao;
    cv::Mat frame;
    Interface ui("Morse Gestos", cv::Size(640, 480));
    if(!ui.setImagem("assets/fundobranco.png")) std::cout << "Imagem nao foi encontrada" << std::endl;    

    while (true) {
        if (!camera.ler(frame)) {
            timer.cancelar();
            continue;
        }

        detPalma.detectar(frame);
        float certeza = detPalma.getMelhor();
        bool maoDetectada = false;

        if (certeza > 0.7f) {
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

                if (const auto duracao = timer.atualizar(punhoFechado)) {
                    const char simbolo = simboloMorse(*duracao);
                    textoDuracao = "Morse: " + string(1, simbolo) +
                                   " (" + to_string(duracao->count()) + " ms)";
                }

                string gesto = to_string(dedos) + " dedos";
                if (punhoFechado) gesto = "Punho fechado";
                else if (dedos == 5) gesto = "Mao aberta";
                else if (polegar && dedos == 1) gesto = "Joinha";
                else if (indicador && dedos == 1) gesto = "Apontando";
                else if (indicador && medio && dedos == 2) gesto = "Paz";
                else if (indicador && minimo && dedos == 2) gesto = "Rock";

                cv::Point pos((int)p[0].x - 40, (int)p[0].y + 40);
                cv::putText(frame, gesto, pos, cv::FONT_HERSHEY_SIMPLEX, 1.0, cv::Scalar(0, 0, 0), 5);
                cv::putText(frame, gesto, pos, cv::FONT_HERSHEY_SIMPLEX, 1.0, cv::Scalar(0, 255, 0), 2);
            }
        }

        if (!maoDetectada) {
            timer.cancelar();
        }

        cv::putText(frame, cv::format("Certeza: %.0f%%", certeza * 100), cv::Point(10, 30),
                    cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(0, 255, 255), 2);
        if (!textoDuracao.empty()) {
            cv::putText(frame, textoDuracao, cv::Point(10, 60),
                        cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(0, 255, 255), 2);
        }
	ui.montar(frame);
	int key = ui.mostrar();
	if (key == 'q') break;
    }
    return 0;
}
