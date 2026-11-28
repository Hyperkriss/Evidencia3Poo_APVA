#ifndef GRAPHICSRR_H
#define GRAPHICSRR_H

#include <vector>
#include "Base/camera.h"
#include "Base/Billboard.h"
#include "Base/BillboardAnimation.h"
#include <iostream>
#include "Base/Scene.h"
#include "Texto.h"
#include "Billboard2D.h"
#include "CollitionBox.h"
#include "SpriteSec.h"

// ===========================================================================
// CLASE Scenario
// Hereda de Scene y representa el nivel jugable. Aqui se cargan y dibujan
// todos los recursos (skydome, terreno, agua, modelos, textos y HUD) y se
// implementa la logica del minijuego de ritmo.
// ===========================================================================
class Scenario : public Scene {
private:
	// --- Elementos fijos de la escena ---
	SkyDome* sky;          // cielo de dia / atardecer
	SkyDome* skyNight;     // cielo nocturno (solo durante el minijuego)
	Terreno* terreno;      // malla del terreno generada desde un mapa de alturas
	std::vector<Billboard*> billBoard;
	std::vector<BillboardAnimation*> billBoardAnim;
	std::vector<Billboard2D*> billBoard2D;
	std::vector<Model*> ourModel;   // todos los modelos y colisionadores
	Model* camara;                  // protagonista (tambien controla la camara)
	Water* water;                   // lago animado
	float angulo;                   // rotacion continua del skydome
	float animacion = 0;            // acumulador para cambiar frames de billboards
	std::vector<Texto*> ourText;

	// --- Datos de la arena de baloncesto ---
	// Se guardan el piso y la huella (min/max en X y Z) para reponer la altura
	// del jugador cuando el motor resuelve la colision contra una pared.
	bool arenaActiva = false;
	float arenaPisoY = 0.0f;
	float arenaMinX = 0.0f, arenaMaxX = 0.0f;
	float arenaMinZ = 0.0f, arenaMaxZ = 0.0f;

	// =======================================================================
	// MINIJUEGO DE RITMO (estilo Friday Night Funkin)
	// Al acercarse a la NPC y pulsar H se entra al modo ritmo: 4 carriles,
	// flechas que caen, puntuacion, combo y barra de vida.
	// =======================================================================
	bool rhythmMode = false;
	bool npcCargado = false;
	Model* npcModel = NULL;
	glm::vec3 npcPos = glm::vec3(0.0f);
	glm::vec3 npcPosOriginal = glm::vec3(0.0f);
	float npcRotYOriginal = 180.0f;
	// Estado del jugador antes de entrar al minijuego, para restaurarlo al salir.
	glm::vec3 jugadorPosGuardada = glm::vec3(0.0f);
	float jugadorRotYGuardada = 0.0f;
	float camaraPitchGuardado = 0.0f;
	bool primeraPersonaGuardada = false;
	// --- HUD del minijuego ---
	std::vector<Billboard2D*> rhythmReceptores;   // flechas grises de abajo
	Billboard2D* rhythmBarraVida = NULL;
	Billboard2D* rhythmIcono = NULL;
	Billboard2D* rhythmPlayfield = NULL;   // columna negra detras de los carriles
	Texto* rhythmScore = NULL;
	Texto* rhythmCombo = NULL;
	Texto* rhythmSalir = NULL;
	Texto* rhythmTitulo = NULL;
	Texto* rhythmRating = NULL;
	Texto* rhythmResult = NULL;   // mensaje de victoria / derrota
	Texto* promptInteract = NULL; // aviso "Presiona H para jugar"

	// --- Chart y estado del minijuego ---
	// RhythmNote describe una nota del archivo .osu tal como se lee.
	struct RhythmNote {
		int lane = 0;          // carril 0..3 (izquierda, abajo, arriba, derecha)
		double timeMs = 0.0;   // instante en que debe golpearse la cabeza
		double endMs = 0.0;    // fin de la nota larga (0 si es nota simple)
		bool isHold = false;   // true si es una nota sostenida
	};
	// ActiveNote es una nota que ya esta en pantalla (usa sprites del pool).
	struct ActiveNote {
		int index = -1;        // posicion en chartNotes
		bool hit = false;      // cabeza ya golpeada
		bool held = false;     // nota larga actualmente sostenida
		bool missed = false;   // nota fallada
		bool done = false;     // ya se juzgo (puntos/combo resueltos)
		int headSprite = -1;   // indice dentro de headPool[lane]
		int tailSprite = -1;   // indice dentro de tailPool[lane]
	};
	std::vector<RhythmNote> chartNotes;   // notas leidas del .osu
	bool chartLoaded = false;
	int nextSpawn = 0;                    // siguiente nota del chart por aparecer
	double songTimeMs = 0.0;              // posicion actual de la cancion
	double chartEndMs = 0.0;              // duracion total del chart
	std::vector<ActiveNote> activeNotes;  // notas visibles en este momento
	// Pool de sprites por carril: evita crear/destruir billboards cada nota.
	std::vector<Billboard2D*> headPool[4];
	std::vector<Billboard2D*> tailPool[4];
	std::vector<int> headFree[4];         // indices libres del pool de cabezas
	std::vector<int> tailFree[4];         // indices libres del pool de colas
	int holdingLane[4] = { -1, -1, -1, -1 };
	float receptorFlash[4] = { 0.0f, 0.0f, 0.0f, 0.0f };  // "pop" al acertar
	bool receptorPressed[4] = { false, false, false, false }; // flecha pisada
	float rhythmHealth = 50.0f;
	int rhythmScoreVal = 0;
	int rhythmComboVal = 0;
	float rhythmRatingTimer = 0.0f;
	wchar_t rhythmRatingText[64] = { 0 };
	int lastScoreDrawn = -1;
	int lastComboDrawn = -1;
	bool rhythmOver = false;
	bool rhythmWin = false;
	double rhythmOverTimer = 0.0;

	// Funciones internas del minijuego (se explican en Scenario.cpp).
	void initRhythmHud();
	void loadChart();
	void resetRhythm();
	void enterRhythm();
	void exitRhythm();
	void updateRhythmHud();
	void handleRhythmInput();
	void updateNotes(float dt);
	void judgeHit(int lane);
	void judgeHoldRelease(int lane);
	void registerMiss(int idx);
	void showRating(const wchar_t* text);
	void finishRhythm(bool win);
	int acquireHead(int lane);
	int acquireTail(int lane);
	void releaseHead(int lane, int idx);
	void releaseTail(int lane, int idx);
	float laneX(int lane);
	bool jugadorCercaNPC();

	// Sprite animado propio (secuencia de billboards 2D).
	spritesec* miSpriteAnimado = NULL;

public:
	Scenario(Model* camIni);
	void InitGraph(Model* main);
	int update() override;
	void interact() override;
	bool isRhythmActive() override { return rhythmMode; }

	// Dibuja la escena completa y devuelve la escena activa.
	Scene* Render();

	std::vector<Model*>* getLoadedModels();
	std::vector<Billboard*>* getLoadedBillboards();
	std::vector<BillboardAnimation*>* getLoadedBillboardsAnimation();
	std::vector<Billboard2D*>* getLoadedBillboards2D();
	std::vector<Texto*>* getLoadedText();
	Model* getMainModel();
	void setMainModel(Model* mainModel);
	float getAngulo();
	void setAngulo(float angulo);
	SkyDome* getSky();
	Terreno* getTerreno();
	~Scenario();
};

#endif