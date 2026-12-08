#pragma once

#include <cmath>
#include <iostream>
#include <string>
#include <vector>
#include <opencv2/opencv.hpp>

class DetectorPalma {
    private:
        std::vector<cv::Point2f> ancoras;
        cv::dnn::Net redeNeural;
        std::vector<cv::Mat> saidas;
        int lado = 0, esq = 0, topo = 0;
        float cx = 0, cy = 0, w = 0, h = 0;
        std::vector<cv::Point2f> pontos;   // os 7 pontos da palma

        std::vector<cv::Point2f> gerarAncoras(){
            std::vector<cv::Point2f> lista;
            int grades[] = {24, 12};
            int porQuadrado[] = {2, 6};

            for (int g = 0; g < 2; g++)
                for (int y = 0; y < grades[g]; y++)
                    for (int x = 0; x < grades[g]; x++)
                        for (int k = 0; k < porQuadrado[g]; k++)
                            lista.push_back({(x + 0.5f) / grades[g], (y + 0.5f) / grades[g]});
            return lista;
        }

        cv::Mat prepararImagem(const cv::Mat& frame){
            int dims[] = {1, 192, 192, 3};

            lado = std::max(frame.cols, frame.rows);
            esq = (lado - frame.cols) / 2;
            topo = (lado - frame.rows) / 2;

            cv::Mat quadrada;
            cv::copyMakeBorder(frame, quadrada, topo, lado - frame.rows - topo, esq, lado - frame.cols - esq, cv::BORDER_CONSTANT, cv::Scalar(0, 0, 0));

            cv::Mat img;
            cv::resize(quadrada, img, cv::Size(192, 192));

            cv::cvtColor(img, img, cv::COLOR_BGR2RGB);
            img.convertTo(img, CV_32F, 1.0 / 255.0);

            return cv::Mat(4, dims, CV_32F, img.ptr<float>()).clone();
        }

    public:
        static constexpr float confiancaMinima = 0.6f;

        DetectorPalma(const std::string& path){
            redeNeural = cv::dnn::readNet(path);
            ancoras = gerarAncoras();
        }

        void detectar(const cv::Mat& frame){
            cv::Mat input = prepararImagem(frame);

            redeNeural.setInput(input);
            redeNeural.forward(saidas, redeNeural.getUnconnectedOutLayersNames());
        }

        float getMelhor(){
            const float* caixas = saidas[0].ptr<float>();
            const float* notas = saidas[1].ptr<float>();

            int melhor = 0;
            for (int i = 1; i < 2016; i++)
                if (notas[i] > notas[melhor]) melhor = i;

            float certeza = 1.0f / (1.0f + std::exp(-notas[melhor]));

            if (certeza > confiancaMinima){
                const float* d = caixas + melhor * 18;
                cv::Point2f anc = ancoras[melhor];

                cx = (d[0] / 192 + anc.x) * lado - esq;
                cy = (d[1] / 192 + anc.y) * lado - topo;
                w = d[2] / 192 * lado;
                h = d[3] / 192 * lado;

                pontos.clear();
                for (int j = 0; j < 7; j++){
                    float px = (d[4 + j * 2] / 192 + anc.x) * lado - esq;
                    float py = (d[5 + j * 2] / 192 + anc.y) * lado - topo;
                    pontos.push_back({px, py});
                }
            }

            return certeza;
        }

        void drawRect(cv::Mat& frame){
            cv::rectangle(
                frame,
                cv::Point((int)(cx - w / 2), (int)(cy - h / 2)),
                cv::Point((int)(cx + w / 2), (int)(cy + h / 2)),
                cv::Scalar(0, 255, 0),
                2);
        }

        std::vector<cv::Point2f> drawPoints(cv::Mat& frame){
            for (const cv::Point2f& p : pontos)
                cv::circle(frame, cv::Point((int)p.x, (int)p.y), 4, cv::Scalar(0, 0, 255), -1);
            return pontos;
        }

	std::vector<cv::Point2f> getPontos() const { return pontos; }	
	float getCx() const { return cx; }
        float getCy() const { return cy; }
        float getW()  const { return w; }
        float getH()  const { return h; }
};
