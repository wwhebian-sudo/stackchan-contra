#include "sound_fx.h"
#include <M5Unified.h>

namespace {
struct ToneStep {
  uint16_t freq;
  uint8_t ticks;  // 1 tick ≈ 16.6ms (60Hz)
};

// 经典魂斗罗第一关丛林风格高频驱动旋律 (16分音符步进)
constexpr ToneStep BGM_STAGE1_NOTES[] = {
  // 前奏鼓点与吉他扫弦感低音脉冲
  {165, 4}, {0, 2}, {165, 3}, {196, 3}, {220, 4}, {0, 2}, {247, 6},
  {165, 4}, {0, 2}, {165, 3}, {220, 3}, {247, 4}, {0, 2}, {294, 6},
  // A 段主旋律: 激昂推进
  {330, 5}, {392, 5}, {440, 5}, {494, 9},
  {440, 4}, {392, 4}, {330, 6}, {294, 4}, {330, 8},
  {0, 2},
  {330, 5}, {392, 5}, {440, 5}, {523, 9},
  {494, 4}, {440, 4}, {392, 6}, {440, 4}, {494, 10},
  {0, 2},
  // B 段主旋律: 丛林突击
  {587, 5}, {523, 4}, {494, 5}, {440, 4}, {392, 6}, {330, 6},
  {392, 5}, {440, 5}, {494, 5}, {587, 9},
  {659, 6}, {587, 4}, {523, 5}, {494, 5}, {440, 6}, {392, 6},
  {440, 4}, {494, 4}, {330, 12}, {0, 4},
  // C 段过门低音推进
  {220, 4}, {262, 4}, {330, 4}, {440, 6}, {392, 4}, {330, 6},
  {247, 4}, {294, 4}, {392, 4}, {494, 6}, {440, 4}, {392, 6},
};

// 第二关纵深基地 (Base 1) 紧张电子脉冲旋律
constexpr ToneStep BGM_STAGE2_NOTES[] = {
  {220, 4}, {0, 2}, {220, 3}, {262, 3}, {294, 4}, {330, 6},
  {220, 4}, {0, 2}, {247, 3}, {294, 3}, {330, 4}, {392, 6},
  {440, 4}, {415, 4}, {392, 4}, {349, 4}, {330, 6}, {294, 6},
  {330, 4}, {349, 4}, {392, 4}, {440, 6}, {523, 8}, {0, 2},
  {494, 4}, {440, 4}, {392, 4}, {330, 4}, {294, 6}, {262, 6},
  {247, 4}, {262, 4}, {294, 4}, {330, 6}, {220, 10}, {0, 4},
};

// 第三关瀑布 (Waterfall) 奔涌跳跃旋律
constexpr ToneStep BGM_STAGE3_NOTES[] = {
  {294, 4}, {349, 4}, {440, 4}, {523, 6}, {440, 4}, {349, 4},
  {330, 4}, {392, 4}, {494, 4}, {587, 6}, {494, 4}, {392, 4},
  {440, 4}, {523, 4}, {587, 4}, {659, 8}, {587, 4}, {523, 4},
  {494, 4}, {440, 4}, {392, 4}, {349, 4}, {330, 8}, {0, 4},
};

// 第四关纵深基地2 (Base 2) 紧张变调旋律
constexpr ToneStep BGM_STAGE4_NOTES[] = {
  {247, 4}, {0, 2}, {247, 3}, {294, 3}, {330, 4}, {370, 6},
  {247, 4}, {0, 2}, {277, 3}, {330, 3}, {370, 4}, {440, 6},
  {494, 4}, {466, 4}, {440, 4}, {392, 4}, {370, 6}, {330, 6},
  {370, 4}, {440, 4}, {494, 4}, {587, 6}, {494, 8}, {0, 4},
};

// 第五关雪原 (Snow Field) 冷冽推进旋律
constexpr ToneStep BGM_STAGE5_NOTES[] = {
  {392, 5}, {392, 3}, {440, 4}, {494, 6}, {440, 4}, {392, 4},
  {349, 5}, {349, 3}, {392, 4}, {440, 6}, {392, 4}, {349, 4},
  {330, 4}, {392, 4}, {523, 6}, {494, 4}, {440, 4}, {392, 6},
  {294, 4}, {330, 4}, {392, 8}, {0, 4},
};

// 第六关能源区 (Energy Zone) 工业重低音脉冲
constexpr ToneStep BGM_STAGE6_NOTES[] = {
  {196, 3}, {196, 3}, {233, 3}, {262, 3}, {294, 4}, {262, 4},
  {196, 3}, {196, 3}, {262, 3}, {294, 3}, {349, 4}, {294, 4},
  {392, 4}, {349, 4}, {311, 4}, {294, 4}, {262, 6}, {233, 6},
  {262, 4}, {294, 4}, {196, 8}, {0, 4},
};

// 第七关飞机库 (Hangar) 急促突袭旋律
constexpr ToneStep BGM_STAGE7_NOTES[] = {
  {330, 3}, {330, 3}, {392, 4}, {440, 4}, {523, 6}, {494, 4},
  {440, 4}, {392, 4}, {330, 4}, {294, 4}, {330, 6}, {0, 2},
  {392, 4}, {440, 4}, {494, 4}, {587, 6}, {659, 6}, {587, 4},
  {523, 4}, {494, 4}, {440, 8}, {0, 4},
};

// 第八关异形巢穴 (Alien Lair) 诡异压迫最终决战曲
constexpr ToneStep BGM_STAGE8_NOTES[] = {
  {185, 4}, {196, 4}, {208, 4}, {220, 4}, {247, 6}, {220, 4},
  {185, 4}, {175, 4}, {165, 6}, {220, 4}, {262, 4}, {311, 6},
  {330, 4}, {311, 4}, {294, 4}, {262, 4}, {247, 6}, {208, 6},
  {196, 4}, {185, 4}, {165, 10}, {0, 4},
};

// 通关结局凯旋曲
constexpr ToneStep BGM_ENDING_NOTES[] = {
  {523, 6}, {587, 6}, {659, 6}, {784, 10}, {659, 6}, {784, 10},
  {880, 6}, {784, 6}, {659, 6}, {587, 6}, {523, 12}, {0, 4},
  {659, 6}, {784, 6}, {880, 6}, {1046, 14}, {880, 6}, {1046, 18}, {0, 8},
};

constexpr ToneStep BGM_BOSS_NOTES[] = {
  {147, 3}, {185, 3}, {220, 3}, {294, 3},
  {147, 3}, {196, 3}, {247, 3}, {294, 3},
  {165, 3}, {208, 3}, {247, 3}, {330, 3},
  {147, 3}, {185, 3}, {220, 3}, {277, 3},
  {330, 4}, {311, 4}, {294, 4}, {277, 4},
  {247, 4}, {220, 4}, {196, 4}, {185, 4},
};

constexpr ToneStep BGM_TITLE_NOTES[] = {
  {330, 6}, {392, 6}, {494, 10}, {0, 2},
  {440, 5}, {494, 5}, {523, 10}, {0, 2},
  {587, 6}, {659, 6}, {784, 14}, {0, 6},
};

constexpr ToneStep BGM_CLEAR_NOTES[] = {
  {392, 5}, {523, 5}, {659, 5}, {784, 10}, {0, 2},
  {659, 5}, {784, 5}, {1046, 18}, {0, 10},
};

constexpr ToneStep BGM_GAMEOVER_NOTES[] = {
  {392, 8}, {370, 8}, {349, 8}, {330, 14}, {0, 2},
  {294, 8}, {262, 18}, {0, 12},
};

constexpr ToneStep SFX_SEQ_MENU[] = {{880, 2}, {0, 0}};
constexpr ToneStep SFX_SEQ_FIRE_N[] = {{920, 1}, {520, 2}, {0, 0}};
constexpr ToneStep SFX_SEQ_FIRE_M[] = {{780, 1}, {440, 1}, {260, 1}, {0, 0}};
constexpr ToneStep SFX_SEQ_FIRE_S[] = {{620, 1}, {340, 2}, {190, 2}, {0, 0}};
constexpr ToneStep SFX_SEQ_FIRE_L[] = {{1500, 1}, {900, 1}, {1800, 2}, {0, 0}};
constexpr ToneStep SFX_SEQ_FIRE_F[] = {{420, 1}, {660, 2}, {320, 1}, {0, 0}};
constexpr ToneStep SFX_SEQ_JUMP[] = {{280, 1}, {420, 1}, {590, 2}, {0, 0}};
constexpr ToneStep SFX_SEQ_SPLASH[] = {{240, 1}, {180, 2}, {320, 1}, {0, 0}};
constexpr ToneStep SFX_SEQ_HIT[] = {{1250, 1}, {980, 1}, {0, 0}};
constexpr ToneStep SFX_SEQ_EXPLODE[] = {{220, 2}, {110, 2}, {165, 2}, {85, 3}, {0, 0}};
constexpr ToneStep SFX_SEQ_BRIDGE[] = {{190, 2}, {120, 2}, {90, 2}, {0, 0}};
constexpr ToneStep SFX_SEQ_BOSS[] = {
  {240, 3}, {110, 3}, {200, 3}, {95, 3}, {175, 3}, {80, 4},
  {220, 3}, {90, 4}, {140, 4}, {70, 6}, {0, 0}
};
constexpr ToneStep SFX_SEQ_POWERUP[] = {{523, 2}, {659, 2}, {784, 2}, {1046, 4}, {0, 0}};
constexpr ToneStep SFX_SEQ_DEATH[] = {
  {520, 3}, {440, 3}, {370, 3}, {300, 4}, {230, 5}, {160, 7}, {0, 0}
};
constexpr ToneStep SFX_SEQ_CODE[] = {{659, 2}, {784, 2}, {988, 2}, {1318, 5}, {0, 0}};

const ToneStep* getSfxSeq(SfxId id, uint8_t& prio) {
  switch (id) {
    case SFX_MENU:        prio = 2; return SFX_SEQ_MENU;
    case SFX_FIRE_N:      prio = 1; return SFX_SEQ_FIRE_N;
    case SFX_FIRE_M:      prio = 1; return SFX_SEQ_FIRE_M;
    case SFX_FIRE_S:      prio = 2; return SFX_SEQ_FIRE_S;
    case SFX_FIRE_L:      prio = 2; return SFX_SEQ_FIRE_L;
    case SFX_FIRE_F:      prio = 2; return SFX_SEQ_FIRE_F;
    case SFX_JUMP:        prio = 2; return SFX_SEQ_JUMP;
    case SFX_SPLASH:      prio = 2; return SFX_SEQ_SPLASH;
    case SFX_HIT:         prio = 2; return SFX_SEQ_HIT;
    case SFX_EXPLODE:     prio = 4; return SFX_SEQ_EXPLODE;
    case SFX_BRIDGE_BOOM: prio = 3; return SFX_SEQ_BRIDGE;
    case SFX_BOSS_BOOM:   prio = 6; return SFX_SEQ_BOSS;
    case SFX_POWERUP:     prio = 5; return SFX_SEQ_POWERUP;
    case SFX_DEATH:       prio = 6; return SFX_SEQ_DEATH;
    case SFX_CODE:        prio = 6; return SFX_SEQ_CODE;
    default:              prio = 0; return nullptr;
  }
}

const ToneStep* getBgmTable(BgmTrack track, uint16_t& len) {
  switch (track) {
    case BGM_TITLE:
      len = sizeof(BGM_TITLE_NOTES) / sizeof(ToneStep);
      return BGM_TITLE_NOTES;
    case BGM_STAGE1:
      len = sizeof(BGM_STAGE1_NOTES) / sizeof(ToneStep);
      return BGM_STAGE1_NOTES;
    case BGM_STAGE2:
      len = sizeof(BGM_STAGE2_NOTES) / sizeof(ToneStep);
      return BGM_STAGE2_NOTES;
    case BGM_STAGE3:
      len = sizeof(BGM_STAGE3_NOTES) / sizeof(ToneStep);
      return BGM_STAGE3_NOTES;
    case BGM_STAGE4:
      len = sizeof(BGM_STAGE4_NOTES) / sizeof(ToneStep);
      return BGM_STAGE4_NOTES;
    case BGM_STAGE5:
      len = sizeof(BGM_STAGE5_NOTES) / sizeof(ToneStep);
      return BGM_STAGE5_NOTES;
    case BGM_STAGE6:
      len = sizeof(BGM_STAGE6_NOTES) / sizeof(ToneStep);
      return BGM_STAGE6_NOTES;
    case BGM_STAGE7:
      len = sizeof(BGM_STAGE7_NOTES) / sizeof(ToneStep);
      return BGM_STAGE7_NOTES;
    case BGM_STAGE8:
      len = sizeof(BGM_STAGE8_NOTES) / sizeof(ToneStep);
      return BGM_STAGE8_NOTES;
    case BGM_ENDING:
      len = sizeof(BGM_ENDING_NOTES) / sizeof(ToneStep);
      return BGM_ENDING_NOTES;
    case BGM_BOSS:
      len = sizeof(BGM_BOSS_NOTES) / sizeof(ToneStep);
      return BGM_BOSS_NOTES;
    case BGM_CLEAR:
      len = sizeof(BGM_CLEAR_NOTES) / sizeof(ToneStep);
      return BGM_CLEAR_NOTES;
    case BGM_GAMEOVER:
      len = sizeof(BGM_GAMEOVER_NOTES) / sizeof(ToneStep);
      return BGM_GAMEOVER_NOTES;
    default:
      len = 0;
      return nullptr;
  }
}
}  // namespace

void SoundFX::begin() {
  M5.Speaker.setVolume(110);
}

void SoundFX::setEnabled(bool sfxOn, bool bgmOn) {
  _sfxOn = sfxOn;
  _bgmOn = bgmOn;
  if (!_sfxOn && !_bgmOn) {
    stopAll();
  }
}

void SoundFX::stopAll() {
  _curSfx = SFX_NONE;
  _sfxTicksLeft = 0;
  _sfxPrio = 0;
  _curBgm = BGM_STOP;
  _bgmTicksLeft = 0;
  M5.Speaker.stop();
}

void SoundFX::startTone(uint16_t freq, uint16_t ms) {
  if (freq == 0) {
    M5.Speaker.stop();
  } else {
    M5.Speaker.tone(freq, ms);
  }
}

void SoundFX::playSfx(SfxId id) {
  if (!_sfxOn || id == SFX_NONE) return;
  uint8_t newPrio = 0;
  const ToneStep* seq = getSfxSeq(id, newPrio);
  if (!seq) return;
  if (_curSfx != SFX_NONE && newPrio < _sfxPrio) return;

  _curSfx = id;
  _sfxStep = 0;
  _sfxPrio = newPrio;
  _sfxTicksLeft = seq[0].ticks;
  startTone(seq[0].freq, seq[0].ticks * 17 + 6);
}

void SoundFX::playBgm(BgmTrack track, bool loop) {
  if (_curBgm == track && track != BGM_STOP) return;
  _curBgm = track;
  _bgmLoop = loop;
  _bgmIdx = 0;
  _bgmTicksLeft = 0;
  if (track == BGM_STOP) {
    if (_curSfx == SFX_NONE) M5.Speaker.stop();
  }
}

void SoundFX::tick() {
  // 1. 优先处理高优先级 SFX
  if (_curSfx != SFX_NONE) {
    if (_sfxTicksLeft > 0) --_sfxTicksLeft;
    if (_sfxTicksLeft == 0) {
      uint8_t dummyPrio = 0;
      const ToneStep* seq = getSfxSeq(_curSfx, dummyPrio);
      ++_sfxStep;
      if (seq && seq[_sfxStep].ticks > 0) {
        _sfxTicksLeft = seq[_sfxStep].ticks;
        startTone(seq[_sfxStep].freq, seq[_sfxStep].ticks * 17 + 6);
      } else {
        _curSfx = SFX_NONE;
        _sfxPrio = 0;
        if (!_bgmOn || _curBgm == BGM_STOP) {
          M5.Speaker.stop();
        }
      }
    }
  }

  // 2. 推进 BGM 音序（即便被 SFX 暂时覆盖，也保持拍子推进，不丢节奏）
  if (_curBgm != BGM_STOP) {
    uint16_t len = 0;
    const ToneStep* table = getBgmTable(_curBgm, len);
    if (!table || len == 0) return;

    if (_bgmTicksLeft > 0) --_bgmTicksLeft;
    if (_bgmTicksLeft == 0) {
      if (_bgmIdx >= len) {
        if (_bgmLoop) {
          _bgmIdx = 0;
        } else {
          _curBgm = BGM_STOP;
          return;
        }
      }
      const ToneStep& note = table[_bgmIdx++];
      _bgmTicksLeft = note.ticks;
      if (_bgmOn && _curSfx == SFX_NONE) {
        startTone(note.freq, note.ticks * 16);
      }
    }
  }
}
