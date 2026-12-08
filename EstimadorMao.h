#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include <opencv2/opencv.hpp>

class EstimadorMao {
    private:
        cv::dnn::Net redeNeural;
        cv::Mat M;                          
        cv::Mat recorte;                    
        std::vector<cv::Point2f> pontos;    
        float confianca = 0;

        
        cv::Mat inverterAfim(const cv::Mat& T) const {
            double a = T.at<double>(0, 0), b = T.at<double>(0, 1), c = T.at<double>(0, 2);
            double d = T.at<double>(1, 0), e = T.at<double>(1, 1), f = T.at<double>(1, 2);
            double det = a * e - b * d;
            double ia = e / det, ib = -b / det, id = -d / det, ie = a / det;
            double valores[6] = {ia, ib, -(ia * c + ib * f),
                                 id, ie, -(id * c + ie * f)};
            return cv::Mat(2, 3, CV_64F, valores).clone();
        }

        
        cv::Point2f aplicar(const cv::Mat& T, cv::Point2f p) const {
            return {(float)(T.at<double>(0, 0) * p.x + T.at<double>(0, 1) * p.y + T.at<double>(0, 2)),
                    (float)(T.at<double>(1, 0) * p.x + T.at<double>(1, 1) * p.y + T.at<double>(1, 2))};
        }

        
        bool recortar(const cv::Mat& frame, float cx, float cy, float w, float h,
                      const std::vector<cv::Point2f>& pontosPalma) {
            if (pontosPalma.size() < 7) return false;

        
            cv::Point2f dir = pontosPalma[2] - pontosPalma[0];
            float comprimento = std::sqrt(dir.x * dir.x + dir.y * dir.y);
            if (comprimento <= 1) return false;
            dir = dir / comprimento;

        
            float tamanho = std::max(w, h);
            cv::Point2f centro = cv::Point2f(cx, cy) + dir * (0.5f * tamanho);
            float ladoRecorte = 2.6f * tamanho;

        
            double giro = -CV_PI / 2 - std::atan2(dir.y, dir.x);
            double k = 224.0 / ladoRecorte;
            double cs = std::cos(giro) * k;
            double sn = std::sin(giro) * k;

            double valores[6] = {cs, -sn, 112 - (cs * centro.x - sn * centro.y),
                                 sn,  cs, 112 - (sn * centro.x + cs * centro.y)};
            M = cv::Mat(2, 3, CV_64F, valores).clone();

            cv::warpAffine(frame, recorte, M, cv::Size(224, 224));
            return true;
        }

    public:
        EstimadorMao(const std::string& path) {
            redeNeural = cv::dnn::readNet(path);
        }

        
        
        bool estimar(const cv::Mat& frame, float cx, float cy, float w, float h,
                     const std::vector<cv::Point2f>& pontosPalma) {
            if (!recortar(frame, cx, cy, w, h, pontosPalma)) return false;

            cv::Mat entrada;
            cv::cvtColor(recorte, entrada, cv::COLOR_BGR2RGB);
            entrada.convertTo(entrada, CV_32F, 1.0 / 255.0);
            int dims[] = {1, 224, 224, 3};
            cv::Mat blob = cv::Mat(4, dims, CV_32F, entrada.ptr<float>()).clone();

        
            redeNeural.setInput(blob);
            std::vector<cv::Mat> saidas;
            redeNeural.forward(saidas, redeNeural.getUnconnectedOutLayersNames());

            const float* pontosMao = saidas[0].ptr<float>();   // 21 x (x, y, z)
            confianca = saidas[1].ptr<float>()[0];
            if (confianca < 0.5f) return false;

        
            cv::Mat Minv = inverterAfim(M);
            pontos.clear();
            for (int i = 0; i < 21; i++) {
                cv::Point2f noRecorte(pontosMao[i * 3], pontosMao[i * 3 + 1]);
                pontos.push_back(aplicar(Minv, noRecorte));
            }
            return true;
        }

        std::vector<cv::Point2f> getPontos() const { return pontos; }
        float getConfianca() const { return confianca; }
        cv::Mat getRecorte() const { return recorte; }

        
        void drawEsqueleto(cv::Mat& frame) const {
            if (pontos.size() < 21) return;

            static const int ligacoes[21][2] = {
                {0, 1}, {1, 2}, {2, 3}, {3, 4},          
                {0, 5}, {5, 6}, {6, 7}, {7, 8},          
                {5, 9}, {9, 10}, {10, 11}, {11, 12},     
                {9, 13}, {13, 14}, {14, 15}, {15, 16},   
                {13, 17}, {0, 17}, {17, 18}, {18, 19}, {19, 20}  
            };
            for (int i = 0; i < 21; i++)
                cv::line(frame, pontos[ligacoes[i][0]], pontos[ligacoes[i][1]],
                         cv::Scalar(255, 255, 255), 2);

            for (const cv::Point2f& p : pontos)
                cv::circle(frame, p, 4, cv::Scalar(0, 0, 255), -1);

            static const int pontas[5] = {4, 8, 12, 16, 20};
            for (int i = 0; i < 5; i++)
                cv::circle(frame, pontos[pontas[i]], 7, cv::Scalar(0, 255, 0), -1);
        }
};
