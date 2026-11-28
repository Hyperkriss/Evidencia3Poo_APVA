#ifndef _Sky
#define _Sky
#include "Base/Utilities.h"
#include "Base/model.h"

#include <string>
#include <fstream>
#include <sstream>
#include <iostream>
#include <map>
#include <vector>

// ===========================================================================
// CLASE SkyDome
// Representa el cielo como una media esfera (domo) centrada en la camara.
// Hereda de Model y reutiliza el shader de modelos con textura.
// ===========================================================================
class SkyDome : public Model {
	// El constructor genera una media esfera (vertices, normales y UV) con
	// UTILITIES_OGL::Esfera y la registra como una malla del modelo.
public:
	SkyDome(int stacks, int slices, float radio, WCHAR *nombre, Camera* camera) {
		name = "Skydome";
		cameraDetails = camera;
		vector<unsigned int> indices;
		vector<Texture> textures;
		vector<Vertex>	vertices;
		vector<Material> materials;
		bool esferaTextura;
		if (this->getModelAttributes()->size() == 0){
			ModelAttributes attr{0};
			this->getModelAttributes()->push_back(attr);
		}
		UTILITIES_OGL::Maya cuadro = UTILITIES_OGL::Esfera(stacks, slices, radio, 0.5, 1);
		UTILITIES_OGL::vectoresEsfera(cuadro, vertices, indices, stacks * slices * 3, (stacks - 1) * (slices - 1) * 6);
		// La textura es una panoramica equirectangular: se usa solo su mitad
		// superior (del cenit al horizonte) para que el domo no muestre el
		// suelo de la foto.
		for (Vertex& vert : vertices)
			vert.TexCoords.y *= 0.5f;
		delete[] cuadro.maya;
		delete[] cuadro.indices;
		// Cargar la textura del cielo.
		char stext[1024];
		Texture t;
#ifdef _WIN32
		wcstombs_s(NULL, stext, 1024, (wchar_t*)nombre, 1024);
		strcpy_s(t.type, 255, "texture_diffuse");
		strcpy_s(t.path, 1024, stext);
#else
		wcstombs(stext, (wchar_t*)nombre, 1024);
		strcpy(t.type, "texture_diffuse");
		strcpy(t.path, stext);
#endif
		esferaTextura = TextureFromFile(t, stext, this->directory);
		textures.emplace_back(t);
		gpuDemo = NULL;
		meshes.emplace_back(Mesh::createMesh(vertices, indices, textures, materials));
		textures_loaded.emplace_back(&this->meshes[0]->textures.data()[0]);
		setDefaultShader(false);
	}

	~SkyDome() {
		// Los recursos (malla y texturas) los libera Model.
	}

	// Crea el shader la primera vez y dibuja la esfera.
	void Draw() {
		if (gpuDemo == NULL) {
			gpuDemo = Shader::createShader("shaders/models/1.model_loading.vs", "shaders/models/1.model_loading.fs");
			setDefaultShader(true);
		}
		if (getDefaultShader()) {
			gpuDemo->use();
			prepShader(*gpuDemo);
			Draw(*gpuDemo);
			gpuDemo->desuse();
		} else Draw(*gpuDemo);
	}

	// El skydome se pinta sin test de profundidad: siempre queda detras.
	void Draw(Shader& shader) {
		setDepthTest(false);
		Model::Draw(shader,0);
		setDepthTest(true);
	}

	void prepShader(Shader& shader) {
		glm::vec3 lightColor;
		lightColor.x = 1;
		lightColor.y = 1;
		lightColor.z = 1;
		glm::vec3 diffuseColor = lightColor * glm::vec3(0.5f);
		glm::vec3 ambientColor = diffuseColor * glm::vec3(0.2f);
		shader.setVec3("light.ambient", ambientColor);
		shader.setVec3("light.diffuse", diffuseColor);
		shader.setVec3("light.specular", 1.0f, 1.0f, 1.0f);
		glm::vec3 lightPos(1.2f, 100.0f, 2.0f);
		shader.setVec3("light.position", lightPos);
		shader.setVec3("viewPos", this->cameraDetails->getPosition());

		// Matrices de vista y proyeccion de la camara.
		shader.setMat4("projection", cameraDetails->getProjection());
		shader.setMat4("view", cameraDetails->getView());

		// El modelo se traslada con la camara (y - 5) para que el cielo
		// parezca infinito y nunca se salga de el.
		glm::mat4 model = glm::mat4(1.0f);
		model = glm::translate(model, glm::vec3(cameraDetails->getPosition().x, cameraDetails->getPosition().y - 5, cameraDetails->getPosition().z));
		// La rotacion Y la actualiza Scene::update (giro lento del cielo).
		if (getRotationVector()->x != 0)
			model = glm::rotate(model, glm::radians(getRotX()), glm::vec3(1, 0, 0));
		if (getRotationVector()->y != 0)
			model = glm::rotate(model, glm::radians(getRotY()), glm::vec3(0, 1, 0));
		if (getRotationVector()->z != 0)
			model = glm::rotate(model, glm::radians(getRotZ()), glm::vec3(0, 0, 1));
		shader.setMat4("model", model);
	}
};
#endif