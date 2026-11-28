#pragma once
#ifndef _wata
#define _wata
#include "Base/Utilities.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Base/glext.h"
#include "Base/wglext.h"
#include "Terreno.h"

// ===========================================================================
// CLASE Water (liquido)
// Hereda de Terreno: usa una malla plana texturizada como agua. El movimiento
// se hace en el vertex shader (shaders/water.vsgl) con la suma de dos senos
// y un uniform "time"; el fragment shader aplica transparencia (alpha 0.8) y
// un tinte azulado.
// ===========================================================================
class Water : public Terreno {

private:
double WATER_PI_FACTOR = 2.0f * M_PI;
size_t mapSizeX;
static constexpr float waveSpeed = 0.1f;
static constexpr float waveAmplitude = 0.5f;
static constexpr float waveFrequency = 0.5f;
// Version CPU de las olas (no se usa en el Draw actual; el movimiento real
// esta en el shader). Recorre los vertices y aplica dos senos con una tabla
// precalculada (sinLUT) para evitar llamar a sin() por vertice.
void reloadData(vector<Vertex>& vertices) {
    static float time = 0.f;
    time += waveSpeed;
    
    const float waveTime = waveFrequency * time;

    Vertex* vData = vertices.data();
    size_t numVerts = vertices.size();

    for (size_t i = 0; i < numVerts; i += 4) {
        for (int j = 0; j < 4 && (i + j) < numVerts; j++) {
            Vertex &v = vData[i + j];

            float xPos = v.Position.x;
            float zPos = v.Position.z;

            // Onda = sin(frecuencia * coordenada + tiempo), consultando la LUT.
            int xIndex = ((int)((waveFrequency * xPos + waveTime) * LUT_SIZE / (WATER_PI_FACTOR))) % LUT_SIZE;
            int zIndex = ((int)((waveFrequency * zPos + waveTime) * LUT_SIZE / (WATER_PI_FACTOR))) % LUT_SIZE;
            
            v.Position.y = waveAmplitude * (UTILITIES_OGL::sinLUT[xIndex] + UTILITIES_OGL::sinLUT[zIndex]);
        }
    }
    // Si se recalcularan normales habria que reconstruir el KD-tree.
//    UTILITIES_OGL::calculateNormals(vertices, meshes[0]->indices);
//    buildKDtree();
}
public:
	// Crea la malla de agua con el mismo mapa de alturas que el terreno y una
	// textura de agua. El shader se crea en el primer Draw.
	Water(WCHAR alturas[], WCHAR textura[], float ancho, float prof, Camera* camera, WCHAR texNormal[] = NULL)
		: Terreno(alturas, textura, ancho, prof, camera, texNormal, GL_STATIC_DRAW) {
		name = "Agua";
		gpuDemo = NULL;
//		buildKDtree();
		mapSizeX = getMapAlturaX() * 3;
		// Tabla de senos para la version CPU de las olas.
		for (int i = 0; i < LUT_SIZE; i++) {
			UTILITIES_OGL::sinLUT[i] = sin((float)i / LUT_SIZE * 2.0f * M_PI);
		}
	}

	~Water() {
		// Los recursos los libera Terreno/Model.
	}

	// El agua usa su propio par de shaders (water.vsgl / water.fsgl).
	virtual void Draw() {
		if (gpuDemo == NULL) {
			gpuDemo = Shader::createShader("shaders/water.vs", "shaders/water.fs");
			setDefaultShader(true);
		}
		if (getDefaultShader()) {
			gpuDemo->use();
			prepShader(*gpuDemo);
			Draw(*gpuDemo);
			gpuDemo->desuse();
		}
		else Draw(*gpuDemo);
	}

	virtual void Draw(Shader& shader) {
//		reloadData(meshes[0]->vertices);
		// "time" avanza cada frame; el vertex shader lo usa para mover las olas.
		static float time = 0.f;
		time += waveSpeed;
		shader.setFloat("time", time);
		// La transparencia se activa aqui: el agua debe mezclarse con el fondo.
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		Model::Draw(shader, 0);
		glDisable(GL_BLEND);
	}

};
#endif 