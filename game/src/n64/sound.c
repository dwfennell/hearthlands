#include "sound.h"

#include <libdragon.h>

#define RATE 22050
#define MUSIC_CHANNEL 0
#define EFFECT_CHANNELS 3           // after the music
#define MUSIC_VOLUME 0.45f
#define EFFECT_VOLUME 0.7f

static wav64_t *effects[SOUNDS], *music;

void sound_init(void)
{
    static const char *NAMES[] = {"step", "select", "back", "build", "fight", "shot", "found", "learn", "horn", "lost", "turn"};
    audio_init(RATE, AUDIO_DEFAULT_LATENCY);
    mixer_init(1 + EFFECT_CHANNELS);
    for (int i = 0; i < SOUNDS; i++) {
        char path[32];
        snprintf(path, sizeof path, "rom:/%s.wav64", NAMES[i]);
        effects[i] = wav64_load(path, NULL);
    }
    wav64_init_compression(2);                      // what the music is packed with
    music = wav64_load("rom:/music.wav64", NULL);
    wav64_set_loop(music, true);
    wav64_play(music, MUSIC_CHANNEL);
    mixer_ch_set_vol(MUSIC_CHANNEL, MUSIC_VOLUME, MUSIC_VOLUME);
}

void sound_play(Sound s)
{
    static int turn;
    int channel = 1 + turn++ % EFFECT_CHANNELS;
    wav64_play(effects[s], channel);
    mixer_ch_set_vol(channel, EFFECT_VOLUME, EFFECT_VOLUME);
}

void sound_poll(void) { mixer_try_play(); }
