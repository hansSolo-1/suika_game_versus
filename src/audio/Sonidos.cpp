#include "audio/Sonidos.hpp"

namespace {
    struct ArchivoEfecto {
        Efecto efecto;
        const char* ruta;
        float volumen;
    };

    const ArchivoEfecto archivos[] = {
        { Efecto::Soltar,   "assets/sounds/soltar.wav",   60.f },
        { Efecto::Fusion,   "assets/sounds/fusion.wav",   70.f },
        { Efecto::Combo,    "assets/sounds/combo.wav",    80.f },
        { Efecto::Victoria, "assets/sounds/victoria.wav", 100.f },
        { Efecto::Perder,   "assets/sounds/perder.wav",   100.f },
        { Efecto::Pop,      "assets/sounds/pop.wav",      80.f },
    };

    const char* rutaMusica = "assets/sounds/bossanova-brawl.mp3";
    constexpr float volumenMusica = 30.f;
}

Sonidos::Sonidos() {
    for (const ArchivoEfecto& archivo : archivos) {
        int i = static_cast<int>(archivo.efecto);
        if (buffers_[i].loadFromFile(archivo.ruta)) {
            efectos_[i].emplace(buffers_[i]);
            efectos_[i]->setVolume(archivo.volumen);
        }
    }
}

void Sonidos::reproducir(Efecto efecto) {
    int i = static_cast<int>(efecto);
    if (i >= 0 && i < numEfectos && efectos_[i]) {
        efectos_[i]->play();
    }
}

void Sonidos::iniciarMusica() {
    if (!musicaCargada_) {
        musicaCargada_ = musica_.openFromFile(rutaMusica);
        if (!musicaCargada_) {
            return;
        }
        musica_.setLooping(true);
        musica_.setVolume(volumenMusica);
    }

    musica_.stop();
    musica_.play();
}

void Sonidos::pausarMusica(bool pausada) {
    if (!musicaCargada_) {
        return;
    }

    if (pausada) {
        musica_.pause();
    }
    else {
        musica_.play();
    }
}

void Sonidos::pararMusica() {
    if (musicaCargada_) {
        musica_.stop();
    }
}
