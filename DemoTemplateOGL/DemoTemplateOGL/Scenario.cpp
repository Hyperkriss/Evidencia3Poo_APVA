#include "Scenario.h"
#include "AudioManager.h"
#include "InputDevices/KeyboardInput.h"
#include <cwchar>
#include <cstdlib>
#include <algorithm>
#ifdef __linux__ 
#define ZeroMemory(x,y) memset(x,0,y)
#define wcscpy_s(x,y,z) wcscpy(x,z)
#define wcscat_s(x,y,z) wcscat(x,z)
#endif

// ===========================================================================
// CONSTANTES DEL MINIJUEGO DE RITMO
// Centralizan la geometria del HUD y las ventanas de tiempo del juicio.
// ===========================================================================
static const float  RHYTHM_LANE_SPACING = 70.0f;   // separacion entre carriles (px)
static const float  RHYTHM_SCROLL_SPEED = 0.45f;   // velocidad de caida (px por ms)
static const float  RHYTHM_NOTE_SIZE = 54.0f;      // lado del sprite de nota (px)
static const int    RHYTHM_POOL_PER_LANE = 48;     // sprites reciclables por carril
static const double RHYTHM_SICK_WINDOW = 45.0;     // margen de acierto perfecto (ms)
static const double RHYTHM_GOOD_WINDOW = 90.0;     // margen de acierto bueno (ms)
static const double RHYTHM_BAD_WINDOW = 145.0;     // margen maximo de acierto (ms)
static const int    RHYTHM_KEYS[4] = { 0x41, 0x53, 0x4B, 0x4C }; // A, S, K, L
// ===========================================================================

Scenario::Scenario(Model* camIni) {
	InitGraph(camIni);
}

// ---------------------------------------------------------------------------
// InitGraph()
// Carga y coloca todos los recursos de la escena. El orden importa:
//   1. skydomes, terreno y agua,
//   2. modelos decorativos y protagonista,
//   3. colisionadores invisibles (gazebo, puente y arena),
//   4. HUD del minijuego.
// ---------------------------------------------------------------------------
void Scenario::InitGraph(Model* main) {
	float matAmbient[] = { 1,1,1,1 };
	float matDiff[] = { 1,1,1,1 };
	angulo = 0;
	camara = main;

	// -----------------------------------------------------------------------
	// AGUA: lago del valle entre las dos lomas
	// El plano de agua se limita a una zona (ancho 90, profundo 60) y se eleva
	// a la altura MAR_NIVEL para que solo cubra la hondonada.
	// -----------------------------------------------------------------------
	const float AREA_A_X = -27.77f;
	const float AREA_A_Y = 11.85885f;
	const float AREA_A_Z = 103.39f;
	const float AREA_B_X = -31.11f;
	const float AREA_B_Y = 16.68f;
	const float AREA_B_Z = 176.16f;
	const float MAR_ANCHO = 90.0f;
	const float MAR_PROF = 60.0f;
	const float MAR_NIVEL = 8.0f;
	const float MAR_CENTRO_X = -45.0f;
	const float MAR_CENTRO_Z = 135.0f;

	// -----------------------------------------------------------------------
	// SKYDOME
	// Media esfera (domo) de 32x32 segmentos y radio 20. La textura del primer
	// skydome es una panoramica equirectangular de atardecer; el segundo es
	// el cielo nocturno que se usa durante el minijuego.
	// -----------------------------------------------------------------------
	sky = new SkyDome(32, 32, 20, (WCHAR*)L"skydome/dramatic_twilight_sunset.png", main->cameraDetails);
	skyNight = new SkyDome(32, 32, 20, (WCHAR*)L"skydome/night_sky.png", main->cameraDetails);

	// -----------------------------------------------------------------------
	// TERRENO
	// Se construye a partir de "terreno_arena.png" (mapa de alturas) y se
	// texturiza con "grass.png". Mide 400 x 400 unidades.
	// -----------------------------------------------------------------------
	terreno = new Terreno((WCHAR*)L"skydome/terreno_arena.png", (WCHAR*)L"skydome/grass.png", 400, 400, main->cameraDetails);

	// El agua reutiliza la clase Terreno (malla + textura) y se posiciona
	// sobre el lago. Su shader aplica las olas.
	water = new Water((WCHAR*)L"textures/terreno.bmp", (WCHAR*)L"textures/water.bmp", MAR_ANCHO, MAR_PROF, camara->cameraDetails);
	glm::vec3 translate;
	glm::vec3 scale;
	translate = glm::vec3(MAR_CENTRO_X, MAR_NIVEL, MAR_CENTRO_Z);
	water->setTranslate(&translate);
	water->setNextTranslate(&translate);

	// =======================================================================
	// PUENTE DE PIEDRA (datos del modelo)
	// El GLB viene normalizado: largo en X 0.983, calzada de 0.316 de ancho y
	// centro en z = -0.035. La calzada es un arco: altura = 0.1927 +
	// 0.0886 * cos(pi/2 * f), con f de -1 a 1. Estos valores permiten escalar
	// y orientar el puente para unir los puntos A y B.
	// =======================================================================
	const float PUENTE_LARGO_MODELO = 0.983093f;
	const float PUENTE_CALZADA_ANCHO_MODELO = 0.316f;
	const float PUENTE_CALZADA_CENTRO_Z = -0.035f;
	const float PUENTE_DECK_END = 0.1927f;
	const float PUENTE_DECK_HUMP = 0.0886f;
	const float PUENTE_ESCALA_Y = 45.0f;
	const float PUENTE_SEGMENTOS = 24.0f;

	struct PuenteDef {
		float inicioX, inicioY, inicioZ;
		float finX, finY, finZ;
		float anchoCalzada;
	};
	// El puente apoya en la loma A y en la loma B y cruza el valle del lago.
	const PuenteDef puente = {
		AREA_A_X, AREA_A_Y, AREA_A_Z,
		AREA_B_X, AREA_B_Y, AREA_B_Z,
		16.0f
	};
	// "enPuente" evita que la vegetacion se genere sobre la calzada.
	auto enPuente = [&](float x, float z, float margen = 8.0f) {
		const float minX = fminf(puente.inicioX, puente.finX) - puente.anchoCalzada * 0.5f - margen;
		const float maxX = fmaxf(puente.inicioX, puente.finX) + puente.anchoCalzada * 0.5f + margen;
		const float minZ = fminf(puente.inicioZ, puente.finZ) - margen;
		const float maxZ = fmaxf(puente.inicioZ, puente.finZ) + margen;
		return x >= minX && x <= maxX && z >= minZ && z <= maxZ;
	};

	// Reparto de vegetacion con semilla fija: la escena es igual en cada
	// ejecucion (facilita las pruebas y la exposicion).
	std::mt19937 scatterRng(20261020u);
	std::uniform_real_distribution<float> scatter01(0.0f, 1.0f);
	auto scatterRange = [&](float minV, float maxV) { return minV + (maxV - minV) * scatter01(scatterRng); };
	auto dist2 = [](float x1, float z1, float x2, float z2) {
		const float dx = x1 - x2;
		const float dz = z1 - z2;
		return dx * dx + dz * dz;
	};
	// "cubiertoPorMar" indica si un punto (x, z) cae dentro del lago; se usa
	// para no colocar vegetacion dentro del agua.
	auto cubiertoPorMar = [&](float x, float z) {
		const float halfW = MAR_ANCHO * 0.5f;
		const float halfD = MAR_PROF * 0.5f;
		if (x < MAR_CENTRO_X - halfW || x > MAR_CENTRO_X + halfW ||
			z < MAR_CENTRO_Z - halfD || z > MAR_CENTRO_Z + halfD)
			return false;
		return terreno->Superficie(x, z) < MAR_NIVEL + 1.2f;
	};

	// -----------------------------------------------------------------------
	// PROTAGONISTA Y SUS ANIMACIONES
	// "ourModel" guarda todos los modelos de la escena. El primero es el
	// protagonista, que tambien contiene la camara.
	// Se cargan las animaciones esqueleticas del GLB:
	//   0 = correr, 1 = espera, 2 = salto.
	// -----------------------------------------------------------------------
	ourModel.emplace_back(main);
	try {
		std::vector<Animation> animations = Animation::loadAllAnimations("models/Modelos de blender/Protagonista.glb", main->GetBoneInfoMap(), main->getBonesInfo(), main->GetBoneCount());
		for (Animation animation : animations)
			main->setAnimator(Animator(animation));
		main->setAnimation(1);
	}
	catch (...) {
		ERRORL("Could not load animation!", "ANIMACION");
	}

	// =======================================================================
	// MODELOS DEL MAPA
	// Patron para colocar cualquier modelo:
	//   Model* m = new Model(ruta, camara);
	//   pos = glm::vec3(x, terreno->Superficie(x, z) + offset, z);
	//   m->setTranslate(&pos); m->setNextTranslate(&pos);
	//   m->setScale(&escala); m->setRotY(giro);
	//   ourModel.emplace_back(m);
	// "clone()" reutiliza mallas y texturas para las copias (no relee el GLB).
	// "ignoreAABB = true" hace que el modelo sea decorativo y no bloquee.
	// =======================================================================
	glm::vec3 pos;    // posicion actual / siguiente de cada modelo
	glm::vec3 escala; // escala uniforme

	// -----------------------------------------------------------------------
	// CEREZO GIGANTE
	// GLB en Z-up: se endereza con rotX = 90. La copa es muy grande, por eso
	// se marca ignoreAABB para que no bloquee al jugador.
	// -----------------------------------------------------------------------
	try {
		Model* cerezo = new Model("models/Modelos de blender/cherry-blossom-trees/source/CherryBlossoms.glb", main->cameraDetails);
		pos = glm::vec3(0.0f, terreno->Superficie(0.0f, 0.0f), 21.0f);
		escala = glm::vec3(0.35f, 0.35f, 0.35f);
		cerezo->setTranslate(&pos);
		cerezo->setNextTranslate(&pos);
		cerezo->setScale(&escala);
		cerezo->setRotX(90.0f);
		cerezo->setNextRotY(0.0f);
		cerezo->setRotY(0.0f);
		cerezo->name = "cerezo";
		cerezo->ignoreAABB = true;
		ourModel.emplace_back(cerezo);
		INFO("carga cerezo ok", "FASE3");
	}
	catch (...) {
		ERRORL("Could not load model!", "CEREZO");
	}

	// -----------------------------------------------------------------------
	// PUERTAS TORII
	// Cinco puertas alineadas sobre el camino hacia el cerezo. Son decorativas
	// (ignoreAABB) para poder pasar por debajo.
	// -----------------------------------------------------------------------
	try {
		Model* toriiBase = new Model("models/Modelos de blender/tori-gate/source/Tori Gate.fbx", main->cameraDetails);
		float toriiZ[5] = { -75.0f, -58.0f, -41.0f, -24.0f, -7.0f };
		escala = glm::vec3(0.0056f, 0.0056f, 0.0056f);
		for (int i = 0; i < 5; i++) {
			Model* torii = (i == 0) ? toriiBase : toriiBase->clone();
			pos = glm::vec3(0.0f, terreno->Superficie(0.0f, toriiZ[i]) + 8.12f, toriiZ[i]);
			torii->setTranslate(&pos);
			torii->setNextTranslate(&pos);
			torii->setScale(&escala);
			torii->setNextRotY(0.0f);
			torii->setRotY(0.0f);
			torii->name = "torii_" + std::to_string(i);
			torii->ignoreAABB = true;
			ourModel.emplace_back(torii);
		}
		INFO("carga torii ok", "FASE3");
	}
	catch (...) {
		ERRORL("Could not load model!", "TORII");
	}

	// -----------------------------------------------------------------------
	// POSTES DE LUZ
	// Ocho postes (cuatro a cada lado, x = +/-9) que acompanan el camino.
	// -----------------------------------------------------------------------
	try {
		Model* posteBase = new Model("models/Modelos de blender/light-pole/source/poste_01.obj", main->cameraDetails);
		float posteZ[4] = { -70.0f, -50.0f, -30.0f, -10.0f };
		escala = glm::vec3(0.7f, 0.7f, 0.7f);
		for (int i = 0; i < 8; i++) {
			Model* poste = (i == 0) ? posteBase : posteBase->clone();
			float px = (i < 4) ? -9.0f : 9.0f;
			float pz = posteZ[i % 4];
			pos = glm::vec3(px, terreno->Superficie(px, pz) + 0.05f, pz);
			poste->setTranslate(&pos);
			poste->setNextTranslate(&pos);
			poste->setScale(&escala);
			poste->setNextRotY(0.0f);
			poste->setRotY(0.0f);
			poste->name = "poste_" + std::to_string(i);
			poste->ignoreAABB = true;
			ourModel.emplace_back(poste);
		}
		INFO("carga postes ok", "FASE3");
	}
	catch (...) {
		ERRORL("Could not load model!", "POSTES");
	}

	// -----------------------------------------------------------------------
	// BOSQUE (33 arboles)
	// Seis arboles fijos bordean el camino y los demas se reparten con una
	// semilla fija, evitando camino, claro del cerezo, parque, gazebo, lago,
	// puente y meseta del estadio.
	// -----------------------------------------------------------------------
	try {
		Model* arbolBase = new Model("models/Modelos de blender/tree-animate/source/Arboles.glb", main->cameraDetails);
		// Escala 0.12: el conjunto mide ~26 de ancho por 9 de alto.
		std::vector<float> arbX = { -35.0f, -46.0f, -36.0f, -56.0f, -35.0f, -48.0f };
		std::vector<float> arbZ = { -95.0f, -72.0f, -45.0f, -12.0f, 28.0f, 58.0f };
		std::vector<float> arbRot = { 0.0f, 73.0f, 146.0f, 219.0f, 292.0f, 65.0f };
		const int ARBOLES_ORIGINALES = 6;
		const int TOTAL_ARBOLES = 33; // 6 fijos + 27 generados con la semilla
		const float ARBOL_ESCALA_BASE = 0.12f;
		int intentosArbol = 0;
		while ((int)arbX.size() < TOTAL_ARBOLES && intentosArbol < 20000) {
			intentosArbol++;
			const float x = scatterRange(-175.0f, 175.0f);
			const float z = scatterRange(-175.0f, 175.0f);
			// Zonas reservadas: corredor, claro del cerezo, parque, gazebo y lago.
			if (fabsf(x) < 15.0f && z > -125.0f && z < 70.0f) continue;
			if (dist2(x, z, 0.0f, 21.0f) < 28.0f * 28.0f) continue;
			if (dist2(x, z, 0.0f, -110.0f) < 18.0f * 18.0f) continue;
			if (x > -48.0f && x < 75.0f && z > 62.0f && z < 122.0f) continue;
			if (dist2(x, z, -88.0f, 46.0f) < 32.0f * 32.0f) continue;
			if (cubiertoPorMar(x, z)) continue;
			if (enPuente(x, z)) continue;
			// Meseta plana del estadio.
			if (x > 25.0f && x < 185.0f && z > -185.0f && z < 55.0f) continue;
			// No colocar arboles en laderas demasiado inclinadas.
			const float h = terreno->Superficie(x, z);
			if (fabsf(h - terreno->Superficie(x + 3.0f, z)) > 1.8f) continue;
			if (fabsf(h - terreno->Superficie(x, z + 3.0f)) > 1.8f) continue;
			arbX.push_back(x);
			arbZ.push_back(z);
			arbRot.push_back(scatterRange(0.0f, 360.0f));
		}
		for (int i = 0; i < (int)arbX.size(); i++) {
			Model* arbol = (i == 0) ? arbolBase : arbolBase->clone();
			const float escalaArbol = (i < ARBOLES_ORIGINALES)
				? ARBOL_ESCALA_BASE
				: ARBOL_ESCALA_BASE * scatterRange(0.85f, 1.20f);
			escala = glm::vec3(escalaArbol, escalaArbol, escalaArbol);
			pos = glm::vec3(arbX[i], terreno->Superficie(arbX[i], arbZ[i]) + 0.146f, arbZ[i]);
			arbol->setTranslate(&pos);
			arbol->setNextTranslate(&pos);
			arbol->setScale(&escala);
			arbol->setNextRotY(arbRot[i]);
			arbol->setRotY(arbRot[i]);
			arbol->name = "arbol_" + std::to_string(i);
			arbol->ignoreAABB = true;
			ourModel.emplace_back(arbol);
		}
		INFO("carga arboles ok (33)", "FASE3");
	}
	catch (...) {
		ERRORL("Could not load model!", "ARBOLES");
	}

	// =======================================================================
	// ZONA DE PARQUE
	// Fuente, barra de calistenia, juego de madera y sube y baja, distribuidos
	// en la zona +X/+Z del mapa. Todos son decorativos (ignoreAABB).
	// =======================================================================
	try {
		// Fuente central, entre el kiosco y el parque.
		Model* fuente = new Model("models/Modelos de blender/fountain 3d model.glb", main->cameraDetails);
		pos = glm::vec3(-28.25f, terreno->Superficie(-28.25f, 68.5f) - 0.25f, 68.5f);
		escala = glm::vec3(12.0f, 12.0f, 12.0f);
		fuente->setTranslate(&pos);
		fuente->setNextTranslate(&pos);
		fuente->setScale(&escala);
		fuente->setNextRotY(0.0f);
		fuente->setRotY(0.0f);
		fuente->name = "parque_fuente";
		fuente->ignoreAABB = true;
		ourModel.emplace_back(fuente);
		INFO("carga fuente ok", "PARQUE");
	}
	catch (...) {
		ERRORL("Could not load model!", "PARQUE_FUENTE");
	}
	try {
		// Barra de calistenia.
		Model* calistenia = new Model("models/Modelos de blender/calisthenics bar 3d model.glb", main->cameraDetails);
		pos = glm::vec3(20.0f, terreno->Superficie(20.0f, 86.0f) - 0.25f, 86.0f);
		escala = glm::vec3(12.0f, 12.0f, 12.0f);
		calistenia->setTranslate(&pos);
		calistenia->setNextTranslate(&pos);
		calistenia->setScale(&escala);
		calistenia->setNextRotY(30.0f);
		calistenia->setRotY(30.0f);
		calistenia->name = "parque_calistenia";
		calistenia->ignoreAABB = true;
		ourModel.emplace_back(calistenia);
		INFO("carga calistenia ok", "PARQUE");
	}
	catch (...) {
		ERRORL("Could not load model!", "PARQUE_CALISTENIA");
	}
	try {
		// Juego de madera (resbaladilla / trepadora).
		Model* juego = new Model("models/Modelos de blender/wooden playground set 3d model.glb", main->cameraDetails);
		pos = glm::vec3(43.0f, terreno->Superficie(43.0f, 94.0f) - 0.25f, 94.0f);
		escala = glm::vec3(18.0f, 18.0f, 18.0f);
		juego->setTranslate(&pos);
		juego->setNextTranslate(&pos);
		juego->setScale(&escala);
		juego->setNextRotY(25.0f);
		juego->setRotY(25.0f);
		juego->name = "parque_juego_madera";
		juego->ignoreAABB = true;
		ourModel.emplace_back(juego);
		INFO("carga juego de madera ok", "PARQUE");
	}
	catch (...) {
		ERRORL("Could not load model!", "PARQUE_JUEGO");
	}
	try {
		// Sube y baja.
		Model* subeBaja = new Model("models/Modelos de blender/playground seesaw 3d model.glb", main->cameraDetails);
		pos = glm::vec3(31.0f, terreno->Superficie(31.0f, 100.0f) - 0.25f, 100.0f);
		escala = glm::vec3(12.0f, 12.0f, 12.0f);
		subeBaja->setTranslate(&pos);
		subeBaja->setNextTranslate(&pos);
		subeBaja->setScale(&escala);
		subeBaja->setNextRotY(70.0f);
		subeBaja->setRotY(70.0f);
		subeBaja->name = "parque_subebaja";
		subeBaja->ignoreAABB = true;
		ourModel.emplace_back(subeBaja);
		INFO("carga sube y baja ok", "PARQUE");
	}
	catch (...) {
		ERRORL("Could not load model!", "PARQUE_SUBEBAJA");
	}

	// =======================================================================
	// GAZEBO / KIOSCO
	// El modelo Tripo viene normalizado (alto 0.9828). Con escala 30 el piso
	// interior queda a ~6.63 unidades. Como el AABB completo es enorme, se
	// desactiva (ignoreAABB) y la colision se construye con cajas invisibles:
	// base, laterales y cinco escalones. Cada escalon sube menos que
	// MAX_STEP_HEIGHT para que el jugador pueda entrar caminando.
	// =======================================================================
	try {
		const float GAZEBO_X = -88.0f;
		const float GAZEBO_Z = 46.0f;
		const float GAZEBO_SCALE = 30.0f;
		const float MODEL_HEIGHT = 0.9828f * GAZEBO_SCALE;
		const float FLOOR_TOP = MODEL_HEIGHT * 0.225f; // altura del piso interior
		// Punto medio entre el centro del terreno y el borde de las escaleras:
		// la base queda semienterrada y no flota.
		float gazeboY = terreno->Superficie(GAZEBO_X, GAZEBO_Z) + 0.5f;

		Model* gazebo = new Model("models/Modelos de blender/gazebo 3d model.glb", main->cameraDetails);
		pos = glm::vec3(GAZEBO_X, gazeboY, GAZEBO_Z);
		escala = glm::vec3(GAZEBO_SCALE, GAZEBO_SCALE, GAZEBO_SCALE);
		gazebo->setTranslate(&pos);
		gazebo->setNextTranslate(&pos);
		gazebo->setScale(&escala);
		// Rotacion 90: las escaleras (+Z locales) miran hacia +X, por donde
		// llega el jugador desde el camino.
		gazebo->setNextRotY(90.0f);
		gazebo->setRotY(90.0f);
		gazebo->name = "gazebo";
		gazebo->ignoreAABB = true;
		ourModel.emplace_back(gazebo);
		INFO("carga gazebo ok", "PARQUE");

		// addCollider crea una caja invisible. "yTop" es la cara superior
		// (la superficie donde se puede caminar).
		auto addCollider = [&](float x, float yTop, float z, float sizeX, float sizeZ, const std::string& colliderName) {
			const float bottom = gazeboY - 3.0f;
			const float sizeY = yTop - bottom;
			std::vector<Vertex> cube = init_cube(0.0f, 0.0f, 0.0f, 0.5f, 0.5f, 0.5f);
			std::vector<unsigned int> cubeIndex = getCubeIndex();
			Model* collider = new Model(cube, cube.size(), cubeIndex, cubeIndex.size(), main->cameraDetails);
			collider->buildKDtree();
			glm::vec3 colliderPos(x, (yTop + bottom) * 0.5f, z);
			glm::vec3 colliderScale(sizeX, sizeY, sizeZ);
			collider->setTranslate(&colliderPos);
			collider->setNextTranslate(&colliderPos);
			collider->setScale(&colliderScale);
			collider->name = colliderName;
			collider->visible = false;
			collider->indestructible = true;
			ourModel.emplace_back(collider);
		};

		// Base solida: del suelo al piso interior. El borde +X termina donde
		// empieza la escalera para no tapar los escalones.
		const float baseFront = 0.25f * GAZEBO_SCALE;
		const float baseBack = -0.39f * GAZEBO_SCALE;
		const float baseHalfZ = 0.39f * GAZEBO_SCALE;
		addCollider(GAZEBO_X + (baseFront + baseBack) * 0.5f,
			gazeboY + FLOOR_TOP, GAZEBO_Z,
			baseFront - baseBack, baseHalfZ * 2.0f, "gazebo_base");

		// Rellenos laterales: completan el piso interior y dejan libre el
		// hueco central por donde se sube.
		const float stairHalfWidth = 0.18f * GAZEBO_SCALE;
		const float sideDepth = baseHalfZ - stairHalfWidth;
		const float sideCenterZ = (baseHalfZ + stairHalfWidth) * 0.5f;
		addCollider(GAZEBO_X + (baseFront + 0.39f * GAZEBO_SCALE) * 0.5f,
			gazeboY + FLOOR_TOP, GAZEBO_Z + sideCenterZ,
			0.14f * GAZEBO_SCALE, sideDepth, "gazebo_piso_lado1");
		addCollider(GAZEBO_X + (baseFront + 0.39f * GAZEBO_SCALE) * 0.5f,
			gazeboY + FLOOR_TOP, GAZEBO_Z - sideCenterZ,
			0.14f * GAZEBO_SCALE, sideDepth, "gazebo_piso_lado2");

		// Escalones invisibles alineados con las escaleras del modelo (+X).
		// Las alturas 0.04/0.08/0.12/0.16/0.19/0.225 son las superficies
		// visibles del modelo. Se agregan de arriba a abajo para que la
		// colision elija primero el escalon alcanzable.
		const float stepDepth = 0.055f * GAZEBO_SCALE;
		const float stepWidth = 0.36f * GAZEBO_SCALE;
		addCollider(GAZEBO_X + 0.285f * GAZEBO_SCALE, gazeboY + MODEL_HEIGHT * 0.190f, GAZEBO_Z, stepDepth, stepWidth, "gazebo_escalon5");
		addCollider(GAZEBO_X + 0.320f * GAZEBO_SCALE, gazeboY + MODEL_HEIGHT * 0.160f, GAZEBO_Z, stepDepth, stepWidth, "gazebo_escalon4");
		addCollider(GAZEBO_X + 0.355f * GAZEBO_SCALE, gazeboY + MODEL_HEIGHT * 0.120f, GAZEBO_Z, stepDepth, stepWidth, "gazebo_escalon3");
		addCollider(GAZEBO_X + 0.390f * GAZEBO_SCALE, gazeboY + MODEL_HEIGHT * 0.080f, GAZEBO_Z, stepDepth, stepWidth, "gazebo_escalon2");
		addCollider(GAZEBO_X + 0.425f * GAZEBO_SCALE, gazeboY + MODEL_HEIGHT * 0.040f, GAZEBO_Z, stepDepth, stepWidth, "gazebo_escalon1");
	}
	catch (...) {
		ERRORL("Could not load model!", "GAZEBO");
	}

	// -----------------------------------------------------------------------
	// CESPED (48 matas)
	// 16 posiciones fijas y 32 generadas con la misma semilla, evitando las
	// zonas reservadas y el agua.
	// -----------------------------------------------------------------------
	try {
		Model* cespedBase = new Model("models/Modelos de blender/grass_pack_lp.glb", main->cameraDetails);
		std::vector<float> cesX = { -6.0f, 7.0f, -10.0f, 8.0f, -7.0f, 10.0f, -9.0f, 6.0f, -11.0f, 9.0f, -4.0f, 9.0f, 12.0f, -16.0f, 15.0f, -16.0f };
		std::vector<float> cesZ = { -95.0f, -86.0f, -64.0f, -55.0f, -36.0f, -26.0f, -16.0f, 4.0f, 24.0f, 34.0f, -50.0f, -2.0f, 16.0f, -44.0f, -76.0f, 2.0f };
		const int CESPED_ORIGINAL = 16;
		const int TOTAL_CESPED = CESPED_ORIGINAL * 3;
		const float CESPED_ESCALA_BASE = 1.2f;
		int intentosCesped = 0;
		while ((int)cesX.size() < TOTAL_CESPED && intentosCesped < 20000) {
			intentosCesped++;
			const float x = scatterRange(-185.0f, 185.0f);
			const float z = scatterRange(-185.0f, 185.0f);
			if (dist2(x, z, 0.0f, 21.0f) < 10.0f * 10.0f) continue;
			if (dist2(x, z, 0.0f, -110.0f) < 7.0f * 7.0f) continue;
			if (x > -48.0f && x < 75.0f && z > 62.0f && z < 122.0f) continue;
			if (dist2(x, z, -88.0f, 46.0f) < 24.0f * 24.0f) continue;
			if (cubiertoPorMar(x, z)) continue;
			if (enPuente(x, z)) continue;
			// Mantiene despejada la meseta y el acceso a la arena.
			if (x > 25.0f && x < 185.0f && z > -185.0f && z < 55.0f) continue;
			cesX.push_back(x);
			cesZ.push_back(z);
		}
		for (int i = 0; i < (int)cesX.size(); i++) {
			Model* cesped = (i == 0) ? cespedBase : cespedBase->clone();
			const float escalaCesped = (i < CESPED_ORIGINAL)
				? CESPED_ESCALA_BASE
				: CESPED_ESCALA_BASE * scatterRange(0.80f, 1.35f);
			escala = glm::vec3(escalaCesped, escalaCesped, escalaCesped);
			pos = glm::vec3(cesX[i], terreno->Superficie(cesX[i], cesZ[i]) + 0.19f, cesZ[i]);
			cesped->setTranslate(&pos);
			cesped->setNextTranslate(&pos);
			cesped->setScale(&escala);
			float anguloCesped = (float)((i * 47) % 360);
			if (i >= CESPED_ORIGINAL)
				anguloCesped = scatterRange(0.0f, 360.0f);
			cesped->setNextRotY(anguloCesped);
			cesped->setRotY(anguloCesped);
			cesped->name = "cesped_" + std::to_string(i);
			cesped->ignoreAABB = true;
			ourModel.emplace_back(cesped);
		}
		INFO("carga cesped ok (48)", "FASE3");
	}
	catch (...) {
		ERRORL("Could not load model!", "CESPED");
	}

	// -----------------------------------------------------------------------
	// MOBILIARIO JUNTO AL CEREZO
	// Banca, mesa de picnic, manta y NPC. La banca se oculta (visible = false)
	// y la NPC guarda su posicion para el disparador de la tecla H.
	// -----------------------------------------------------------------------
	try {
		Model* banca = new Model("models/Modelos de blender/wooden-bench-remastered/source/Wooden Bench (LPoly).fbx", main->cameraDetails);
		// FBX modelado en Z-up: rotX(-90) lo endereza. Escala 0.75 y giro Z.
		pos = glm::vec3(8.0f, terreno->Superficie(8.0f, 10.0f) - 0.30f, 10.0f);
		escala = glm::vec3(0.75f, 0.75f, 0.75f);
		banca->setTranslate(&pos);
		banca->setNextTranslate(&pos);
		banca->setScale(&escala);
		banca->setNextRotX(-90.0f);
		banca->setRotX(-90.0f);
		banca->setNextRotY(0.0f);
		banca->setRotY(0.0f);
		banca->setNextRotZ(144.0f);
		banca->setRotZ(144.0f);
		banca->name = "banca";
		banca->ignoreAABB = true;
		banca->visible = false;
		ourModel.emplace_back(banca);
		INFO("carga banca ok", "FASE3");
	}
	catch (...) {
		ERRORL("Could not load model!", "BANCA");
	}

	// --- Mesa de picnic (park_table) a la izquierda del cerezo ---
	try {
		Model* mesa = new Model("models/Modelos de blender/park_table_-_low_poly (1).glb", main->cameraDetails);
		// Escala 3.0; el offset vertical mantiene la base apoyada en el suelo.
		pos = glm::vec3(-12.0f, terreno->Superficie(-12.0f, 6.0f) + 1.14f, 6.0f);
		escala = glm::vec3(3.0f, 3.0f, 3.0f);
		mesa->setTranslate(&pos);
		mesa->setNextTranslate(&pos);
		mesa->setScale(&escala);
		mesa->setNextRotY(0.0f);
		mesa->setRotY(0.0f);
		mesa->name = "mesa_picnic";
		mesa->ignoreAABB = true;
		ourModel.emplace_back(mesa);
		INFO("carga mesa_picnic ok", "FASE3");
	}
	catch (...) {
		ERRORL("Could not load model!", "MESA");
	}

	// --- Comida/manta de picnic (pack de 57 piezas, escala 0.09) ---
	try {
		Model* picnic = new Model("models/Modelos de blender/low_poly_picnic_asset_pack.glb", main->cameraDetails);
		// Pequena inclinacion en X y Z para que la manta siga la pendiente.
		pos = glm::vec3(-16.0f, terreno->Superficie(-16.0f, 16.0f) - 0.08f, 16.0f);
		escala = glm::vec3(0.09f, 0.09f, 0.09f);
		picnic->setTranslate(&pos);
		picnic->setNextTranslate(&pos);
		picnic->setScale(&escala);
		picnic->setNextRotX(-4.65f);
		picnic->setRotX(-4.65f);
		picnic->setNextRotY(0.0f);
		picnic->setRotY(0.0f);
		picnic->setNextRotZ(8.49f);
		picnic->setRotZ(8.49f);
		picnic->name = "picnic";
		picnic->ignoreAABB = true;
		ourModel.emplace_back(picnic);
		INFO("carga picnic ok", "FASE3");
	}
	catch (...) {
		ERRORL("Could not load model!", "PICNIC");
	}

	// -----------------------------------------------------------------------
	// NPC (Mujer.glb)
	// Personaje estatico junto al cerezo. Se guardan posicion y rotacion para
	// el disparador de la tecla H y para restaurarla al salir del minijuego.
	// -----------------------------------------------------------------------
	try {
		Model* npc = new Model("models/Modelos de blender/Mujer.glb", main->cameraDetails);
		pos = glm::vec3(-7.0f, terreno->Superficie(-7.0f, 16.0f) + 2.24f, 16.0f);
		escala = glm::vec3(0.30f, 0.30f, 0.30f);
		npc->setTranslate(&pos);
		npc->setNextTranslate(&pos);
		npc->setScale(&escala);
		npc->setNextRotY(180.0f);
		npc->setRotY(180.0f);
		npc->name = "npc_mujer";
		npc->ignoreAABB = true;
		ourModel.emplace_back(npc);
		npcPos = pos;
		npcModel = npc;
		npcPosOriginal = pos;
		npcRotYOriginal = 180.0f;
		npcCargado = true;
		INFO("carga npc ok", "FASE3");
	}
	catch (...) {
		ERRORL("Could not load model!", "NPC");
	}

	// =======================================================================
	// PUENTE TRANSITABLE SOBRE EL LAGO
	// El modelo visible se marca ignoreAABB. La colision se genera con cajas
	// invisibles que siguen la curva de la calzada; cada caja sube menos que
	// MAX_STEP_HEIGHT, por lo que el jugador puede caminar hasta la cima.
	// =======================================================================
	try {
		Model* puenteModel = new Model("models/Modelos de blender/stone arch bridge 3d model.glb", main->cameraDetails);

		const float dx = puente.finX - puente.inicioX;
		const float dy = puente.finY - puente.inicioY;
		const float dz = puente.finZ - puente.inicioZ;
		const float largoHoriz = sqrtf(dx * dx + dz * dz);
		const float largo3D = sqrtf(largoHoriz * largoHoriz + dy * dy);
		// anguloY lleva el eje largo local (+X) de A hacia B; anguloX inclina
		// la calzada para subir de A a B.
		const float anguloY = atan2f(-dz, dx) * 180.0f / (float)M_PI;
		const float anguloX = -atan2f(dy, largoHoriz) * 180.0f / (float)M_PI;
		const float escalaX = largo3D / PUENTE_LARGO_MODELO;
		const float escalaZ = puente.anchoCalzada / PUENTE_CALZADA_ANCHO_MODELO;

		// Punto medio de la calzada; la cresta del arco sobresale
		// PUENTE_DECK_HUMP sobre la recta A-B.
		const glm::vec3 centroCalzada(
			(puente.inicioX + puente.finX) * 0.5f,
			(puente.inicioY + puente.finY) * 0.5f,
			(puente.inicioZ + puente.finZ) * 0.5f);
		glm::mat4 rotacion = glm::mat4(1.0f);
		rotacion = glm::rotate(rotacion, glm::radians(anguloX), glm::vec3(1, 0, 0));
		rotacion = glm::rotate(rotacion, glm::radians(anguloY), glm::vec3(0, 1, 0));
		// La calzada no esta centrada en Z dentro del modelo; se compensa para
		// que su centro caiga exactamente sobre la recta A-B.
		const glm::vec3 centroLocal(
			0.0f,
			(PUENTE_DECK_END + PUENTE_DECK_HUMP) * PUENTE_ESCALA_Y,
			PUENTE_CALZADA_CENTRO_Z * escalaZ);
		const glm::vec3 centroDesplazado = glm::vec3(rotacion * glm::vec4(centroLocal, 1.0f));
		glm::vec3 objetivo = centroCalzada;
		objetivo.y += PUENTE_DECK_HUMP * PUENTE_ESCALA_Y;
		pos = objetivo - centroDesplazado;

		escala = glm::vec3(escalaX, PUENTE_ESCALA_Y, escalaZ);
		puenteModel->setTranslate(&pos);
		puenteModel->setNextTranslate(&pos);
		puenteModel->setScale(&escala);
		puenteModel->setNextRotX(anguloX);
		puenteModel->setRotX(anguloX);
		puenteModel->setNextRotY(anguloY);
		puenteModel->setRotY(anguloY);
		puenteModel->name = "puente_siguiente_area";
		puenteModel->ignoreAABB = true;
		ourModel.emplace_back(puenteModel);

		// Cajas de colision invisibles que reproducen la calzada. Cada caja
		// hereda el giro del puente y su cara superior sigue el arco.
		const float paso = largoHoriz / PUENTE_SEGMENTOS;
		const float fondo = fminf(puente.inicioY, puente.finY) - 12.0f;
		const float dirX = dx / largoHoriz;
		const float dirZ = dz / largoHoriz;
		const float pendiente = dy / largoHoriz;
		const float centroY = (puente.inicioY + puente.finY) * 0.5f;
		for (int s = 0; s < (int)PUENTE_SEGMENTOS; s++) {
			const float u = -largoHoriz * 0.5f + (s + 0.5f) * paso;
			// f = -1 en el extremo A, 0 en la cima, +1 en el extremo B.
			const float f = u / (largoHoriz * 0.5f);
			const float topY = centroY + pendiente * u +
				PUENTE_DECK_HUMP * PUENTE_ESCALA_Y * cosf(1.57079632679f * f);
			const float altoCaja = topY - fondo;

			std::vector<Vertex> cube = init_cube(0.0f, 0.0f, 0.0f, 0.5f, 0.5f, 0.5f);
			std::vector<unsigned int> cubeIndex = getCubeIndex();
			Model* collider = new Model(cube, cube.size(), cubeIndex, cubeIndex.size(), main->cameraDetails);
			collider->buildKDtree();
			glm::vec3 colliderPos(centroCalzada.x + dirX * u, (topY + fondo) * 0.5f,
				centroCalzada.z + dirZ * u);
			glm::vec3 colliderScale(paso * 0.98f, altoCaja, puente.anchoCalzada * 0.94f);
			collider->setTranslate(&colliderPos);
			collider->setNextTranslate(&colliderPos);
			collider->setScale(&colliderScale);
			collider->setRotY(anguloY);
			collider->setNextRotY(anguloY);
			collider->name = "puente_colision_" + std::to_string(s);
			collider->visible = false;
			collider->indestructible = true;
			ourModel.emplace_back(collider);
		}
		INFO("carga puente de la siguiente area ok", "PUENTES");
	}
	catch (...) {
		ERRORL("Could not load model!", "PUENTES");
	}

	// =======================================================================
	// ARENA DE BALONCESTO (MESETA ESTE)
	// El estadio mide 100 x 170 y se apoya en una meseta plana del terreno
	// (x 45..165, z -159..31). El GLB viene en Z-up y con coordenadas de
	// miles de unidades: se rota -90 en X y se escala segun su AABB real.
	// La fachada no trae puerta, por eso se recorta una abertura en el shader.
	// =======================================================================
	try {
		const float ARENA_ANCHO = 100.0f;  // eje X (ancho)
		const float ARENA_LARGO = 170.0f;  // eje Z (largo)
		const float ARENA_X0 = 55.0f;      // borde oeste (fachada con la puerta)
		const float ARENA_Z_CENTRO = -65.0f;
		const float DOOR_HALF = 5.0f;      // medio hueco de 10 m en el lado oeste
		const float DOOR_HEIGHT = 8.0f;    // alto del hueco
		const float DOOR_DEPTH = 3.0f;     // profundidad del recorte

		// Limites reales del GLB (medidos sobre sus posiciones).
		const float RAW_MIN_X = 997.5551f;
		const float RAW_MAX_X = 2518.3440f;
		const float RAW_MIN_Y = 1177.6190f;
		const float RAW_MAX_Y = 3697.9319f;
		const float RAW_MIN_Z = -0.012288f;

		const float sx = ARENA_ANCHO / (RAW_MAX_X - RAW_MIN_X);
		const float sy = ARENA_LARGO / (RAW_MAX_Y - RAW_MIN_Y);
		const float sz = sy; // conserva la proporcion alto/largo del estadio
		const float rawCentroY = (RAW_MIN_Y + RAW_MAX_Y) * 0.5f;

		// La meseta es plana (20.0 m). El piso se deja 0.10 m por encima para
		// evitar z-fighting con el terreno.
		const float ARENA_FLOOR_Y = terreno->Superficie(
			ARENA_X0 + ARENA_ANCHO * 0.5f, ARENA_Z_CENTRO) + 0.10f;

		// El ultimo argumento descarta las mallas de contorno "edge_color..."
		// de Sketchfab (lineas sueltas sobre las superficies).
		Model* arenaBaloncesto = new Model(
			"models/Modelos de blender/basketball_-_aizismus.glb",
			main->cameraDetails, false, true, false, true);
		// Con rotX = -90: X local -> X mundo, Y local -> -Z mundo,
		// Z local -> Y mundo.
		pos = glm::vec3(
			ARENA_X0 - sx * RAW_MIN_X,
			ARENA_FLOOR_Y - sz * RAW_MIN_Z,
			ARENA_Z_CENTRO + sy * rawCentroY);
		escala = glm::vec3(sx, sy, sz);
		arenaBaloncesto->setTranslate(&pos);
		arenaBaloncesto->setNextTranslate(&pos);
		arenaBaloncesto->setScale(&escala);
		arenaBaloncesto->setRotX(-90.0f);
		arenaBaloncesto->setNextRotX(-90.0f);
		arenaBaloncesto->setRotY(0.0f);
		arenaBaloncesto->setNextRotY(0.0f);
		arenaBaloncesto->name = "arena_baloncesto";
		// El AABB completo (100x170x45) impediria entrar. El piso y las paredes
		// reales se agregan como colisionadores mas abajo.
		arenaBaloncesto->ignoreAABB = true;
		// Recorte de puerta en el shader: se abre un hueco rectangular en el
		// centro del lado oeste. Empieza 0.10 m sobre el piso para no borrar
		// el suelo visible al entrar.
		arenaBaloncesto->doorClipEnabled = true;
		arenaBaloncesto->doorClipMin = glm::vec3(
			ARENA_X0 - 1.0f,
			ARENA_FLOOR_Y + 0.10f,
			ARENA_Z_CENTRO - DOOR_HALF);
		arenaBaloncesto->doorClipMax = glm::vec3(
			ARENA_X0 + DOOR_DEPTH,
			ARENA_FLOOR_Y + DOOR_HEIGHT,
			ARENA_Z_CENTRO + DOOR_HALF);
		ourModel.emplace_back(arenaBaloncesto);

		// Marco visible de la puerta: tapa los bordes del recorte y da
		// profundidad al acceso. Es decorativo (ignoreAABB).
		auto addDoorFrameBox = [&](float centerX, float centerY, float centerZ,
			float sizeX, float sizeY, float sizeZ, const std::string& frameName) {
			std::vector<Vertex> cube = init_cube(0.0f, 0.0f, 0.0f, 0.5f, 0.5f, 0.5f);
			std::vector<unsigned int> cubeIndex = getCubeIndex();
			Model* frame = new Model(cube, cube.size(), cubeIndex, cubeIndex.size(), main->cameraDetails);
			glm::vec3 framePos(centerX, centerY, centerZ);
			glm::vec3 frameScale(sizeX, sizeY, sizeZ);
			frame->setTranslate(&framePos);
			frame->setNextTranslate(&framePos);
			frame->setScale(&frameScale);
			frame->name = frameName;
			frame->ignoreAABB = true;
			Material frameMat{};
			frameMat.hasAmbient = true;  frameMat.Ambient = glm::vec3(0.08f);
			frameMat.hasDiffuse = true;  frameMat.Diffuse = glm::vec3(0.10f);
			frameMat.hasSpecular = true; frameMat.Specular = glm::vec3(0.35f);
			frameMat.hasShininess = true; frameMat.Shininess = 24.0f;
			frame->meshes[0]->materials.push_back(frameMat);
			ourModel.emplace_back(frame);
		};
		const float frameX = ARENA_X0 + 1.0f;      // de x-1 a x+3 alrededor de la fachada
		const float frameW = 4.0f;
		addDoorFrameBox(frameX, ARENA_FLOOR_Y + DOOR_HEIGHT * 0.5f,
			ARENA_Z_CENTRO - DOOR_HALF - 0.5f, frameW, DOOR_HEIGHT, 1.0f, "arena_marco_puerta_sur");
		addDoorFrameBox(frameX, ARENA_FLOOR_Y + DOOR_HEIGHT * 0.5f,
			ARENA_Z_CENTRO + DOOR_HALF + 0.5f, frameW, DOOR_HEIGHT, 1.0f, "arena_marco_puerta_norte");
		addDoorFrameBox(frameX, ARENA_FLOOR_Y + DOOR_HEIGHT + 0.5f,
			ARENA_Z_CENTRO, frameW, 1.0f, DOOR_HALF * 2.0f + 2.0f, "arena_marco_puerta_dintel");

		// addArenaBox crea un colisionador invisible a partir de su cara
		// inferior y superior (asi el centro queda exacto en el piso).
		auto addArenaBox = [&](float centerX, float bottomY, float topY, float centerZ,
			float sizeX, float sizeZ, const std::string& colliderName) {
			std::vector<Vertex> cube = init_cube(0.0f, 0.0f, 0.0f, 0.5f, 0.5f, 0.5f);
			std::vector<unsigned int> cubeIndex = getCubeIndex();
			Model* collider = new Model(cube, cube.size(), cubeIndex, cubeIndex.size(), main->cameraDetails);
			collider->buildKDtree();
			glm::vec3 colliderPos(centerX, (topY + bottomY) * 0.5f, centerZ);
			glm::vec3 colliderScale(sizeX, topY - bottomY, sizeZ);
			collider->setTranslate(&colliderPos);
			collider->setNextTranslate(&colliderPos);
			collider->setScale(&colliderScale);
			collider->name = colliderName;
			collider->visible = false;
			collider->indestructible = true;
			ourModel.emplace_back(collider);
		};

		// Paredes perimetrales invisibles. Se registran antes que el piso
		// porque el bucle de colision se detiene en el primer modelo que
		// intersecta. El lado oeste deja el mismo hueco de 10 m que la
		// abertura visual. La base coincide con el piso para no duplicar caras.
		const float WALL_T = 0.8f;
		const float WALL_BOTTOM = ARENA_FLOOR_Y;
		const float WALL_TOP = ARENA_FLOOR_Y + 6.0f;
		const float westX = ARENA_X0 + WALL_T * 0.5f;
		const float segmentLength = ARENA_LARGO * 0.5f - DOOR_HALF;
		const float segmentCenter = (ARENA_LARGO * 0.5f + DOOR_HALF) * 0.5f;
		addArenaBox(westX, WALL_BOTTOM, WALL_TOP, ARENA_Z_CENTRO - segmentCenter,
			WALL_T, segmentLength, "arena_pared_oeste_sur");
		addArenaBox(westX, WALL_BOTTOM, WALL_TOP, ARENA_Z_CENTRO + segmentCenter,
			WALL_T, segmentLength, "arena_pared_oeste_norte");
		addArenaBox(ARENA_X0 + ARENA_ANCHO - WALL_T * 0.5f, WALL_BOTTOM, WALL_TOP, ARENA_Z_CENTRO,
			WALL_T, ARENA_LARGO, "arena_pared_este");
		addArenaBox(ARENA_X0 + ARENA_ANCHO * 0.5f, WALL_BOTTOM, WALL_TOP,
			ARENA_Z_CENTRO - ARENA_LARGO * 0.5f + WALL_T * 0.5f,
			ARENA_ANCHO, WALL_T, "arena_pared_sur");
		addArenaBox(ARENA_X0 + ARENA_ANCHO * 0.5f, WALL_BOTTOM, WALL_TOP,
			ARENA_Z_CENTRO + ARENA_LARGO * 0.5f - WALL_T * 0.5f,
			ARENA_ANCHO, WALL_T, "arena_pared_norte");

		// Piso transitable de toda la arena: una sola caja. Su cara superior
		// queda 3 cm por debajo del piso visible para que las lineas del
		// hitbox no hagan z-fighting contra el piso del modelo.
		const float ARENA_FLOOR_COLLIDER_TOP = ARENA_FLOOR_Y - 0.03f;
		addArenaBox(ARENA_X0 + ARENA_ANCHO * 0.5f, ARENA_FLOOR_Y - 2.0f, ARENA_FLOOR_COLLIDER_TOP,
			ARENA_Z_CENTRO, ARENA_ANCHO, ARENA_LARGO, "arena_piso");

		arenaActiva = true;
		arenaPisoY = ARENA_FLOOR_Y;
		arenaMinX = ARENA_X0;
		arenaMaxX = ARENA_X0 + ARENA_ANCHO;
		arenaMinZ = ARENA_Z_CENTRO - ARENA_LARGO * 0.5f;
		arenaMaxZ = ARENA_Z_CENTRO + ARENA_LARGO * 0.5f;
		INFO("carga arena de baloncesto ok (meseta este)", "ARENA");
	}
	catch (...) {
		ERRORL("Could not load model!", "ARENA");
	}
	// =======================================================================
	// FIN DE LA CARGA DE MODELOS
	// =======================================================================

	// Texto y billboard de prueba de la plantilla.
	std::wstring prueba(L"Esta es una prueba");
	ourText.emplace_back(new Texto(prueba, 0.30, 0, 0, SCR_HEIGHT, 0, camara->cameraDetails));
	billBoard2D.emplace_back(new Billboard2D((WCHAR*)L"billboards/awesomeface.png", 6, 6, 100, 200, 0, camara->cameraDetails));
	scale = glm::vec3(100.0f, 100.0f, 0.0f);
	billBoard2D.back()->setScale(&scale);

	// HUD del minijuego (solo se dibuja con rhythmMode activo).
	initRhythmHud();
}

// ===========================================================================
// HUD DEL MINIJUEGO
// Crea los sprites y textos que se muestran durante el modo ritmo:
// receptores, pools de notas, barra de vida, score, combo y avisos.
// ===========================================================================
void Scenario::initRhythmHud() {
	const float laneSpacing = 70.0f;
	const float center = SCR_WIDTH * 0.5f;
	const float receptorY = (float)SCR_HEIGHT - 105.0f;

	// Receptores (flechas grises) en la parte inferior (scroll hacia abajo).
	WCHAR* arrowPaths[4] = {
		(WCHAR*)L"fnf/arrow_left.png",
		(WCHAR*)L"fnf/arrow_down.png",
		(WCHAR*)L"fnf/arrow_up.png",
		(WCHAR*)L"fnf/arrow_right.png"
	};
	for (int i = 0; i < 4; i++) {
		Billboard2D* receptor = new Billboard2D(arrowPaths[i], 1.0f, 1.0f,
			center + (i - 1.5f) * laneSpacing, receptorY, 0.0f, camara->cameraDetails);
		glm::vec3 s(64.0f, 64.0f, 0.0f);
		receptor->setScale(&s);
		rhythmReceptores.push_back(receptor);
	}

	// Notas de colores: left=purple, down=blue, up=green, right=red.
	WCHAR* notePaths[4] = {
		(WCHAR*)L"fnf/note_left.png",
		(WCHAR*)L"fnf/note_down.png",
		(WCHAR*)L"fnf/note_up.png",
		(WCHAR*)L"fnf/note_right.png"
	};

	// Pools de sprites por carril: cabezas (nota normal o inicio de hold) y
	// colas (fin de la nota larga). Se reciclan con una lista de indices libres.
	for (int lane = 0; lane < 4; lane++) {
		for (int i = 0; i < RHYTHM_POOL_PER_LANE; i++) {
			Billboard2D* head = new Billboard2D(notePaths[lane], 1.0f, 1.0f,
				-1000.0f, -1000.0f, 0.0f, camara->cameraDetails);
			glm::vec3 hs(RHYTHM_NOTE_SIZE, RHYTHM_NOTE_SIZE, 0.0f);
			head->setScale(&hs);
			headPool[lane].push_back(head);
			headFree[lane].push_back(i);

			Billboard2D* tail = new Billboard2D(notePaths[lane], 1.0f, 1.0f,
				-1000.0f, -1000.0f, 0.0f, camara->cameraDetails);
			glm::vec3 ts(RHYTHM_NOTE_SIZE, RHYTHM_NOTE_SIZE, 0.0f);
			tail->setScale(&ts);
			tailPool[lane].push_back(tail);
			tailFree[lane].push_back(i);
		}
	}

	// Barra de vida (rojo a la izquierda / verde a la derecha) e icono.
	rhythmBarraVida = new Billboard2D((WCHAR*)L"fnf/healthbar.png", 1.0f, 1.0f,
		center, SCR_HEIGHT - 26.0f, 0.0f, camara->cameraDetails);
	glm::vec3 barScale(560.0f, 20.0f, 0.0f);
	rhythmBarraVida->setScale(&barScale);

	rhythmIcono = new Billboard2D((WCHAR*)L"fnf/icon_bf.png", 1.0f, 1.0f,
		center, SCR_HEIGHT - 26.0f, 0.0f, camara->cameraDetails);
	glm::vec3 iconScale(40.0f, 40.0f, 0.0f);
	rhythmIcono->setScale(&iconScale);

	// Playfield: columna vertical negra detras de los carriles para que las
	// notas resalten y el jugador no se confunda.
	rhythmPlayfield = new Billboard2D((WCHAR*)L"fnf/black.png", 1.0f, 1.0f,
		center, SCR_HEIGHT * 0.5f, 0.0f, camara->cameraDetails);
	glm::vec3 playScale(300.0f, (float)SCR_HEIGHT, 0.0f);
	rhythmPlayfield->setScale(&playScale);

	rhythmScore = new Texto((WCHAR*)L"SCORE: 0", 0.24f, 0.0f, 15.0f, 18.0f, 0.0f, camara->cameraDetails);
	rhythmCombo = new Texto((WCHAR*)L"COMBO: 0", 0.20f, 0.0f, 15.0f, 48.0f, 0.0f, camara->cameraDetails);
	rhythmSalir = new Texto((WCHAR*)L"H: SALIR", 0.20f, 0.0f, 15.0f, 76.0f, 0.0f, camara->cameraDetails);
	rhythmTitulo = new Texto((WCHAR*)L"Six Trillion Years", 0.16f, 0.0f, 15.0f, 104.0f, 0.0f, camara->cameraDetails);
	rhythmRating = new Texto((WCHAR*)L"", 0.34f, 0.0f, center - 70.0f, receptorY - 80.0f, 0.0f, camara->cameraDetails);
	rhythmResult = new Texto((WCHAR*)L"", 0.5f, 0.0f, center - 130.0f, SCR_HEIGHT * 0.5f - 40.0f, 0.0f, camara->cameraDetails);
	promptInteract = new Texto((WCHAR*)L"Presiona H para jugar", 0.28f, 0.0f,
		center - 150.0f, SCR_HEIGHT - 42.0f, 0.0f, camara->cameraDetails);
}

// ---------------------------------------------------------------------------
// jugadorCercaNPC()
// Devuelve true si el jugador esta a menos de 12 unidades (en XZ) de la NPC.
// Es el disparador que habilita el aviso "Presiona H para jugar".
// ---------------------------------------------------------------------------
bool Scenario::jugadorCercaNPC() {
	if (!npcCargado) return false;
	glm::vec3 p = *camara->getTranslate();
	const float dx = p.x - npcPos.x;
	const float dz = p.z - npcPos.z;
	return (dx * dx + dz * dz) <= 12.0f * 12.0f;
}

// ---------------------------------------------------------------------------
// interact()
// Se llama al pulsar H: si el minijuego esta activo, sale; si el jugador
// esta cerca de la NPC, entra al minijuego.
// ---------------------------------------------------------------------------
void Scenario::interact() {
	if (rhythmMode) {
		exitRhythm();
		return;
	}
	if (jugadorCercaNPC())
		enterRhythm();
}

// ---------------------------------------------------------------------------
// enterRhythm()
// Guarda el estado del jugador, inicializa audio y chart, coloca a los dos
// personajes frente a frente y activa el modo ritmo.
// ---------------------------------------------------------------------------
void Scenario::enterRhythm() {
	jugadorPosGuardada = *camara->getTranslate();
	jugadorRotYGuardada = camara->getRotY();
	camaraPitchGuardado = camara->cameraDetails->getPitch();
	primeraPersonaGuardada = camara->cameraDetails->getFirstPerson();
	if (npcModel != NULL) {
		npcPosOriginal = *npcModel->getTranslate();
		npcRotYOriginal = npcModel->getRotY();
	}

	// Audio: el motor y los sonidos se cargan una sola vez.
	AudioManager& audio = AudioManager::get();
	if (!audio.isReady()) {
		audio.init();
		audio.loadSong("fnf/audio.mp3");
		audio.loadSFX(AudioManager::SFX_MISS1, "fnf/missnote1.ogg");
		audio.loadSFX(AudioManager::SFX_MISS2, "fnf/missnote2.ogg");
		audio.loadSFX(AudioManager::SFX_MISS3, "fnf/missnote3.ogg");
		audio.loadSFX(AudioManager::SFX_HIT, "fnf/hitnote.ogg");
		audio.loadSFX(AudioManager::SFX_COMBO, "fnf/combo.ogg");
	}

	// El chart (.osu) solo se lee la primera vez.
	loadChart();

	// Congela la animacion de los personajes durante el minijuego.
	camara->setAnimation(1);
	camara->setAnimationFrozen(true);
	if (npcModel != NULL)
		npcModel->setAnimationFrozen(true);

	resetRhythm();

	// Jugador a la derecha, mirando hacia la NPC.
	glm::vec3 p(-94.0f, 8.45f, 46.0f);
	camara->setTranslate(&p);
	camara->setNextTranslate(&p);
	camara->setRotY(90.0f);
	camara->setNextRotY(90.0f);
	camara->getVelocity()->y = 0.0f;
	camara->cameraDetails->setFirstPerson(false);

	// NPC a la izquierda, mirando al jugador.
	if (npcModel != NULL) {
		glm::vec3 mujer(-82.0f, 10.67f, 46.0f);
		npcModel->setTranslate(&mujer);
		npcModel->setNextTranslate(&mujer);
		npcModel->setRotY(270.0f);
		npcModel->setNextRotY(270.0f);
	}

	rhythmMode = true;
	audio.playSong();
	updateRhythmHud();
}

// ---------------------------------------------------------------------------
// exitRhythm()
// Detiene la cancion, descongela animaciones y devuelve al jugador y a la NPC
// a la posicion y orientacion que tenian antes de entrar.
// ---------------------------------------------------------------------------
void Scenario::exitRhythm() {
	rhythmMode = false;
	AudioManager::get().stopSong();

	camara->setAnimationFrozen(false);
	if (npcModel != NULL)
		npcModel->setAnimationFrozen(false);

	camara->setTranslate(&jugadorPosGuardada);
	camara->setNextTranslate(&jugadorPosGuardada);
	camara->setRotY(jugadorRotYGuardada);
	camara->setNextRotY(jugadorRotYGuardada);
	camara->getVelocity()->y = 0.0f;
	camara->cameraDetails->setPitch(camaraPitchGuardado);
	camara->cameraDetails->setFirstPerson(primeraPersonaGuardada);
	camara->cameraDetails->CamaraUpdate(camara->getRotY(), camara->getTranslate());

	if (npcModel != NULL) {
		npcModel->setTranslate(&npcPosOriginal);
		npcModel->setNextTranslate(&npcPosOriginal);
		npcModel->setRotY(npcRotYOriginal);
		npcModel->setNextRotY(npcRotYOriginal);
	}
}

// ---------------------------------------------------------------------------
// updateRhythmHud()
// Se ejecuta cada frame mientras rhythmMode esta activo. Mantiene fijos a los
// personajes y la camara, lee la posicion de la cancion, actualiza las notas,
// resuelve victoria/derrota y redibuja score, combo, vida y receptores.
// ---------------------------------------------------------------------------
void Scenario::updateRhythmHud() {
	// La escena base sigue aplicando gravedad y colisiones, por eso la
	// posicion de los personajes se reafirma en cada frame.
	glm::vec3 p(-94.0f, 8.45f, 46.0f);
	camara->setTranslate(&p);
	camara->setNextTranslate(&p);
	camara->setRotY(90.0f);
	camara->setNextRotY(90.0f);
	camara->getVelocity()->y = 0.0f;
	camara->cameraDetails->setFirstPerson(false);

	if (npcModel != NULL) {
		glm::vec3 mujer(-82.0f, 10.67f, 46.0f);
		npcModel->setTranslate(&mujer);
		npcModel->setNextTranslate(&mujer);
		npcModel->setRotY(270.0f);
		npcModel->setNextRotY(270.0f);
	}

	// Camara fija al frente (sur), mirando al punto medio entre ambos.
	camara->cameraDetails->CamaraUpdate(camara->getRotY(), camara->getTranslate());
	glm::vec3 camPos(-88.0f, 11.2f, 26.0f);
	camara->cameraDetails->setPosition(camPos);
	camara->cameraDetails->lookAt(glm::vec3(-88.0f, 10.6f, 46.0f));

	float dt = (float)gameTime.deltaTime / 1000.0f;
	if (dt < 0.0f) dt = 0.0f;
	if (dt > 0.05f) dt = 0.05f;

	songTimeMs = AudioManager::get().songPositionMs();

	if (!rhythmOver) {
		handleRhythmInput();
		updateNotes(dt);

		if (songTimeMs >= chartEndMs || (AudioManager::get().hasSong() && AudioManager::get().songAtEnd())) {
			finishRhythm(true);
		} else if (rhythmHealth <= 0.0f) {
			finishRhythm(false);
		}
	} else {
		rhythmOverTimer += dt;
		if (rhythmOverTimer >= 2.5) {
			exitRhythm();
			return;
		}
	}

	// Rating (texto que se desvanece).
	if (rhythmRatingTimer > 0.0f) {
		rhythmRatingTimer -= dt;
		if (rhythmRatingTimer <= 0.0f && rhythmRating)
			rhythmRating->initTexto((WCHAR*)L"");
	}

	// Score / combo (solo al cambiar).
	if (lastScoreDrawn != rhythmScoreVal) {
		WCHAR buf[64];
		swprintf(buf, 64, L"SCORE: %d", rhythmScoreVal);
		rhythmScore->initTexto(buf);
		lastScoreDrawn = rhythmScoreVal;
	}
	if (lastComboDrawn != rhythmComboVal) {
		WCHAR buf[64];
		swprintf(buf, 64, L"COMBO: %d", rhythmComboVal);
		rhythmCombo->initTexto(buf);
		lastComboDrawn = rhythmComboVal;
	}

	// Barra de vida: el icono se desplaza segun la salud (0..100, centro=50).
	const float center = SCR_WIDTH * 0.5f;
	float barW = fminf(560.0f, (float)SCR_WIDTH - 40.0f);
	glm::vec3 bp(center, SCR_HEIGHT - 26.0f, 0.0f);
	rhythmBarraVida->setTranslate(&bp);
	glm::vec3 bs(barW, 20.0f, 0.0f);
	rhythmBarraVida->setScale(&bs);

	float health = rhythmHealth < 0.0f ? 0.0f : (rhythmHealth > 100.0f ? 100.0f : rhythmHealth);
	float iconX = center + (health - 50.0f) / 50.0f * (barW * 0.5f);
	glm::vec3 ip(iconX, SCR_HEIGHT - 26.0f, 0.0f);
	rhythmIcono->setTranslate(&ip);
	glm::vec3 is(40.0f, 40.0f, 0.0f);
	rhythmIcono->setScale(&is);

	// Playfield (se reajusta si la ventana cambia de tamano).
	if (rhythmPlayfield) {
		glm::vec3 pp(center, SCR_HEIGHT * 0.5f, 0.0f);
		rhythmPlayfield->setTranslate(&pp);
		glm::vec3 ps(300.0f, (float)SCR_HEIGHT, 0.0f);
		rhythmPlayfield->setScale(&ps);
	}

	// Animacion de las flechas receptoras: se "pisan" al presionar la tecla y
	// hacen un "pop" breve al acertar una nota.
	const float receptorY = (float)SCR_HEIGHT - 105.0f;
	for (int i = 0; i < (int)rhythmReceptores.size(); i++) {
		float s = 64.0f;
		float y = receptorY;
		if (receptorFlash[i] > 0.0f) {
			s = 64.0f + 16.0f * receptorFlash[i]; // 64 -> 80 -> 64
			receptorFlash[i] -= dt * 10.0f;
			if (receptorFlash[i] < 0.0f) receptorFlash[i] = 0.0f;
		}
		if (receptorPressed[i]) {
			s = 56.0f;   // flecha pisada
			y += 4.0f;
		}
		glm::vec3 rp(laneX(i), y, 0.0f);
		rhythmReceptores[i]->setTranslate(&rp);
		glm::vec3 rs(s, s, 0.0f);
		rhythmReceptores[i]->setScale(&rs);
	}
}

// ===========================================================================
// LOGICA DEL MINIJUEGO
// Flujo: loadChart lee las notas -> updateNotes las hace caer ->
// handleRhythmInput detecta las teclas -> judgeHit/registerMiss resuelven
// puntos y vida -> finishRhythm decide victoria o derrota.
// ===========================================================================

// Devuelve la coordenada X del centro de un carril (0..3).
float Scenario::laneX(int lane) {
	return SCR_WIDTH * 0.5f + (lane - 1.5f) * RHYTHM_LANE_SPACING;
}

// ---------------------------------------------------------------------------
// loadChart()
// Lee "fnf/hyper.osu" (formato osu!mania 4K) y llena chartNotes. Cada linea
// de [HitObjects] tiene: x, y, tiempo, tipo, sonido, parametros...
// El carril se deduce de x: lane = x * 4 / 512.
// ---------------------------------------------------------------------------
void Scenario::loadChart() {
	if (chartLoaded)
		return;
	chartLoaded = true; // evita reintentos si falla la apertura

	std::ifstream file("fnf/hyper.osu");
	if (!file.is_open()) {
		ERRORL("No se pudo abrir fnf/hyper.osu", "RITMO");
		return;
	}

	std::string line;
	bool inHitObjects = false;
	while (std::getline(file, line)) {
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		if (line.rfind("[HitObjects]", 0) == 0) {
			inHitObjects = true;
			continue;
		}
		if (!inHitObjects)
			continue;
		if (line.empty())
			continue;
		if (line[0] == '[')
			break;

	// Formato osu!mania: x,y,tiempo,tipo,hitSound,parametros...
		std::vector<std::string> parts;
		std::stringstream ss(line);
		std::string token;
		while (std::getline(ss, token, ','))
			parts.push_back(token);
		if (parts.size() < 4)
			continue;

		int x = atoi(parts[0].c_str());
		int time = atoi(parts[2].c_str());
		int type = atoi(parts[3].c_str());

		// Columna mania 4K (CircleSize = 4): col = floor(x * 4 / 512).
		int lane = x * 4 / 512;
		if (lane < 0) lane = 0;
		if (lane > 3) lane = 3;

		RhythmNote n;
		n.lane = lane;
		n.timeMs = (double)time;
		n.isHold = ((type & 128) != 0);
		n.endMs = 0.0;
		if (n.isHold && parts.size() >= 6) {
			std::string endStr = parts[5];
			size_t colon = endStr.find(':');
			if (colon != std::string::npos)
				endStr = endStr.substr(0, colon);
			n.endMs = (double)atoi(endStr.c_str());
			if (n.endMs <= n.timeMs)
				n.endMs = n.timeMs + 100.0;
		}

		chartNotes.push_back(n);
		if (n.timeMs > chartEndMs) chartEndMs = n.timeMs;
		if (n.endMs > chartEndMs) chartEndMs = n.endMs;
	}
	file.close();
	chartEndMs += 1500.0; // margen final tras la ultima nota
	INFO("Chart cargado: " + std::to_string(chartNotes.size()) + " notas", "RITMO");
}

// ---------------------------------------------------------------------------
// resetRhythm()
// Reinicia toda la partida: puntaje, vida, combo, notas activas y los pools
// de sprites vuelven a estar libres.
// ---------------------------------------------------------------------------
void Scenario::resetRhythm() {
	activeNotes.clear();
	nextSpawn = 0;
	songTimeMs = 0.0;
	rhythmHealth = 50.0f;
	rhythmScoreVal = 0;
	rhythmComboVal = 0;
	lastScoreDrawn = -1;
	lastComboDrawn = -1;
	rhythmOver = false;
	rhythmWin = false;
	rhythmOverTimer = 0.0;
	rhythmRatingTimer = 0.0f;
	for (int l = 0; l < 4; l++) {
		holdingLane[l] = -1;
		receptorFlash[l] = 0.0f;
		receptorPressed[l] = false;
	}

	// Devolver todos los sprites a sus listas libres.
	for (int lane = 0; lane < 4; lane++) {
		headFree[lane].clear();
		tailFree[lane].clear();
		for (int i = 0; i < (int)headPool[lane].size(); i++)
			headFree[lane].push_back(i);
		for (int i = 0; i < (int)tailPool[lane].size(); i++)
			tailFree[lane].push_back(i);
	}

	if (rhythmRating)
		rhythmRating->initTexto((WCHAR*)L"");
	if (rhythmResult)
		rhythmResult->initTexto((WCHAR*)L"");
}

// Toma un sprite libre del pool. Devuelve -1 si el carril esta lleno.
int Scenario::acquireHead(int lane) {
	if (headFree[lane].empty())
		return -1;
	int idx = headFree[lane].back();
	headFree[lane].pop_back();
	return idx;
}

// Lo mismo para la cola de las notas largas.
int Scenario::acquireTail(int lane) {
	if (tailFree[lane].empty())
		return -1;
	int idx = tailFree[lane].back();
	tailFree[lane].pop_back();
	return idx;
}

void Scenario::releaseHead(int lane, int idx) {
	if (idx < 0 || idx >= (int)headPool[lane].size())
		return;
	// Defensa: evita insertar dos veces el mismo indice en la lista libre;
	// si se duplicara, dos notas compartirian sprite.
	if (std::find(headFree[lane].begin(), headFree[lane].end(), idx) != headFree[lane].end())
		return;
	glm::vec3 off(-1000.0f, -1000.0f, 0.0f);
	headPool[lane][idx]->setTranslate(&off);
	headFree[lane].push_back(idx);
}

void Scenario::releaseTail(int lane, int idx) {
	if (idx < 0 || idx >= (int)tailPool[lane].size())
		return;
	if (std::find(tailFree[lane].begin(), tailFree[lane].end(), idx) != tailFree[lane].end())
		return;
	glm::vec3 off(-1000.0f, -1000.0f, 0.0f);
	tailPool[lane][idx]->setTranslate(&off);
	tailFree[lane].push_back(idx);
}

// ---------------------------------------------------------------------------
// handleRhythmInput()
// Lee las teclas A, S, K, L. Una pulsacion se detecta por cambio de estado o
// por KEYS_PRESSED (pulsacion corta entre frames). Al presionar se juzga el
// golpe; al soltar se cierra la nota larga.
// ---------------------------------------------------------------------------
void Scenario::handleRhythmInput() {
	for (int lane = 0; lane < 4; lane++) {
		int k = RHYTHM_KEYS[lane];
		// Una pulsacion cuenta tanto si el cambio de estado se detecta en este
		// frame como si ocurrio entre frames (KEYS_PRESSED). Asi un toque muy
		// rapido no se pierde y la nota no se marca como fallo sin motivo.
		bool justPressed = (KEYS[k] && !prevKEYS[k]) || KEYS_PRESSED[k];
		if (justPressed) {
			receptorPressed[lane] = KEYS[k];
			judgeHit(lane);
			// Si el toque fue tan corto que la tecla ya esta suelta, cerramos
			// de inmediato cualquier nota larga iniciada (sin penalizacion).
			if (!KEYS[k])
				judgeHoldRelease(lane);
		}
		if (!KEYS[k] && prevKEYS[k]) {   // recien soltada
			receptorPressed[lane] = false;
			judgeHoldRelease(lane);
		}
	}
}

// ---------------------------------------------------------------------------
// judgeHit()
// Busca la nota activa mas cercana del carril dentro de la ventana de acierto
// (145 ms). Segun la diferencia con el tiempo de la cancion otorga:
//   SICK (<=45 ms) 350 puntos y +2.0 de vida
//   GOOD (<=90 ms) 200 puntos y +1.5 de vida
//   BAD  (<=145 ms) 100 puntos y +0.5 de vida
// Tambien actualiza combo, rating, sonido y la animacion del receptor.
// ---------------------------------------------------------------------------
void Scenario::judgeHit(int lane) {
	// Busca la nota activa mas cercana en este carril dentro de la ventana.
	int bestIdx = -1;
	double bestDiff = 1e9;
	for (int i = 0; i < (int)activeNotes.size(); i++) {
		ActiveNote& n = activeNotes[i];
		if (n.done || n.hit || n.missed)
			continue;
		const RhythmNote& rn = chartNotes[n.index];
		if (rn.lane != lane)
			continue;
		double diff = songTimeMs - rn.timeMs;
		if (fabs(diff) > RHYTHM_BAD_WINDOW)
			continue;
		if (fabs(diff) < fabs(bestDiff)) {
			bestDiff = diff;
			bestIdx = i;
		}
	}
	if (bestIdx < 0)
		return; // golpe fantasma: se ignora

	ActiveNote& n = activeNotes[bestIdx];
	const RhythmNote& rn = chartNotes[n.index];
	double diff = fabs(songTimeMs - rn.timeMs);

	int points;
	float hp;
	const wchar_t* rating;
	if (diff <= RHYTHM_SICK_WINDOW)      { points = 350; hp = 2.0f; rating = L"SICK!"; }
	else if (diff <= RHYTHM_GOOD_WINDOW) { points = 200; hp = 1.5f; rating = L"GOOD"; }
	else                                 { points = 100; hp = 0.5f; rating = L"BAD"; }

	rhythmScoreVal += points;
	rhythmComboVal++;
	rhythmHealth += hp;
	if (rhythmHealth > 100.0f)
		rhythmHealth = 100.0f;

	showRating(rating);
	receptorFlash[lane] = 1.0f;   // animacion "pop" de la flecha
	AudioManager::get().playSFX(AudioManager::SFX_HIT);
	if (rhythmComboVal > 0 && rhythmComboVal % 50 == 0)
		AudioManager::get().playSFX(AudioManager::SFX_COMBO);

	// La flecha acertada se retira de inmediato; es la respuesta visual que el
	// jugador espera al pulsar. Las notas falladas siguen cayendo (registerMiss).
	n.hit = true;
	n.done = true;
	n.held = false;
	releaseHead(rn.lane, n.headSprite); n.headSprite = -1;
	releaseTail(rn.lane, n.tailSprite); n.tailSprite = -1;
}

// Cierra la nota larga del carril. El golpe ya se resolvio al presionar.
void Scenario::judgeHoldRelease(int lane) {
	holdingLane[lane] = -1;
}

// ---------------------------------------------------------------------------
// registerMiss()
// Marca una nota como fallada: rompe el combo, resta 6 de vida, muestra
// "MISS" y reproduce uno de los tres sonidos de fallo. El sprite no se oculta:
// sigue cayendo hasta salir de la pantalla.
// ---------------------------------------------------------------------------
void Scenario::registerMiss(int idx) {
	if (idx < 0 || idx >= (int)activeNotes.size())
		return;
	ActiveNote& n = activeNotes[idx];
	if (n.done)
		return;
	n.done = true;
	n.missed = true;
	n.held = false;
	for (int l = 0; l < 4; l++)
		if (holdingLane[l] == idx)
			holdingLane[l] = -1;

	rhythmComboVal = 0;
	rhythmHealth -= 6.0f;
	if (rhythmHealth < 0.0f)
		rhythmHealth = 0.0f;
	showRating(L"MISS");
	AudioManager::get().playSFX(AudioManager::SFX_MISS1 + (idx % 3));
	// El sprite fallado sigue cayendo y sale de la pantalla; no se oculta de
	// golpe justo debajo del receptor.
}

// ---------------------------------------------------------------------------
// updateNotes()
// 1. Hace aparecer las notas cuando estan a "spawnLead" milisegundos de caer.
// 2. Posiciona los sprites segun (tiempoNota - tiempoCancion) * velocidad.
// 3. Si la nota paso la ventana de acierto, llama a registerMiss.
// 4. Recicla los sprites que salen por debajo de la pantalla.
// ---------------------------------------------------------------------------
void Scenario::updateNotes(float dt) {
	const float receptorY = (float)SCR_HEIGHT - 105.0f;

	// Spawn de notas que entran en pantalla.
	double spawnLead = (receptorY + 80.0f) / RHYTHM_SCROLL_SPEED;
	while (nextSpawn < (int)chartNotes.size()) {
		RhythmNote& rn = chartNotes[nextSpawn];
		if (rn.timeMs - songTimeMs > spawnLead)
			break;
		ActiveNote an;
		an.index = nextSpawn;
		an.headSprite = acquireHead(rn.lane);
		an.tailSprite = rn.isHold ? acquireTail(rn.lane) : -1;
		activeNotes.push_back(an);
		nextSpawn++;
	}

	// Actualiza posiciones y detecta fallos. Las notas acertadas ya se
	// retiraron en judgeHit; solo las falladas conservan sprites y siguen
	// cayendo hasta reciclarse por debajo de la pantalla.
	const float offscreenY = (float)SCR_HEIGHT + RHYTHM_NOTE_SIZE * 0.5f + 40.0f;
	for (int i = 0; i < (int)activeNotes.size(); i++) {
		ActiveNote& n = activeNotes[i];
		if (n.index < 0) continue;
		const RhythmNote& rn = chartNotes[n.index];

		// Juicio de la nota (solo una vez).
		if (!n.done && songTimeMs - rn.timeMs > RHYTHM_BAD_WINDOW)
			registerMiss(i);

		// Posicion visual de lo que siga en pantalla (notas falladas).
		if (n.headSprite >= 0) {
			float y = receptorY - (float)(rn.timeMs - songTimeMs) * RHYTHM_SCROLL_SPEED;
			glm::vec3 hp(laneX(rn.lane), y, 0.0f);
			headPool[rn.lane][n.headSprite]->setTranslate(&hp);
			if (y > offscreenY) {
				releaseHead(rn.lane, n.headSprite);
				n.headSprite = -1;
			}
		}
		if (n.tailSprite >= 0) {
			float ty = receptorY - (float)(rn.endMs - songTimeMs) * RHYTHM_SCROLL_SPEED;
			glm::vec3 tp(laneX(rn.lane), ty, 0.0f);
			tailPool[rn.lane][n.tailSprite]->setTranslate(&tp);
			if (ty > offscreenY) {
				releaseTail(rn.lane, n.tailSprite);
				n.tailSprite = -1;
			}
		}
	}
}

// Muestra un texto de juicio (SICK!, GOOD, BAD, MISS) durante 0.6 segundos.
void Scenario::showRating(const wchar_t* text) {
	if (!rhythmRating)
		return;
	rhythmRating->initTexto((WCHAR*)text);
	rhythmRatingTimer = 0.6f;
}

// ---------------------------------------------------------------------------
// finishRhythm()
// Termina la partida (victoria si se acaba la cancion, derrota si la vida
// llega a 0). Detiene la musica y muestra el mensaje durante 2.5 segundos;
// despues updateRhythmHud llama a exitRhythm.
// ---------------------------------------------------------------------------
void Scenario::finishRhythm(bool win) {
	if (rhythmOver)
		return;
	rhythmOver = true;
	rhythmWin = win;
	rhythmOverTimer = 0.0;
	AudioManager::get().stopSong();
	if (rhythmResult) {
		if (win)
			rhythmResult->initTexto((WCHAR*)L"VICTORIA!");
		else
			rhythmResult->initTexto((WCHAR*)L"GAME OVER");
	}
}


// ---------------------------------------------------------------------------
// update()
// Primero ejecuta la logica base de Scene (gravedad, colisiones y camara).
// Despues actualiza el minijuego si esta activo y corrige la altura del
// jugador dentro de la arena.
// ---------------------------------------------------------------------------
int Scenario::update() {
	int result = Scene::update();
	if (rhythmMode)
		updateRhythmHud();

	// El motor resuelve un solo colisionador por fotograma. Si el jugador toca
	// una pared perimetral, el piso deja de evaluarse y podria hundirse. Dentro
	// de la huella de la arena se repone la altura del piso y se anula la
	// velocidad vertical.
	if (arenaActiva) {
		Model* player = getMainModel();
		glm::vec3 pos = *player->getTranslate();
		if (pos.x >= arenaMinX && pos.x <= arenaMaxX &&
			pos.z >= arenaMinZ && pos.z <= arenaMaxZ &&
			pos.y < arenaPisoY) {
			pos.y = arenaPisoY;
			player->setTranslate(&pos);
			glm::vec3 next = *player->getNextTranslate();
			next.y = arenaPisoY;
			player->setNextTranslate(&next);
			player->getVelocity()->y = 0.0f;
			player->cameraDetails->CamaraUpdate(player->getRotY(), player->getTranslate());
		}
	}
	return result;
}

// ---------------------------------------------------------------------------
// Render()
// Orden de dibujo de la escena:
//   1. limpiar el color,
//   2. skydome (dia o noche),
//   3. terreno y agua,
//   4. billboards 2D/3D y textos,
//   5. modelos (los invisibles y el protagonista en 1a persona se omiten),
//   6. HUD del minijuego o aviso de interaccion.
// El skydome se dibuja primero y sin test de profundidad para que siempre
// quede detras de todo.
// ---------------------------------------------------------------------------
Scene* Scenario::Render() {
	clearScreen();

	// Animacion de billboards a ~30 fps. "animacion" acumula el tiempo y al
	// pasar de 10 se avanza un frame y se reinicia el contador.
	if (this->animacion > 10) {
		for (BillboardAnimation* b : billBoardAnim) {
			b->nextAnimation();
		}
		this->animacion = 0;
	}
	else {
		animacion = animacion + (1 * gameTime.deltaTime / 100);
	}

	// SKYDOME: de noche durante el minijuego; de dia/atardecer el resto.
	if (rhythmMode && skyNight)
		skyNight->Draw();
	else
		sky->Draw();

	// TERRENO: malla con mapa de alturas.
	terreno->Draw();

	// AGUA: el terreno que queda por encima la oculta por profundidad, asi
	// que la orilla aparece sola.
	water->Draw();

	// Billboards de la escena (2D y animados).
	for (int i = 0; i < billBoard.size(); i++)
		billBoard[i]->Draw();
	for (int i = 0; i < billBoardAnim.size(); i++)
		billBoardAnim[i]->Draw();
	for (int i = 0; i < billBoard2D.size(); i++) {
		// Durante el minijuego se oculta el billboard decorativo.
		if (rhythmMode)
			continue;
		billBoard2D[i]->Draw();
	}

	// Sprite animado propio (secuencia de billboards).
	if (miSpriteAnimado != NULL) {
		miSpriteAnimado->Draw(gameTime.deltaTime);
	}

	// MODELOS: omite colisionadores invisibles y el cuerpo del protagonista
	// cuando la camara esta en primera persona.
	for (int i = 0; i < ourModel.size(); i++) {
		if (!ourModel[i]->visible)
			continue;
		if (ourModel[i] == camara && camara->cameraDetails->getFirstPerson())
			continue;
		ourModel[i]->Draw();
	}
	for (int i = 0; i < ourText.size(); i++) {
		// En el minijuego se ocultan FPS/coordenadas para dejar limpio el HUD.
		if (rhythmMode)
			continue;
		ourText[i]->Draw();
	}

	// ==================== HUD DEL MINIJUEGO ====================
	if (rhythmMode) {
		setDepthTest(false);
		if (rhythmPlayfield) rhythmPlayfield->Draw();
		// Los receptores se dibujan antes que las notas para que estas caigan
		// por encima y se aprecie mejor el timing.
		for (int i = 0; i < (int)rhythmReceptores.size(); i++)
			rhythmReceptores[i]->Draw();
		for (int i = 0; i < (int)activeNotes.size(); i++) {
			ActiveNote& n = activeNotes[i];
			if (n.index < 0)
				continue;
			const RhythmNote& rn = chartNotes[n.index];
			if (n.tailSprite >= 0)
				tailPool[rn.lane][n.tailSprite]->Draw();
			if (n.headSprite >= 0)
				headPool[rn.lane][n.headSprite]->Draw();
		}
		if (rhythmBarraVida) rhythmBarraVida->Draw();
		if (rhythmIcono) rhythmIcono->Draw();
		if (rhythmScore) rhythmScore->Draw();
		if (rhythmCombo) rhythmCombo->Draw();
		if (rhythmSalir) rhythmSalir->Draw();
		if (rhythmRating) rhythmRating->Draw();
		if (rhythmOver && rhythmResult) rhythmResult->Draw();
		setDepthTest(true);
	}
	else if (jugadorCercaNPC()) {
		// Aviso de interaccion cuando el jugador esta junto a la NPC.
		setDepthTest(false);
		if (promptInteract) promptInteract->Draw();
		setDepthTest(true);
	}
	return this;
}

std::vector<Model*>* Scenario::getLoadedModels() {
	return &ourModel;
}
std::vector<Billboard*>* Scenario::getLoadedBillboards() {
	return &billBoard;
}
std::vector<Billboard2D*>* Scenario::getLoadedBillboards2D() {
	return &billBoard2D;
}
std::vector<Texto*>* Scenario::getLoadedText() {
	return &ourText;
}
std::vector<BillboardAnimation*>* Scenario::getLoadedBillboardsAnimation() {
	return &billBoardAnim;
}

Model* Scenario::getMainModel() {
	return this->camara;
}
void Scenario::setMainModel(Model* mainModel) {
	this->camara = mainModel;
}
float Scenario::getAngulo() {
	return this->angulo;
}
void Scenario::setAngulo(float angulo) {
	this->angulo = angulo;
}
SkyDome* Scenario::getSky() {
	return sky;
}
Terreno* Scenario::getTerreno() {
	return terreno;
}

Scenario::~Scenario() {
	if (this->sky != NULL) {
		delete this->sky;
		this->sky = NULL;
	}
	if (this->skyNight != NULL) {
		delete this->skyNight;
		this->skyNight = NULL;
	}
	if (this->terreno != NULL) {
		delete this->terreno;
		this->terreno = NULL;
	}
	if (this->water != NULL) {
		delete this->water;
		this->water = NULL;
	}
	if (billBoard.size() > 0)
		for (int i = 0; i < billBoard.size(); i++)
			delete billBoard[i];
	this->billBoard.clear();
	if (billBoardAnim.size() > 0)
		for (int i = 0; i < billBoardAnim.size(); i++)
			delete billBoardAnim[i];
	this->billBoardAnim.clear();
	if (billBoard2D.size() > 0)
		for (int i = 0; i < billBoard2D.size(); i++)
			delete billBoard2D[i];
	this->billBoard2D.clear();
	if (ourText.size() > 0)
		for (int i = 0; i < ourText.size(); i++)
			if (!(ourText[i]->name.compare("FPSCounter") == 0 || ourText[i]->name.compare("Coordenadas") == 0))
				delete ourText[i];
	this->ourText.clear();
	if (ourModel.size() > 0)
		for (int i = 0; i < ourModel.size(); i++)
			if (ourModel[i] != camara)
				delete ourModel[i];
	this->ourModel.clear();

	// Liberar el HUD del minijuego.
	for (Billboard2D* b : rhythmReceptores) delete b;
	rhythmReceptores.clear();
	for (int lane = 0; lane < 4; lane++) {
		for (Billboard2D* b : headPool[lane]) delete b;
		for (Billboard2D* b : tailPool[lane]) delete b;
		headPool[lane].clear();
		tailPool[lane].clear();
	}
	if (rhythmBarraVida) { delete rhythmBarraVida; rhythmBarraVida = NULL; }
	if (rhythmIcono) { delete rhythmIcono; rhythmIcono = NULL; }
	if (rhythmPlayfield) { delete rhythmPlayfield; rhythmPlayfield = NULL; }
	if (rhythmScore) { delete rhythmScore; rhythmScore = NULL; }
	if (rhythmCombo) { delete rhythmCombo; rhythmCombo = NULL; }
	if (rhythmSalir) { delete rhythmSalir; rhythmSalir = NULL; }
	if (rhythmTitulo) { delete rhythmTitulo; rhythmTitulo = NULL; }
	if (rhythmRating) { delete rhythmRating; rhythmRating = NULL; }
	if (rhythmResult) { delete rhythmResult; rhythmResult = NULL; }
	if (promptInteract) { delete promptInteract; promptInteract = NULL; }

	// Liberar el sprite animado y el HUD del minijuego.
	if (this->miSpriteAnimado != NULL) {
		delete this->miSpriteAnimado;
		this->miSpriteAnimado = NULL;
	}
}







