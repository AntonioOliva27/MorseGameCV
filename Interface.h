#pragma once
#include <iostream>
#include <string>
#include <opencv2/opencv.hpp>

class Interface {
    private:
        std::string nome;
        cv::Size metade;
        cv::Mat imagemDireita, tela;

    public:
        Interface(const std::string& n, const cv::Size& m){
            nome = n;
            metade = m;
            tela = cv::Mat(metade.height, 2*metade.width, CV_8UC3, cv::Scalar(0, 0, 0));
        }

        bool setImagem(const std::string& nome){
            imagemDireita = cv::imread(nome);
            return !imagemDireita.empty();
        }

        void montar(const cv::Mat& frame){
            tela.setTo(cv::Scalar(255, 255, 255));

            cv::Mat esquerda;
            cv::resize(frame, esquerda, metade);
            esquerda.copyTo(tela(cv::Rect(0, 0, metade.width, metade.height)));

            if (!imagemDireita.empty()){
                cv::Mat direita;
                cv::resize(imagemDireita, direita, metade);
                direita.copyTo(tela(cv::Rect(metade.width, 0, metade.width, metade.height)));
            }
        }

        void escreverNoPainel(const std::string& texto, cv::Point posicao,
                              double escala = 0.8, int espessura = 2,
                              const cv::Scalar& cor = cv::Scalar(30, 30, 30)) {
            cv::Mat painel = tela(cv::Rect(metade.width, 0, metade.width, metade.height));
            cv::putText(painel, texto, posicao, cv::FONT_HERSHEY_SIMPLEX,
                        escala, cor, espessura, cv::LINE_AA);
        }

        void desenharIcone(const cv::Mat& imagem, cv::Point posicao) {
            const cv::Rect area(posicao, imagem.size());
            const cv::Rect limite(0, 0, metade.width, metade.height);
            if (imagem.empty() || imagem.type() != CV_8UC4 || (area & limite) != area) {
                return;
            }

            cv::Mat destino = tela(area + cv::Point(metade.width, 0));
            for (int y = 0; y < imagem.rows; ++y) {
                for (int x = 0; x < imagem.cols; ++x) {
                    const auto& origem = imagem.at<cv::Vec4b>(y, x);
                    auto& fundo = destino.at<cv::Vec3b>(y, x);
                    const float alpha = origem[3] / 255.0f;
                    for (int canal = 0; canal < 3; ++canal) {
                        fundo[canal] = cv::saturate_cast<uchar>(
                            origem[canal] * alpha + fundo[canal] * (1.0f - alpha));
                    }
                }
            }
        }

        int mostrar(){
	    cv::imshow(nome, tela);
	    return cv::waitKey(1);
        }
};
