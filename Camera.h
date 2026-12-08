#pragma once
#include <iostream>

class Camera {
    private:
	cv::VideoCapture cap;
    public:
	Camera(int index) : cap(index){}

	bool aberta(){
	    if(!cap.isOpened()){
	        std::cerr << "Nao consegui abrir a camera!" << std::endl;
	        return false;
	    }
		return true;
	}

	
	bool ler(cv::Mat& frame){
	    cap >> frame;

	    if (frame.empty()) return false;
	    cv::flip(frame, frame, 1);

	    return true;
	}
}; 
