#ifndef _SPRITESEC_H
#define _SPRITESEC_H

#include "Base/Utilities.h"
#include "Billboard2D.h"

// Librerías de la plantilla original
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "Base/glext.h"
#include "Base/wglext.h"

#include <vector>

// ===========================================================================
// CLASE spritesec
// Animacion 2D por secuencia de imagenes: guarda un Billboard2D por frame y
// cambia al siguiente cuando se acumula "tiempoPorFrame" milisegundos.
// ===========================================================================
class spritesec {
private:
    int current = 0;                  // frame visible
    std::vector<Billboard2D*> frames; // un billboard por imagen
    float tiempoAcumulado = 0.0f;     // tiempo desde el ultimo cambio
    float tiempoPorFrame;             // duracion de cada frame (ms)

public:
    // "velocidad" es la duracion de cada frame en milisegundos.
    spritesec(std::vector<const WCHAR*> texturas, float ancho, float alto, float x, float y, float z, Camera* camera, float velocidad = 30.0f) {
        tiempoPorFrame = velocidad;
        for (int i = 0; i < texturas.size(); i++) {
            frames.push_back(new Billboard2D((WCHAR*)texturas[i], ancho, alto, x, y, z, camera));
        }
    }

    ~spritesec() {
        for (Billboard2D* frame : frames) {
            delete frame;
        }
        frames.clear();
    }

    // Acumula el deltaTime y dibuja el frame actual. Al llegar al ultimo,
    // vuelve al primero (animacion en bucle).
    void Draw(float deltaTime) {
        if (frames.empty()) return;

        tiempoAcumulado += deltaTime;

        if (tiempoAcumulado >= tiempoPorFrame) {
            current++;
            if (current >= frames.size()) {
                current = 0;
            }
            tiempoAcumulado = 0.0f;
        }

        frames.at(current)->Draw();
    }
};
#endif