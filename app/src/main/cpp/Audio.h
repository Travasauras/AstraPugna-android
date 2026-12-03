#ifndef ASTRAPUGNA_AUDIO_H
#define ASTRAPUGNA_AUDIO_H

// Sound effects and music, all synthesized at startup or on the fly: the game ships no audio
// files. Output goes through one AAudio stream; the game thread queues sounds and the audio
// thread mixes them with the music.

enum Sfx {
    SFX_RIFLE, SFX_SNIPER, SFX_CANNON, SFX_TURRET, SFX_EXPLODE_S, SFX_EXPLODE_L,
    SFX_CLICK, SFX_ACK, SFX_READY, SFX_BUILT, SFX_ALERT, SFX_PLACE, SFX_VICTORY, SFX_DEFEAT,
    SFX_ALLY_ALERT, SFX_ROCKET, SFX_FLAME, SFX_FLAK, SFX_ORBITAL,
    SFX_COUNT
};

namespace audio {

void init();      // opens the stream and starts playing (music included)
void pause();     // app went to the background
void resume();
void poll();      // call once a frame: reopens the stream if the output device changed

// pan: -1 left .. 1 right. vol: 0 .. 1. pitch: playback rate (1 = as recorded).
void play(Sfx s, float vol = 1.f, float pan = 0.f, float pitch = 1.f);

// 0 = calm, 1 = full battle. Above 0.5 the music plays at double time.
void setIntensity(float x);

// Volume levels 0 (off) .. 3 (high).
void setVolumes(int music, int sfx);

}  // namespace audio

#endif //ASTRAPUGNA_AUDIO_H
