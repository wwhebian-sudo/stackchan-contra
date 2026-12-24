#pragma once

#include <Arduino.h>

enum SfxId : uint8_t {
  SFX_NONE = 0,
  SFX_MENU,
  SFX_FIRE_N,
  SFX_FIRE_M,
  SFX_FIRE_S,
  SFX_FIRE_L,
  SFX_FIRE_F,
  SFX_JUMP,
  SFX_SPLASH,
  SFX_HIT,
  SFX_EXPLODE,
  SFX_BRIDGE_BOOM,
  SFX_BOSS_BOOM,
  SFX_POWERUP,
  SFX_DEATH,
  SFX_CODE,
};

enum BgmTrack : uint8_t {
  BGM_STOP = 0,
  BGM_TITLE,
  BGM_STAGE1,
  BGM_STAGE2,
  BGM_STAGE3,
  BGM_STAGE4,
  BGM_STAGE5,
  BGM_STAGE6,
  BGM_STAGE7,
  BGM_STAGE8,
  BGM_BOSS,
  BGM_CLEAR,
  BGM_ENDING,
  BGM_GAMEOVER,
};

class SoundFX {
public:
  void begin();
  void setEnabled(bool sfxOn, bool bgmOn);
  void playSfx(SfxId id);
  void playBgm(BgmTrack track, bool loop = true);
  void stopAll();
  void tick();  // 每帧 (60Hz) 调用一次，非阻塞推进音序

private:
  void startTone(uint16_t freq, uint16_t ms);

  bool _sfxOn = true;
  bool _bgmOn = true;

  // 当前播放的 SFX 序列帧
  SfxId _curSfx = SFX_NONE;
  uint8_t _sfxStep = 0;
  uint16_t _sfxTicksLeft = 0;
  uint8_t _sfxPrio = 0;

  // BGM 音序器
  BgmTrack _curBgm = BGM_STOP;
  bool _bgmLoop = true;
  uint16_t _bgmIdx = 0;
  uint16_t _bgmTicksLeft = 0;
};
