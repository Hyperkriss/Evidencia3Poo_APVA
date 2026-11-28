#include "AudioManager.h"

#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

AudioManager& AudioManager::get() {
	static AudioManager instance;
	return instance;
}

AudioManager::AudioManager() {
	for (int i = 0; i < SFX_COUNT; i++)
		sfx[i] = nullptr;
}

AudioManager::~AudioManager() {
	shutdown();
}

bool AudioManager::init() {
	if (initialized)
		return true;
	ma_engine* e = new ma_engine();
	if (ma_engine_init(NULL, e) != MA_SUCCESS) {
		delete e;
		return false;
	}
	engine = e;
	initialized = true;
	return true;
}

void AudioManager::shutdown() {
	if (!initialized)
		return;
	ma_engine* e = (ma_engine*)engine;
	if (song) {
		ma_sound_uninit((ma_sound*)song);
		delete (ma_sound*)song;
		song = nullptr;
	}
	for (int i = 0; i < SFX_COUNT; i++) {
		if (sfx[i]) {
			ma_sound_uninit((ma_sound*)sfx[i]);
			delete (ma_sound*)sfx[i];
			sfx[i] = nullptr;
		}
	}
	ma_engine_uninit(e);
	delete e;
	engine = nullptr;
	initialized = false;
	songLoaded = false;
}

bool AudioManager::loadSong(const char* path) {
	if (!initialized)
		return false;
	if (songLoaded)
		return true;
	ma_engine* e = (ma_engine*)engine;
	ma_sound* s = new ma_sound();
	if (ma_sound_init_from_file(e, path, 0, NULL, NULL, s) != MA_SUCCESS) {
		delete s;
		return false;
	}
	song = s;
	songLoaded = true;
	return true;
}

bool AudioManager::loadSFX(int id, const char* path) {
	if (!initialized || id < 0 || id >= SFX_COUNT)
		return false;
	if (sfx[id])
		return true; // ya estaba cargado
	ma_engine* e = (ma_engine*)engine;
	ma_sound* s = new ma_sound();
	if (ma_sound_init_from_file(e, path, 0, NULL, NULL, s) != MA_SUCCESS) {
		delete s;
		return false;
	}
	sfx[id] = s;
	return true;
}

void AudioManager::playSong() {
	if (!initialized || !song)
		return;
	ma_sound* s = (ma_sound*)song;
	ma_sound_stop(s);
	ma_sound_seek_to_pcm_frame(s, 0);
	ma_sound_start(s);
}

void AudioManager::stopSong() {
	if (!initialized || !song)
		return;
	ma_sound_stop((ma_sound*)song);
}

double AudioManager::songPositionMs() {
	if (!initialized || !song)
		return 0.0;
	float sec = 0.0f;
	if (ma_sound_get_cursor_in_seconds((ma_sound*)song, &sec) != MA_SUCCESS)
		return 0.0;
	return (double)sec * 1000.0;
}

bool AudioManager::songAtEnd() {
	if (!initialized || !song)
		return true;
	return ma_sound_at_end((ma_sound*)song) == MA_TRUE;
}

void AudioManager::playSFX(int id) {
	if (!initialized || id < 0 || id >= SFX_COUNT || !sfx[id])
		return;
	ma_sound* s = (ma_sound*)sfx[id];
	ma_sound_stop(s);
	ma_sound_seek_to_pcm_frame(s, 0);
	ma_sound_start(s);
}
