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
            tela.setTo(cv::Scalar(0, 0, 0));

            cv::Mat esquerda;
            cv::resize(frame, esquerda, metade);
            esquerda.copyTo(tela(cv::Rect(0, 0, metade.width, metade.height)));

            if (!imagemDireita.empty()){
                cv::Mat direita;
                cv::resize(imagemDireita, direita, metade);
                direita.copyTo(tela(cv::Rect(metade.width, 0, metade.width, metade.height)));
            }
        }

        int mostrar(){
	    cv::imshow(nome, tela);
	    return cv::waitKey(1);
        }
};
