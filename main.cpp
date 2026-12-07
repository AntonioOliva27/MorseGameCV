#include <opencv2/opencv.hpp>
#include <iostream>
#include <vector>

using namespace std;

vector<cv::Point2f> gerarAncoras(){
    vector<cv::Point2f> ancoras;
    int grades[] = {24, 12};
    int porQuadrado[] = {2, 6};
    for (int g = 0; g < 2; g++)
        for (int y = 0; y < grades[g]; y++)
    	    for (int x = 0; x < grades[g]; x++)
	        for (int k = 0; k < porQuadrado[g]; k++)
	 	    ancoras.push_back({(x + 0.5f) / grades[g], (y + 0.5f) / grades[g]});
	return ancoras;

}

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
    // 1. Carrega o modelo de palma
    cv::dnn::Net rede = cv::dnn::readNet("models/palm_detection_mediapipe_2023feb.onnx");
    cout << "Modelo carregado!\n";
    
    cv::dnn::Net redeMao = cv::dnn::readNet("models/handpose_estimation_mediapipe_2023feb.onnx");
    vector<cv::Point2f> ancoras = gerarAncoras();

    // 2. Pega uma imagem da camera
    cv::VideoCapture cap(0);
    if (!cap.isOpened()) {
	std::cerr << "Nao consegui abrir a camera\n";
	return 1;
    }
    cv::Mat frame;
    while (true) {
	cap >> frame;
	if (frame.empty()) continue;
	cv::flip(frame, frame, 1);
    
        // 3. Prepara a imagem no formato que o modelo espera:
        //    192x192, cores RGB, valores de 0 a 1
	int lado = max(frame.cols, frame.rows);
	int esq = (lado - frame.cols) / 2;
	int topo = (lado - frame.rows) / 2;

	cv::Mat quadrada;
	cv::copyMakeBorder(frame, quadrada, topo, lado - frame.rows - topo, esq, lado - frame.cols - esq, cv::BORDER_CONSTANT, cv::Scalar(0, 0, 0));

	cv::Mat img;

	cv::resize(quadrada, img, cv::Size(192, 192));

	cv::cvtColor(img, img, cv::COLOR_BGR2RGB);
        img.convertTo(img, CV_32F, 1.0 / 255.0);

        //    e no "formato de lote" 1x192x192x3 (1 imagem, altura, largura, 3 cores)
        int dims[] = {1, 192, 192, 3};
        cv::Mat blob(4, dims, CV_32F, img.ptr<float>());

        // 4. Roda o modelo
        rede.setInput(blob);
        vector<cv::Mat> saidas;
        rede.forward(saidas, rede.getUnconnectedOutLayersNames());
    
    
    const float* caixas = saidas[0].ptr<float>();
    const float* notas = saidas[1].ptr<float>();

    int melhor = 0;
    for (int i = 1; i < 2016; i ++)
        if (notas[i] > notas[melhor]) melhor = i;
    float certeza = 1.0f / (1.0f + exp(-notas[melhor]));

    if (certeza > 0.7f) {
	const float* d = caixas + melhor * 18;
	cv::Point2f anc = ancoras[melhor];
	float cx = (d[0] / 192 + anc.x) * lado - esq;
        float cy = (d[1] / 192 + anc.y) * lado - topo;
        float w = d[2] / 192 * lado;
        float h = d[3] / 192 * lado;
	cv::rectangle(
		frame, 
		cv::Point((int)(cx - w / 2), (int)(cy - h / 2)), 
		cv::Point((int)(cx + w / 2), (int)(cy + h / 2)), 
		cv::Scalar(0, 255, 0), 
		2);
	
	vector<cv::Point2f> pontos; 

	for (int j = 0; j < 7; j++){
	    float px = (d[4 + j * 2] / 192 + anc.x) * lado - esq;
	    float py = (d[5 + j * 2] / 192 + anc.y) * lado - topo;
	    pontos.push_back({px, py});
	    cv::circle(frame, cv::Point((int)px, (int)py), 4, cv::Scalar(0, 0, 255), -1);
	}
	
	cv::Point2f dir = pontos[2] - pontos[0];
	float comprimento = sqrt(dir.x * dir.x + dir.y * dir.y); // normalizar o vetor
	
	if (comprimento > 1) {
	    
	    dir = dir / comprimento; // vetor de tamanho 1
	    
	    float tamanho = max(w, h);
	    cv::Point2f centro = cv::Point2f(cx, cy) + dir * (0.5f * tamanho);
		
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
