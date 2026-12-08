#include <opencv2/opencv.hpp>
#include <iostream>
#include <vector>


#include "Camera.h"
#include "DetectorPalma.h"

using namespace std;

cv::Mat inverterAfim(const cv::Mat& M){
    double a = M.at<double>(0, 0), b = M.at<double>(0, 1), c = M.at<double>(0, 2);
    double d = M.at<double>(1, 0), e = M.at<double>(1, 1), f = M.at<double>(1, 2);

    double det = a * e - b * d;

    double ia = e/det, ib = -b/det, id = -d/det, ie = a/det;

    double valores[6] = {ia, ib, -(ia * c + ib*f), id, ie, -(id*c + ie*f)};

    return cv::Mat(2, 3, CV_64F, valores).clone();
}

// Aplica uma transformacao 2x3 num ponto
cv::Point2f aplicar(const cv::Mat& M, cv::Point2f p) {
    return {(float)(M.at<double>(0, 0) * p.x + M.at<double>(0, 1) * p.y + M.at<double>(0, 2)),
            (float)(M.at<double>(1, 0) * p.x + M.at<double>(1, 1) * p.y + M.at<double>(1, 2))};
}

// Distancia entre dois pontos (Pitagoras)
float distancia(cv::Point2f a, cv::Point2f b) {
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y));
}
 
int main() {

    Camera camera(0);	

    // 1. Carrega o modelo de palma
    DetectorPalma detPalma("models/palm_detection_mediapipe_2023feb.onnx");

    cv::dnn::Net redeMao = cv::dnn::readNet("models/handpose_estimation_mediapipe_2023feb.onnx");

    // Verifica se a camera esta disponivel
    if (!camera.aberta()) return 1;

    cv::Mat frame;

    while (true) {
	
	if (!camera.ler(frame)) continue; // Ler uma imagem da camera e a inverte

	detPalma.detectar(frame);
	
	float certeza = detPalma.getMelhor();
        if (certeza > 0.7f) {
		
	    detPalma.drawRect(frame);
	    vector<cv::Point2f> pontos = detPalma.drawPoints(frame);

	    cv::Point2f dir = pontos[2] - pontos[0];
	    float comprimento = sqrt(dir.x * dir.x + dir.y * dir.y); // normalizar o vetor
	
	if (comprimento > 1) {
	    
	    dir = dir / comprimento; // vetor de tamanho 1
	    
	    float tamanho = std::max(detPalma.getW(), detPalma.getH());
            cv::Point2f centro = cv::Point2f(detPalma.getCx(), detPalma.getCy()) + dir * (0.5f * tamanho);

	    float ladoRecorte = 2.6f * tamanho;

	    cv::circle(frame, centro, 6, cv::Scalar(255, 0, 255), -1);
	    
	    double anguloAtual = atan2(dir.y, dir.x);

	    double giro = -CV_PI /2 - anguloAtual;
		
	    double k = 224.0 / ladoRecorte;

            double cs = cos(giro) * k;
	    double sn = sin(giro) * k;
	    
	    cv::Mat M = (cv::Mat_<double>(2, 3) << cs, -sn, 112 - (cs * centro.x - sn * centro.y), sn, cs, 112 - (sn*centro.x + cs*centro.y));

	    cv::Mat recorte;
	    cv::warpAffine(frame, recorte, M, cv::Size(224, 224));
	                    // Prepara o recorte para o modelo: RGB, 0 a 1, formato 1x224x224x3
                cv::Mat entrada;
                cv::cvtColor(recorte, entrada, cv::COLOR_BGR2RGB);
                entrada.convertTo(entrada, CV_32F, 1.0 / 255.0);
                int dimsMao[] = {1, 224, 224, 3};
                cv::Mat blobMao(4, dimsMao, CV_32F, entrada.ptr<float>());

                // Roda o modelo da mao
                redeMao.setInput(blobMao);
                std::vector<cv::Mat> saidasMao;
                redeMao.forward(saidasMao, redeMao.getUnconnectedOutLayersNames());

                const float* pontosMao = saidasMao[0].ptr<float>();   // 21 x (x, y, z)
                float confianca = saidasMao[1].ptr<float>()[0];
		
		cv::Mat Minv = inverterAfim(M);
                std::vector<cv::Point2f> pontosCamera;

                // Desenha os 21 pontos no recorte (se o modelo tiver certeza)
                if (confianca > 0.6f) {
                    for (int i = 0; i < 21; i++) {
                        float x = pontosMao[i * 3];       // cada ponto ocupa 3 numeros
                        float y = pontosMao[i * 3 + 1];

                        cv::circle(recorte, cv::Point((int)x, (int)y), 3, cv::Scalar(0, 0, 255), -1);

                        cv::Point2f p = aplicar(Minv, cv::Point2f(x, y));
			pontosCamera.push_back(p);
			cv::circle(frame, p, 5, cv::Scalar(0, 0, 255), -1);
		    }
		    
		    int ligacoes[21][2] = {
                        {0, 1}, {1, 2}, {2, 3}, {3, 4},          // polegar
                        {0, 5}, {5, 6}, {6, 7}, {7, 8},          // indicador
                        {5, 9}, {9, 10}, {10, 11}, {11, 12},     // medio
                        {9, 13}, {13, 14}, {14, 15}, {15, 16},   // anelar
                        {13, 17}, {0, 17}, {17, 18}, {18, 19}, {19, 20}  // minimo e palma
                    };

		    for (int i = 0; i < 21; i++) {
                        cv::Point2f a = pontosCamera[ligacoes[i][0]];
                        cv::Point2f b = pontosCamera[ligacoes[i][1]];
                        cv::line(frame, a, b, cv::Scalar(255, 255, 255), 2);
                    }

                    // Destaca as pontas dos dedos em verde
                    int pontas[5] = {4, 8, 12, 16, 20};
                    for (int i = 0; i < 5; i++)
                        cv::circle(frame, pontosCamera[pontas[i]], 7, cv::Scalar(0, 255, 0), -1);	
                    

		    // Quais dedos estao esticados?
                    const std::vector<cv::Point2f>& p = pontosCamera;  // apelido curto
                    
		    bool polegar   = distancia(p[4], p[17])  > distancia(p[3], p[17]) * 1.1f;
                    bool indicador = distancia(p[8], p[0])   > distancia(p[6], p[0]);
                    bool medio     = distancia(p[12], p[0])  > distancia(p[10], p[0]);
                    bool anelar    = distancia(p[16], p[0])  > distancia(p[14], p[0]);
                    bool minimo    = distancia(p[20], p[0])  > distancia(p[18], p[0]);
                    
	            int dedos = polegar + indicador + medio + anelar + minimo;

                    // Qual gesto e esse?
                    std::string gesto = std::to_string(dedos) + " dedos";
                    if (dedos == 0) gesto = "Punho fechado";
                    else if (dedos == 5) gesto = "Mao aberta";
                    else if (polegar && dedos == 1) gesto = "Joinha";
                    else if (indicador && dedos == 1) gesto = "Apontando";
                    else if (indicador && medio && dedos == 2) gesto = "Paz";
                    else if (indicador && minimo && dedos == 2) gesto = "Rock";

                    // Escreve o gesto embaixo do pulso
                    cv::Point pos((int)p[0].x - 40, (int)p[0].y + 40);
                    cv::putText(frame, gesto, pos, cv::FONT_HERSHEY_SIMPLEX, 1.0, cv::Scalar(0, 0, 0), 5);
                    cv::putText(frame, gesto, pos, cv::FONT_HERSHEY_SIMPLEX, 1.0, cv::Scalar(0, 255, 0), 2);	

		}
                cv::putText(recorte, cv::format("%.0f%%", confianca * 100), cv::Point(5, 20),
                            cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(0, 255, 255), 2);
                cv::imshow("Mao recortada", recorte);	    
	}
    }
    
    cv::putText(frame, cv::format("Certeza: %.0f%%", certeza * 100), cv::Point(10, 30), cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(0, 255, 255), 2);
    cv::imshow("Passo 2", frame);
    if (cv::waitKey(1) == 'q') break;
    }
			
    return 0;
}
