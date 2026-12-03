// Звукові сповіщення. Опис у include/alarm_sound.h.
//
// Сирена: запис користувача (tools/air_raid_siren_03_001.mp3), перші 15 с, вбудований як PCM
// 16 кГц моно в include/siren_pcm.h (tools/gen_siren.py). Грає M5.Speaker.playRaw прямо з flash,
// без копіювання в RAM; кінець відтворення визначається через M5.Speaker.isPlaying().
// Відбій: два коротких сигнали 1000 Гц і один довший 1300 Гц.

#include "alarm_sound.h"

#include <M5Unified.h>

#include "owm_credentials.h"
#include "siren_pcm.h"

static AlarmSoundKind kind;
static bool playing = false;
static uint32_t startMs = 0, lastStepMs = 0;
static bool speakerReady = false;

// Динамік вмикається лише перед першим звуком, а не при старті: M5.Speaker.begin() на Tab5
// запускає I2S і пише в ES8388 та експандер 0x43 по спільній I2C-шині дисплея й тача.
// Так збій у звуковому тракті не може зупинити запуск і показ екрана.
void AlarmSoundInit() {}

static bool EnsureSpeaker() {
  if (speakerReady) return true;
  Serial.println("Звук: M5.Speaker.begin()");
  speakerReady = M5.Speaker.begin();
  if (speakerReady) M5.Speaker.setVolume(AlarmVolume);
  else Serial.println("Звук: динамік не запустився");
  return speakerReady;
}

void AlarmSoundStart(AlarmSoundKind k) {
  if (!EnsureSpeaker()) return;
  kind = k;
  playing = true;
  startMs = millis();
  lastStepMs = 0;
  Serial.printf("Звук: старт %d\n", (int)k);
  if (k == SND_SIREN) {
    // Канал 0, перервати поточний звук; дані лишаються у flash (масив inline const)
    M5.Speaker.playRaw(SIREN_PCM, SIREN_SAMPLES, SIREN_RATE, false, 1, 0, true);
  }
}

void AlarmSoundStop() {
  playing = false;
  if (speakerReady) M5.Speaker.stop();
}

bool AlarmSoundPlaying() { return playing; }

void AlarmSoundTick() {
  if (!playing) return;
  uint32_t t = millis() - startMs;
  if (kind == SND_SIREN) {
    // Запас 200 мс: одразу після playRaw isPlaying ще може бути false, поки задача динаміка не стартувала
    if (t > 200 && !M5.Speaker.isPlaying()) playing = false;
  } else {
    // Відбій і тест: фіксована послідовність (час старту мс, частота Гц, тривалість мс)
    static const uint16_t clearSeq[][3] = {{0, 1000, 150}, {250, 1000, 150}, {500, 1300, 400}};
    static const uint16_t testSeq[][3]  = {{0, 880, 200}, {300, 1320, 200}};
    const uint16_t (*seq)[3] = kind == SND_TEST ? testSeq : clearSeq;
    int n = kind == SND_TEST ? 2 : 3;
    static int nextStep = 0;
    if (lastStepMs == 0) nextStep = 0;
    if (nextStep < n && t >= seq[nextStep][0]) {
      M5.Speaker.tone(seq[nextStep][1], seq[nextStep][2]);
      nextStep++;
      lastStepMs = millis();
    }
    if (nextStep >= n && t > (uint32_t)seq[n - 1][0] + seq[n - 1][2]) playing = false;
  }
}
