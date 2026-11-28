#pragma once
#ifndef AUDIO_MANAGER_H
#define AUDIO_MANAGER_H

// ===========================================================================
// CLASE AudioManager (singleton)
// Reproductor de audio basado en miniaudio (WASAPI en Windows, ALSA/PulseAudio
// en Linux). La implementacion esta en AudioManager.cpp, que define
// MINIAUDIO_IMPLEMENTATION.
// Se usa en el minijuego para la cancion y los efectos de acierto/fallo.
// ===========================================================================

class AudioManager {
public:
	enum SFX {
		SFX_MISS1 = 0,
		SFX_MISS2 = 1,
		SFX_MISS3 = 2,
		SFX_HIT = 3,
		SFX_COMBO = 4,
		SFX_COUNT = 5
	};

	static AudioManager& get();

	bool init();               // inicializa engine + dispositivo (idempotente)
	void shutdown();

	bool loadSong(const char* path);
	bool loadSFX(int id, const char* path);

	void playSong();           // reproduce la cancion desde el inicio
	void stopSong();
	double songPositionMs();   // posicion actual de reproduccion en ms
	bool songAtEnd();

	void playSFX(int id);      // sonido de un disparo (rebobina y reproduce)

	bool isReady() const { return initialized; }
	bool hasSong() const { return song != nullptr; }

private:
	AudioManager();
	~AudioManager();
	AudioManager(const AudioManager&) = delete;
	AudioManager& operator=(const AudioManager&) = delete;

	void* engine = nullptr;    // ma_engine*
	void* song = nullptr;      // ma_sound*
	void* sfx[SFX_COUNT];      // ma_sound*
	bool initialized = false;
	bool songLoaded = false;
};

#endif
