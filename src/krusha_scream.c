#include "../include/common.h"
#include "../assets/krusha/scream.h"

/* The supplied stereo recording only. Each original channel has its own
 * native VADPCM voice; no vocal overlays, gain duplicates or extra effects. */
extern void* krushaNativeStartSound(ALBank*, s16, u16, u8, f32, u8, void**);
extern void krushaNativeStopSound(void*);

static ALEnvelope scream_envelope = {0, KRUSHA_SCREAM_MICROSECONDS, 0, 127, 127};
static ALKeyMap scream_key = {0, 0, 0, 0, 60, 0};
static ALWaveTable left_wave = {
    (u8*)KRUSHA_SCREAM_LEFT_ROM, KRUSHA_SCREAM_LEFT_BYTES, AL_ADPCM_WAVE, 1,
    {.adpcmWave = {0, (ALADPCMBook*)&scream_left_book}}
};
static ALWaveTable right_wave = {
    (u8*)KRUSHA_SCREAM_RIGHT_ROM, KRUSHA_SCREAM_RIGHT_BYTES, AL_ADPCM_WAVE, 1,
    {.adpcmWave = {0, (ALADPCMBook*)&scream_right_book}}
};
static ALSound left_sound = {&scream_envelope, &scream_key, &left_wave, 64, 127, 1};
static ALSound right_sound = {&scream_envelope, &scream_key, &right_wave, 64, 127, 1};
static ALInstrument left_instrument = {
    .volume = 127, .pan = 64, .priority = 64, .flags = 1,
    .soundCount = 1, .soundArray = {&left_sound}
};
static ALInstrument right_instrument = {
    .volume = 127, .pan = 64, .priority = 64, .flags = 1,
    .soundCount = 1, .soundArray = {&right_sound}
};
static ALBank left_bank = {
    .instCount = 1, .flags = 1, .sampleRate = 22050,
    .percussion = 0, .instArray = {&left_instrument}
};
static ALBank right_bank = {
    .instCount = 1, .flags = 1, .sampleRate = 22050,
    .percussion = 0, .instArray = {&right_instrument}
};

/* Persistent, independently owned handles, cleared by the native allocator.
 * Explicit initialization avoids COMMON-symbol relocation in armips. */
void* krushaScreamHandle = 0;
void* krushaScreamRightHandle = 0;

void krushaPlayScream(void) {
    osSetThreadPri(0, 0x1A);
    if (krushaScreamHandle) krushaNativeStopSound(krushaScreamHandle);
    if (krushaScreamRightHandle) krushaNativeStopSound(krushaScreamRightHandle);
    // Maximum valid native volume. The encoded stereo waveform is jointly
    // peak-normalized with a small margin, preserving its original balance.
    krushaNativeStartSound(&left_bank, 1, 32767, 0, 1.0f, 0, &krushaScreamHandle);
    krushaNativeStartSound(&right_bank, 1, 32767, 127, 1.0f, 0, &krushaScreamRightHandle);
    osSetThreadPri(0, 0xA);
}

/* Private version of the native metal impact for the prison key contacts.
 * build/prison_tap.py shortens its waveform without retuning the ringing.
 * Shorten the original decay envelope by the same source-duration ratio. */
static ALEnvelope tap_envelope = {0, 173468, 0, 127, 0};
static ALKeyMap tap_key = {.keyBase = 46};
static ALWaveTable tap_wave = {
    (u8*)0x02118000, 240 * 9, AL_ADPCM_WAVE, 1, {.adpcmWave = {0, 0}}
};
static ALSound prison_tap = {&tap_envelope, &tap_key, &tap_wave, 64, 107, 1};
static ALInstrument tap_instrument = {.soundCount = 1, .soundArray = {&prison_tap}};
static ALBank tap_bank = {
    .instCount = 1, .flags = 1, .sampleRate = 22050, .instArray = {&tap_instrument}
};

void krushaPlayPrisonTap(u16 volume) {
    ALBank* bank = *(ALBank**)0x8076D1F8;
    ALSound* original = bank->instArray[0]->soundArray[0x8B - 1];
    u8 room_reverb = *(u8*)0x8077058E;
    u8 mix = room_reverb >= 0x15 ? room_reverb * 100 / 255 : 0;
    osSetThreadPri(0, 0x1A);
    tap_wave.waveInfo.adpcmWave.book = original->wavetable->waveInfo.adpcmWave.book;
    /* Previous tuning 1.08 multiplied by 2^(-4/12). */
    krushaNativeStartSound(&tap_bank, 1, volume, 63, 0.85719654f, mix, 0);
    osSetThreadPri(0, 0xA);
}
