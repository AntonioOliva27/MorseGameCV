#pragma once

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#else
#include <chrono>
#include <cstdlib>
#include <future>
#include <string>
#endif

class Som {
#ifndef _WIN32
    std::future<int> reproducao;
#endif

public:
    void tocar(bool acerto) {
#ifdef _WIN32
        const wchar_t* arquivo = acerto ? L"assets/acerto.wav" : L"assets/erro.wav";
        PlaySoundW(arquivo, nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
#else
        if (reproducao.valid() &&
            reproducao.wait_for(std::chrono::seconds{0}) != std::future_status::ready) {
            return;
        }

        reproducao = std::async(std::launch::async, [acerto] {
            const std::string arquivo = acerto ? "assets/acerto.wav" : "assets/erro.wav";
            const std::string silencioso = " >/dev/null 2>&1";
#ifdef __APPLE__
            const std::string comando = "afplay " + arquivo + silencioso;
#else
            const std::string comando = "paplay " + arquivo + silencioso +
                " || aplay -q " + arquivo + silencioso +
                " || ffplay -nodisp -autoexit -loglevel quiet " + arquivo + silencioso;
#endif
            return std::system(comando.c_str());
        });
#endif
    }
};
