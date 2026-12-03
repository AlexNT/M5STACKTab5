// Звукові сповіщення через динамік Tab5 (ES8388 + підсилювач NS4150B; M5Unified сам вмикає
// кодек і підсилювач через експандер 0x43, P1, у колбеку динаміка для Tab5).
// Звук неблокуючий: Start ставить послідовність тонів, Tick (з головного циклу) грає її крок за кроком.
#pragma once
#include <Arduino.h>

enum AlarmSoundKind { SND_SIREN, SND_ALL_CLEAR, SND_TEST };

void AlarmSoundInit();
void AlarmSoundStart(AlarmSoundKind kind);
void AlarmSoundStop();
void AlarmSoundTick();
bool AlarmSoundPlaying();
