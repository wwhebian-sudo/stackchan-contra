#include "game.h"
#include "sprites.h"
#include <cmath>
#include <cstring>

namespace {
constexpr float GRAVITY = 0.24f;
constexpr float JUMP_VEL = -4.25f;
constexpr float RUN_SPEED = 1.65f;
constexpr float WATER_SPEED = 1.15f;
constexpr float MAX_FALL_SPEED = 4.5f;

const char* weaponName(WeaponType w) {
  switch (w) {
    case WPN_N: return "N";
    case WPN_M: return "M";
    case WPN_S: return "S";
    case WPN_L: return "L";
    case WPN_F: return "F";
    default:    return "N";
  }
}

const char* stageTitleName(uint8_t st) {
  switch (st) {
    case 1: return "JUNGLE";
    case 2: return "BASE 1";
    case 3: return "WATERFALL";
    case 4: return "BASE 2";
    case 5: return "SNOW FIELD";
    case 6: return "ENERGY ZONE";
    case 7: return "HANGAR";
    case 8: return "ALIEN LAIR";
    default: return "JUNGLE";
  }
}

BgmTrack stageBgm(uint8_t st) {
  switch (st) {
    case 1: return BGM_STAGE1;
    case 2: return BGM_STAGE2;
    case 3: return BGM_STAGE3;
    case 4: return BGM_STAGE4;
    case 5: return BGM_STAGE5;
    case 6: return BGM_STAGE6;
    case 7: return BGM_STAGE7;
    case 8: return BGM_STAGE8;
    default: return BGM_STAGE1;
  }
}

char powerupLetter(PowerupKind k) {
  switch (k) {
    case PWR_M: return 'M';
    case PWR_S: return 'S';
    case PWR_L: return 'L';
    case PWR_F: return 'F';
    case PWR_R: return 'R';
    case PWR_B: return 'B';
    default:    return 'M';
  }
}

uint16_t powerupColor(PowerupKind k) {
  switch (k) {
    case PWR_M: return Pal::ORANGE;
    case PWR_S: return Pal::ENEMY_RED;
    case PWR_L: return Pal::CYAN;
    case PWR_F: return Pal::YELLOW;
    case PWR_R: return Pal::GRASS_HI;
    case PWR_B: return Pal::MAGENTA;
    default:    return Pal::WHITE;
  }
}
}  // namespace

ContraGame::ContraGame(JoyCInput& input, SoundFX& sound)
    : _input(input),
      _sound(sound),
      _stage2(input, sound, _shared),
      _stage3(input, sound, _shared),
      _sideCampaign(input, sound, _shared) {}

void ContraGame::begin() {
  _state = STATE_TITLE;
  _titleCursor = 0;
  _konamiStep = 0;
  _sound.setEnabled(_input.settings().sfxEnabled, _input.settings().bgmEnabled);
  _sound.playBgm(BGM_TITLE, true);
}

void ContraGame::syncSharedFromGame(bool preserveLoadout) {
  _shared.lives = _lives;
  _shared.score = _score;
  _shared.nextExtraLifeScore = _nextExtraLifeScore;
  _shared.kills = _kills;
  _shared.hardMode = _hardMode;
  if (preserveLoadout) {
    _shared.weapon = _p.weapon;
    _shared.rapid = _p.rapid;
  } else {
    _shared.weapon = WPN_N;
    _shared.rapid = false;
  }
}

void ContraGame::syncGameFromShared() {
  _lives = _shared.lives;
  _score = _shared.score;
  _nextExtraLifeScore = _shared.nextExtraLifeScore;
  _kills = _shared.kills;
  _p.weapon = _shared.weapon;
  _p.rapid = _shared.rapid;
}

void ContraGame::startStage(uint8_t stageNum, bool preserveLoadout) {
  if (stageNum < 1 || stageNum > 8) stageNum = 1;
  if (stageNum == 1) {
    resetRun(_hardMode);
    return;
  }
  _currentStage = stageNum;
  if (!preserveLoadout) {
    _score = 0;
    _nextExtraLifeScore = 20000;
    _kills = 0;
    _lives = _konami30 ? 30 : 3;
    _p.weapon = WPN_N;
    _p.rapid = false;
  }
  syncSharedFromGame(preserveLoadout);
  if (stageNum == 2 || stageNum == 4) {
    _stage2.reset(preserveLoadout, stageNum);
  } else if (stageNum == 3) {
    _stage3.reset(preserveLoadout);
  } else {
    _sideCampaign.reset(stageNum, preserveLoadout);
  }
}

void ContraGame::resetRun(bool hardMode) {
  _currentStage = 1;
  _hardMode = hardMode;
  _score = 0;
  _nextExtraLifeScore = 20000;
  _kills = 0;
  _lives = _konami30 ? 30 : 3;
  _camX = 0;
  _shakeTimer = 0;
  _ambientRunnerTimer = 90;

  memset(_bullets, 0, sizeof(_bullets));
  memset(_enemies, 0, sizeof(_enemies));
  memset(_capsules, 0, sizeof(_capsules));
  memset(_drops, 0, sizeof(_drops));
  memset(_particles, 0, sizeof(_particles));
  memset(_enemySpawned, 0, sizeof(_enemySpawned));
  memset(_capsuleSpawned, 0, sizeof(_capsuleSpawned));

  for (int b = 0; b < 2; ++b) {
    _bridges[b].triggered = false;
    _bridges[b].nextExplodeIdx = 0;
    _bridges[b].timer = 0;
    for (int i = 0; i < STAGE1_BRIDGES[b].numSegments; ++i) {
      _bridges[b].segAlive[i] = true;
      _bridges[b].segFlash[i] = 0;
    }
  }

  _boss = BossState();
  _boss.coreHp = hardMode ? 68.0f : 48.0f;
  _boss.leftCannonHp = hardMode ? 20.0f : 14.0f;
  _boss.rightCannonHp = hardMode ? 20.0f : 14.0f;

  spawnPlayer(true);
}

void ContraGame::spawnPlayer(bool fullReset) {
  _p.vx = 0;
  _p.vy = 0;
  _p.facing = 1;
  _p.aimX = 1;
  _p.aimY = 0;
  _p.onGround = false;
  _p.onOneway = false;
  _p.inWater = false;
  _p.duckingWater = false;
  _p.prone = false;
  _p.dead = false;
  _p.invulnTimer = 140;  // 复活约2.3秒无敌闪烁
  _p.barrierTimer = 0;
  _p.respawnTimer = 0;
  _p.fireCooldown = 0;
  _p.dropThroughTimer = 0;

  if (fullReset) {
    _p.x = 28;
    _p.y = 40;
    _p.weapon = WPN_N;
    _p.rapid = false;
  } else {
    // 原地安全上空复活（避免直接落入无桥深渊）
    float safeX = _camX + 44.0f;
    if (safeX >= 492 && safeX <= 708) safeX = 470;
    if (safeX >= 1148 && safeX <= 1364) safeX = 1130;
    _p.x = safeX;
    _p.y = 26;
    _p.weapon = WPN_N;
    _p.rapid = false;
  }
}

void ContraGame::addScore(uint32_t pts) {
  _score += pts;
  if (_score > _input.settings().highScore) {
    _input.settings().highScore = _score;
  }
  if (_score >= _nextExtraLifeScore) {
    ++_lives;
    _nextExtraLifeScore += 30000;
    _sound.playSfx(SFX_POWERUP);
  }
}

bool ContraGame::isBridgeActiveAt(float x, float& outY) const {
  for (int b = 0; b < 2; ++b) {
    const auto& bd = STAGE1_BRIDGES[b];
    float bw = bd.numSegments * 16.0f;
    if (x >= bd.startX && x < bd.startX + bw) {
      int seg = static_cast<int>((x - bd.startX) / 16.0f);
      if (seg >= 0 && seg < bd.numSegments && _bridges[b].segAlive[seg]) {
        outY = static_cast<float>(bd.y);
        return true;
      }
    }
  }
  return false;
}

float ContraGame::queryGroundY(float x, float prevBottomY, float newBottomY,
                               bool allowOneway, bool& outIsWater,
                               bool& outIsOneway) const {
  float bestY = 9999.0f;
  outIsWater = false;
  outIsOneway = false;

  // 1. 静态平台检测（支持双脚宽度 +-4px 边缘容错）
  for (int i = 0; i < NUM_PLATFORMS; ++i) {
    const auto& pl = STAGE1_PLATFORMS[i];
    if (x + 4.0f < pl.x1 || x - 4.0f > pl.x2) continue;
    if (pl.type == PLAT_ONEWAY && !allowOneway) continue;

    float py = static_cast<float>(pl.y);
    // 单向平台只在从上方穿过时拦截，实心/水底只要略高于或刚穿过就吸附
    float tol = (pl.type == PLAT_ONEWAY) ? 2.5f : 5.5f;
    if (prevBottomY <= py + tol && newBottomY >= py) {
      if (py < bestY) {
        bestY = py;
        outIsWater = (pl.type == PLAT_WATER_BED);
        outIsOneway = (pl.type == PLAT_ONEWAY);
      }
    }
  }

  // 2. 动态爆破木桥检测
  if (allowOneway) {
    for (int offset = -3; offset <= 3; offset += 6) {
      float by = 0;
      if (isBridgeActiveAt(x + offset, by)) {
        if (prevBottomY <= by + 2.5f && newBottomY >= by) {
          if (by < bestY) {
            bestY = by;
            outIsWater = false;
            outIsOneway = true;
          }
        }
      }
    }
  }

  return bestY;
}

void ContraGame::spawnExplosion(float x, float y, int count, bool big) {
  for (int i = 0; i < count; ++i) {
    for (int s = 0; s < MAX_PARTICLES; ++s) {
      if (!_particles[s].active) {
        auto& pt = _particles[s];
        pt.active = true;
        pt.x = x + (random(-4, 5));
        pt.y = y + (random(-4, 5));
        float ang = (random(0, 360)) * 0.017453f;
        float spd = (big ? 1.8f : 1.2f) * (0.4f + random(0, 10) / 10.0f);
        pt.vx = cosf(ang) * spd;
        pt.vy = sinf(ang) * spd - (big ? 0.5f : 0.2f);
        uint16_t cPick = random(0, 3);
        pt.color = (cPick == 0) ? Pal::YELLOW : (cPick == 1 ? Pal::ORANGE : Pal::WHITE);
        pt.maxLife = big ? random(14, 24) : random(8, 16);
        pt.life = pt.maxLife;
        pt.size = big ? random(2, 4) : random(1, 3);
        break;
      }
    }
  }
}

void ContraGame::spawnSplash(float x, float y) {
  for (int i = 0; i < 6; ++i) {
    for (int s = 0; s < MAX_PARTICLES; ++s) {
      if (!_particles[s].active) {
        auto& pt = _particles[s];
        pt.active = true;
        pt.x = x + random(-4, 5);
        pt.y = y;
        pt.vx = (i - 2.5f) * 0.45f;
        pt.vy = -1.6f - random(0, 10) * 0.1f;
        pt.color = (i & 1) ? Pal::WHITE : Pal::WATER_TOP;
        pt.maxLife = 14;
        pt.life = 14;
        pt.size = 2;
        break;
      }
    }
  }
}

void ContraGame::spawnEnemyBullet(float x, float y, float vx, float vy, float gravity) {
  for (int i = 0; i < MAX_BULLETS; ++i) {
    if (!_bullets[i].active) {
      auto& b = _bullets[i];
      b.active = true;
      b.isEnemy = true;
      b.wpn = WPN_N;
      b.x = x;
      b.y = y;
      b.vx = vx;
      b.vy = vy;
      b.gravity = gravity;
      b.dmg = 1.0f;
      b.age = 0;
      b.pierce = false;
      return;
    }
  }
}

void ContraGame::firePlayerWeapon() {
  // 统计屏幕上当前玩家子弹数量（防止过度刷屏）
  int activeCount = 0;
  for (int i = 0; i < MAX_BULLETS; ++i) {
    if (_bullets[i].active && !_bullets[i].isEnemy) ++activeCount;
  }
  int cap = (_p.weapon == WPN_S) ? 15 : (_p.weapon == WPN_M ? 8 : 5);
  if (activeCount >= cap) return;

  // 枪口位置根据姿势与瞄准方向计算
  float mx = _p.x;
  float my = _p.y - 12.0f;
  if (_p.prone) {
    mx = _p.x + _p.facing * 10.0f;
    my = _p.y - 4.0f;
  } else if (_p.inWater) {
    mx = _p.x + _p.aimX * 8.0f;
    my = _p.y - 11.0f + _p.aimY * 6.0f;
  } else {
    mx = _p.x + _p.aimX * 8.0f;
    my = _p.y - 13.0f + _p.aimY * 8.0f;
  }

  float dirLen = sqrtf(static_cast<float>(_p.aimX * _p.aimX + _p.aimY * _p.aimY));
  if (dirLen < 0.1f) dirLen = 1.0f;
  float ux = _p.aimX / dirLen;
  float uy = _p.aimY / dirLen;
  float rapidMult = _p.rapid ? 1.28f : 1.0f;

  auto spawnOne = [&](float vx, float vy, WeaponType w, float dmg, bool pierce) {
    for (int i = 0; i < MAX_BULLETS; ++i) {
      if (!_bullets[i].active) {
        auto& b = _bullets[i];
        b.active = true;
        b.isEnemy = false;
        b.wpn = w;
        b.x = mx;
        b.y = my;
        b.vx = vx;
        b.vy = vy;
        b.gravity = 0.0f;
        b.dmg = dmg;
        b.age = 0;
        b.pierce = pierce;
        return;
      }
    }
  };

  switch (_p.weapon) {
    case WPN_N:
      spawnOne(ux * 4.2f * rapidMult, uy * 4.2f * rapidMult, WPN_N, 1.0f, false);
      _p.fireCooldown = _p.rapid ? 7 : 11;
      if (!_input.settings().autoFire) _sound.playSfx(SFX_FIRE_N);
      break;
    case WPN_M:
      spawnOne(ux * 5.0f * rapidMult, uy * 5.0f * rapidMult, WPN_M, 1.8f, false);
      _p.fireCooldown = _p.rapid ? 4 : 7;
      if (!_input.settings().autoFire) _sound.playSfx(SFX_FIRE_M);
      break;
    case WPN_S: {
      float baseAng = atan2f(uy, ux);
      const float offsets[5] = {-0.38f, -0.19f, 0.0f, 0.19f, 0.38f};
      float spd = 4.3f * rapidMult;
      for (int k = 0; k < 5; ++k) {
        float a = baseAng + offsets[k];
        spawnOne(cosf(a) * spd, sinf(a) * spd, WPN_S, 1.4f, false);
      }
      _p.fireCooldown = _p.rapid ? 8 : 13;
      if (!_input.settings().autoFire) _sound.playSfx(SFX_FIRE_S);
      break;
    }
    case WPN_L:
      spawnOne(ux * 6.8f * rapidMult, uy * 6.8f * rapidMult, WPN_L, 3.0f, true);
      _p.fireCooldown = _p.rapid ? 7 : 11;
      if (!_input.settings().autoFire) _sound.playSfx(SFX_FIRE_L);
      break;
    case WPN_F:
      spawnOne(ux * 3.5f * rapidMult, uy * 3.5f * rapidMult, WPN_F, 2.8f, false);
      _p.fireCooldown = _p.rapid ? 8 : 12;
      if (!_input.settings().autoFire) _sound.playSfx(SFX_FIRE_F);
      break;
  }
}

void ContraGame::tick(const InputState& in) {
  ++_frame;
  switch (_state) {
    case STATE_TITLE:       updateTitle(in); break;
    case STATE_STAGE_INTRO: updateIntro(); break;
    case STATE_PLAYING:     updatePlaying(in); break;
    case STATE_PAUSED:      updatePaused(in); break;
    case STATE_CALIBRATE:   updateCalibrate(in); break;
    case STATE_BOSS_DYING:  updateBossDying(); break;
    case STATE_STAGE_CLEAR: updateStageClear(in); break;
    case STATE_GAME_OVER:   updateGameOver(in); break;
  }
  updateLED();
  _sound.tick();
}

void ContraGame::updateTitle(const InputState& in) {
  // 监听经典科乐美秘籍: 上 上 下 下 左 右 左 右 B A (或 Jump + Fire)
  bool dirUp    = (in.dirY < 0 && in.prevDirY >= 0);
  bool dirDown  = (in.dirY > 0 && in.prevDirY <= 0);
  bool dirLeft  = (in.dirX < 0 && in.prevDirX >= 0);
  bool dirRight = (in.dirX > 0 && in.prevDirX <= 0);

  if (dirUp || dirDown || dirLeft || dirRight || in.btnBPressed || in.btnAPressed) {
    bool match = false;
    switch (_konamiStep) {
      case 0: case 1: match = dirUp; break;
      case 2: case 3: match = dirDown; break;
      case 4: case 6: match = dirLeft; break;
      case 5: case 7: match = dirRight; break;
      case 8:         match = in.btnBPressed; break;
      case 9:         match = in.btnAPressed; break;
    }
    if (match) {
      ++_konamiStep;
      if (_konamiStep >= 10) {
        _konami30 = true;
        _konamiStep = 0;
        _sound.playSfx(SFX_CODE);
        return;  // 防止第10步的 A 直接启动游戏
      }
    } else if (!in.btnAPressed) {
      _konamiStep = dirUp ? 1 : 0;
    }
  }

  // 上下切换选项 (0=关卡选择+开始, 1=难度切换, 2=30命秘籍, 3=摇杆校准)
  if (dirUp) {
    _titleCursor = (_titleCursor + 3) % 4;
    _sound.playSfx(SFX_MENU);
  } else if (dirDown) {
    _titleCursor = (_titleCursor + 1) % 4;
    _sound.playSfx(SFX_MENU);
  }

  // 在第0行用左右键切换开打关卡 1~8
  if (_titleCursor == 0 && (dirLeft || dirRight)) {
    if (dirRight) {
      _selectedStartStage = (_selectedStartStage % 8) + 1;
    } else {
      _selectedStartStage = (_selectedStartStage == 1) ? 8 : (_selectedStartStage - 1);
    }
    _sound.playSfx(SFX_MENU);
  }

  if (in.btnAPressed || in.joyBtnPressed) {
    if (_titleCursor == 0) {
      startStage(_selectedStartStage, false);
      _state = STATE_STAGE_INTRO;
      _stateTimer = 95;
      _sound.playBgm(BGM_STOP);
      _sound.playSfx(SFX_POWERUP);
    } else if (_titleCursor == 1) {
      _hardMode = !_hardMode;
      _sound.playSfx(SFX_MENU);
    } else if (_titleCursor == 2) {
      _konami30 = !_konami30;
      _sound.playSfx(_konami30 ? SFX_CODE : SFX_MENU);
    } else if (_titleCursor == 3) {
      _calStage = 0;
      _calFromPause = false;
      _state = STATE_CALIBRATE;
      _sound.playSfx(SFX_MENU);
    }
  }
}

void ContraGame::updateIntro() {
  if (_stateTimer > 0) --_stateTimer;
  if (_stateTimer == 0) {
    _state = STATE_PLAYING;
    _sound.playBgm(stageBgm(_currentStage), true);
  }
}

void ContraGame::updatePaused(const InputState& in) {
  if (in.joyBtnPressed || in.pwrPressed || (_input.settings().autoFire && in.btnBPressed)) {
    _state = STATE_PLAYING;
    _sound.playSfx(SFX_MENU);
    return;
  }

  bool up = (in.dirY < 0 && in.prevDirY >= 0);
  bool down = (in.dirY > 0 && in.prevDirY <= 0);
  if (up) {
    _pauseCursor = (_pauseCursor + 6) % 7;
    _sound.playSfx(SFX_MENU);
  } else if (down) {
    _pauseCursor = (_pauseCursor + 1) % 7;
    _sound.playSfx(SFX_MENU);
  }

  if (in.btnAPressed) {
    auto& cfg = _input.settings();
    switch (_pauseCursor) {
      case 0:  // 继续游戏
        _state = STATE_PLAYING;
        break;
      case 1:  // 自动开火切换
        cfg.autoFire = !cfg.autoFire;
        _input.saveSettings();
        break;
      case 2:  // 摇杆校准
        _calStage = 0;
        _calFromPause = true;
        _state = STATE_CALIBRATE;
        break;
      case 3:  // 屏幕方向翻转
        cfg.rotation = (cfg.rotation == 1) ? 3 : 1;
        M5.Display.setRotation(cfg.rotation);
        cfg.signX = -cfg.signX;
        cfg.signY = -cfg.signY;
        _input.saveSettings();
        break;
      case 4:  // 音乐/音效开关
        if (cfg.bgmEnabled && cfg.sfxEnabled) {
          cfg.bgmEnabled = false;
        } else if (!cfg.bgmEnabled && cfg.sfxEnabled) {
          cfg.sfxEnabled = false;
        } else {
          cfg.bgmEnabled = true;
          cfg.sfxEnabled = true;
        }
        _sound.setEnabled(cfg.sfxEnabled, cfg.bgmEnabled);
        _input.saveSettings();
        break;
      case 5:  // 重开当前关
        startStage(_currentStage, false);
        _state = STATE_STAGE_INTRO;
        _stateTimer = 80;
        _sound.playBgm(BGM_STOP);
        break;
      case 6:  // 返回标题
        _state = STATE_TITLE;
        _sound.playBgm(BGM_TITLE, true);
        break;
    }
    _sound.playSfx(SFX_MENU);
  }
}

void ContraGame::updateCalibrate(const InputState& in) {
  // 校准向导: 0=居中确认, 1=向右推并按A, 2=向上推并按A, 3=完成
  if (in.btnBPressed || in.pwrPressed) {
    _state = _calFromPause ? STATE_PAUSED : STATE_TITLE;
    _sound.playSfx(SFX_MENU);
    return;
  }

  if (in.btnAPressed || in.joyBtnPressed) {
    if (_calStage == 0) {
      _input.calibrateCenter();
      _calStage = 1;
      _sound.playSfx(SFX_MENU);
    } else if (_calStage == 1) {
      _calRightX = in.rawX;
      _calRightY = in.rawY;
      _calStage = 2;
      _sound.playSfx(SFX_MENU);
    } else if (_calStage == 2) {
      _calUpX = in.rawX;
      _calUpY = in.rawY;
      _input.applyDirectionCalibration(_calRightX, _calRightY, _calUpX, _calUpY);
      _calStage = 3;
      _sound.playSfx(SFX_POWERUP);
    } else {
      _state = _calFromPause ? STATE_PAUSED : STATE_TITLE;
      _sound.playSfx(SFX_MENU);
    }
  }
}

void ContraGame::updatePlaying(const InputState& in) {
  // 暂停键: 摇杆中键按下 或 电源键短按 或(自动开火模式下)顶部侧键B
  if (in.joyBtnPressed || in.pwrPressed || (_input.settings().autoFire && in.btnBPressed)) {
    _pauseCursor = 0;
    _state = STATE_PAUSED;
    _sound.playSfx(SFX_MENU);
    return;
  }

  if (_currentStage >= 2) {
    bool stClear = false;
    bool stGameOver = false;
    if (_currentStage == 2 || _currentStage == 4) {
      _stage2.update(in, stClear, stGameOver);
    } else if (_currentStage == 3) {
      _stage3.update(in, stClear, stGameOver);
    } else {
      _sideCampaign.update(in, stClear, stGameOver);
    }
    syncGameFromShared();
    if (stClear) {
      _input.saveSettings();
      if (_currentStage < 8) {
        startStage(_currentStage + 1, true);
        _state = STATE_STAGE_INTRO;
        _stateTimer = 95;
        _sound.playBgm(BGM_STOP);
        _sound.playSfx(SFX_POWERUP);
      } else {
        _state = STATE_TITLE;
        _sound.playBgm(BGM_TITLE, true);
      }
    } else if (stGameOver) {
      _input.saveSettings();
      _state = STATE_GAME_OVER;
      _stateTimer = 180;
      _sound.playBgm(BGM_GAMEOVER, false);
    }
    return;
  }

  if (_shakeTimer > 0) --_shakeTimer;

  updatePlayer(in);
  updateSpawns();
  updateBridges();
  updateEnemies();
  updateBoss();
  updateBullets();
  updateCapsulesAndDrops();
  updateParticles();
}

void ContraGame::killPlayer() {
  if (_p.dead || _p.invulnTimer > 0 || _p.barrierTimer > 0) return;
  _p.dead = true;
  _p.respawnTimer = 85;
  _shakeTimer = 10;
  spawnExplosion(_p.x, _p.y - 10.0f, 18, true);
  _sound.playSfx(SFX_DEATH);
}

void ContraGame::updatePlayer(const InputState& in) {
  if (_p.dead) {
    if (_p.respawnTimer > 0) --_p.respawnTimer;
    if (_p.respawnTimer == 0) {
      --_lives;
      if (_lives <= 0) {
        _input.saveSettings();
        _state = STATE_GAME_OVER;
        _stateTimer = 180;
        _sound.playBgm(BGM_GAMEOVER, false);
      } else {
        spawnPlayer(false);
      }
    }
    return;
  }

  if (_p.invulnTimer > 0) --_p.invulnTimer;
  if (_p.barrierTimer > 0) --_p.barrierTimer;
  if (_p.fireCooldown > 0) --_p.fireCooldown;
  if (_p.dropThroughTimer > 0) --_p.dropThroughTimer;

  // 1. 方向与姿势判定
  if (in.dirX != 0) _p.facing = in.dirX;

  _p.prone = (_p.onGround && !_p.inWater && in.dirX == 0 && in.dirY > 0);
  _p.duckingWater = (_p.onGround && _p.inWater && in.dirY > 0);

  if (_p.prone) {
    _p.aimX = _p.facing;
    _p.aimY = 0;
  } else if (in.dirX == 0 && in.dirY < 0) {
    _p.aimX = 0;
    _p.aimY = -1;
  } else if (in.dirX == 0 && in.dirY > 0 && !_p.onGround) {
    _p.aimX = 0;
    _p.aimY = 1;
  } else if (in.dirX != 0 && in.dirY != 0) {
    _p.aimX = in.dirX;
    _p.aimY = in.dirY;
  } else {
    _p.aimX = _p.facing;
    _p.aimY = 0;
  }

  // 2. 水平移动
  if (_p.prone) {
    _p.vx = 0;
  } else {
    float spd = _p.inWater ? WATER_SPEED : RUN_SPEED;
    _p.vx = in.dirX * spd;
  }
  if (_p.vx != 0 && _p.onGround) ++_p.runAnim;

  // 3. 跳跃 / 向下穿透单向平台
  if (in.jumpPressed && _p.onGround) {
    if (in.dirY > 0 && _p.onOneway) {
      // 下 + 跳: 从高台落到下层
      _p.dropThroughTimer = 14;
      _p.onGround = false;
      _p.onOneway = false;
      _p.y += 2.0f;
      _p.vy = 1.0f;
    } else if (!_p.duckingWater) {
      _p.vy = JUMP_VEL;
      _p.onGround = false;
      _p.inWater = false;
      _p.prone = false;
      _sound.playSfx(SFX_JUMP);
    }
  }

  // 4. 重力与位置积分
  float prevY = _p.y;
  _p.vy += GRAVITY;
  if (_p.vy > MAX_FALL_SPEED) _p.vy = MAX_FALL_SPEED;
  _p.x += _p.vx;
  _p.y += _p.vy;

  // 水平世界与镜头边界限制
  float minX = _camX + 6.0f;
  float maxX = _boss.active ? (BOSS_WALL_X - 8.0f) : (WORLD_W - 10.0f);
  if (_p.x < minX) _p.x = minX;
  if (_p.x > maxX) _p.x = maxX;

  // 5. 地面/水体/平台碰撞
  bool allowOneway = (_p.vy >= 0.0f && _p.dropThroughTimer == 0);
  bool hitWater = false;
  bool hitOneway = false;
  float gy = queryGroundY(_p.x, prevY, _p.y, allowOneway, hitWater, hitOneway);
  if (gy < 9000.0f && _p.vy >= 0.0f) {
    bool wasInWater = _p.inWater;
    _p.y = gy;
    _p.vy = 0;
    _p.onGround = true;
    _p.onOneway = hitOneway;
    _p.inWater = hitWater;
    if (!wasInWater && hitWater) {
      spawnSplash(_p.x, gy - 8.0f);
      _sound.playSfx(SFX_SPLASH);
    }
  } else {
    _p.onGround = false;
    _p.onOneway = false;
    if (_p.vy > 0.5f) _p.inWater = false;
  }

  // 掉入桥下深渊死亡
  if (_p.y > SCREEN_H + 10) {
    _p.invulnTimer = 0;
    _p.barrierTimer = 0;
    killPlayer();
    return;
  }

  // 6. 镜头单向向右推进 (直到锁定 Boss 战区)
  if (!_boss.active) {
    float targetCam = _p.x - SCREEN_W * 0.40f;
    if (targetCam > _camX) _camX = targetCam;
    if (_camX >= BOSS_CAM_X) {
      _camX = BOSS_CAM_X;
      _boss.active = true;
      _sound.playBgm(BGM_BOSS, true);
    }
  }

  // 7. 射击（水中潜伏时不可射击；默认自动连续发射）
  if (!_p.duckingWater) {
    bool wantFire = _input.settings().autoFire || in.fireHeld || in.firePressed;
    if (wantFire && ((in.firePressed && _p.fireCooldown <= 2) || _p.fireCooldown == 0)) {
      firePlayerWeapon();
    }
  }
}

void ContraGame::updateSpawns() {
  // 预设敌人触发
  for (int i = 0; i < NUM_ENEMY_SPAWNS; ++i) {
    if (!_enemySpawned[i] && STAGE1_ENEMIES[i].x <= _camX + SCREEN_W + 18) {
      _enemySpawned[i] = true;
      for (int s = 0; s < MAX_ENEMIES; ++s) {
        if (!_enemies[s].active) {
          auto& e = _enemies[s];
          const auto& def = STAGE1_ENEMIES[i];
          e.active = true;
          e.kind = def.kind;
          e.x = static_cast<float>(def.x);
          e.y = static_cast<float>(def.y);
          e.vx = 0;
          e.vy = 0;
          e.dir = def.dir;
          e.animTick = 0;
          e.flashTimer = 0;
          e.stateTimer = 0;
          e.armored = false;
          e.onGround = (def.kind != ENM_WALL_TURRET);
          if (def.kind == ENM_RUNNER) {
            e.hp = 1.0f;
            e.vx = -1.15f;
          } else if (def.kind == ENM_SNIPER) {
            e.hp = _hardMode ? 2.0f : 1.0f;
            e.fireCooldown = 45 + (i % 3) * 20;
          } else if (def.kind == ENM_WALL_TURRET) {
            e.hp = _hardMode ? 8.0f : 5.0f;
            e.fireCooldown = 50;
          } else {  // PILLBOX
            e.hp = _hardMode ? 9.0f : 6.0f;
            e.fireCooldown = 60;
          }
          break;
        }
      }
    }
  }

  // 空中武器飞囊触发
  for (int i = 0; i < NUM_CAPSULES; ++i) {
    if (!_capsuleSpawned[i] && _camX >= STAGE1_CAPSULES[i].triggerCamX) {
      _capsuleSpawned[i] = true;
      for (int s = 0; s < MAX_CAPSULES; ++s) {
        if (!_capsules[s].active) {
          _capsules[s].active = true;
          _capsules[s].x = _camX - 10.0f;
          _capsules[s].baseY = static_cast<float>(STAGE1_CAPSULES[i].y);
          _capsules[s].y = _capsules[s].baseY;
          _capsules[s].reward = STAGE1_CAPSULES[i].reward;
          _capsules[s].age = 0;
          break;
        }
      }
    }
  }

  // 丛林经典定时刷出的冲锋跑兵（Boss 战后停止刷出）
  if (!_boss.active) {
    if (_ambientRunnerTimer > 0) --_ambientRunnerTimer;
    if (_ambientRunnerTimer == 0) {
      _ambientRunnerTimer = _hardMode ? random(95, 145) : random(140, 210);
      float spawnX = _camX + SCREEN_W + 8.0f;
      // 如果刷在桥上则高度为82，否则为108
      bool dummyW = false, dummyO = false;
      float gy = queryGroundY(spawnX, 60.0f, 125.0f, true, dummyW, dummyO);
      if (gy < 9000.0f) {
        for (int s = 0; s < MAX_ENEMIES; ++s) {
          if (!_enemies[s].active) {
            auto& e = _enemies[s];
            e.active = true;
            e.kind = ENM_RUNNER;
            e.x = spawnX;
            e.y = gy;
            e.vx = -1.25f;
            e.vy = 0;
            e.dir = -1;
            e.hp = 1.0f;
            e.onGround = true;
            e.armored = false;
            e.flashTimer = 0;
            e.animTick = 0;
            break;
          }
        }
      }
    }
  }
}

void ContraGame::updateBridges() {
  for (int b = 0; b < 2; ++b) {
    const auto& bd = STAGE1_BRIDGES[b];
    auto& rt = _bridges[b];
    if (!rt.triggered && !_p.dead && _p.x >= bd.startX - 8) {
      rt.triggered = true;
      rt.timer = 10;
    }
    if (rt.triggered && rt.nextExplodeIdx < bd.numSegments) {
      if (rt.timer > 0) --rt.timer;
      if (rt.timer == 0) {
        uint8_t idx = rt.nextExplodeIdx;
        if (rt.segFlash[idx] == 0) {
          rt.segFlash[idx] = 8;
          rt.timer = 8;
        } else {
          rt.segAlive[idx] = false;
          float bx = bd.startX + idx * 16.0f + 8.0f;
          spawnExplosion(bx, bd.y + 3.0f, 10, true);
          _shakeTimer = 4;
          _sound.playSfx(SFX_BRIDGE_BOOM);
          ++rt.nextExplodeIdx;
          rt.timer = 7;
        }
      }
      for (int i = 0; i < bd.numSegments; ++i) {
        if (rt.segFlash[i] > 1) --rt.segFlash[i];
      }
    }
  }
}

void ContraGame::updateEnemies() {
  for (int i = 0; i < MAX_ENEMIES; ++i) {
    auto& e = _enemies[i];
    if (!e.active) continue;
    if (e.flashTimer > 0) --e.flashTimer;
    ++e.animTick;

    // 离开屏幕左侧过远销毁
    if (e.x < _camX - 28.0f || e.y > SCREEN_H + 18.0f) {
      e.active = false;
      continue;
    }

    if (e.kind == ENM_RUNNER) {
      float prevY = e.y;
      e.vy += GRAVITY;
      if (e.vy > MAX_FALL_SPEED) e.vy = MAX_FALL_SPEED;

      // 跑兵在地面接近悬崖边缘时向前跳跃！
      if (e.onGround) {
        bool w = false, o = false;
        float aheadY = queryGroundY(e.x + e.dir * 8.0f, e.y - 2.0f, e.y + 6.0f, true, w, o);
        if (aheadY > 9000.0f) {
          e.vy = -3.4f;
          e.onGround = false;
        }
      }

      e.x += e.vx;
      e.y += e.vy;

      bool w = false, o = false;
      float gy = queryGroundY(e.x, prevY, e.y, true, w, o);
      if (gy < 9000.0f && e.vy >= 0.0f) {
        e.y = gy;
        e.vy = 0;
        e.onGround = true;
      } else {
        e.onGround = false;
      }
    } else if (e.kind == ENM_SNIPER) {
      e.dir = (_p.x < e.x) ? -1 : 1;
      if (e.x <= _camX + SCREEN_W + 4 && e.x >= _camX - 8) {
        if (e.fireCooldown > 0) --e.fireCooldown;
        if (e.fireCooldown == 0) {
          float dx = _p.x - e.x;
          float dy = (_p.y - 10.0f) - (e.y - 10.0f);
          float len = sqrtf(dx * dx + dy * dy);
          if (len > 1.0f) {
            float spd = _hardMode ? 2.2f : 1.75f;
            spawnEnemyBullet(e.x + e.dir * 6, e.y - 10.0f, dx / len * spd, dy / len * spd);
          }
          e.fireCooldown = _hardMode ? 68 : 96;
        }
      }
    } else if (e.kind == ENM_WALL_TURRET) {
      if (e.x <= _camX + SCREEN_W + 4 && e.x >= _camX - 8) {
        if (e.fireCooldown > 0) --e.fireCooldown;
        if (e.fireCooldown == 0) {
          float dx = _p.x - e.x;
          float dy = (_p.y - 10.0f) - e.y;
          // 量化成 12 个旋转角度 (每 30 度一格)
          float ang = atan2f(dy, dx);
          float step = 3.1415926f / 6.0f;
          ang = roundf(ang / step) * step;
          float spd = _hardMode ? 2.1f : 1.65f;
          spawnEnemyBullet(e.x + cosf(ang) * 7.0f, e.y + sinf(ang) * 7.0f,
                           cosf(ang) * spd, sinf(ang) * spd);
          e.fireCooldown = _hardMode ? 55 : 80;
        }
      }
    } else if (e.kind == ENM_PILLBOX) {
      // 周期性开盖射击 / 闭盖装甲无敌
      ++e.stateTimer;
      uint8_t phase = e.stateTimer % 150;
      e.armored = (phase >= 85);
      if (!e.armored && (phase == 25 || phase == 55) &&
          e.x <= _camX + SCREEN_W + 4 && e.x >= _camX - 8) {
        float dx = _p.x - e.x;
        float dy = (_p.y - 10.0f) - (e.y - 8.0f);
        float len = sqrtf(dx * dx + dy * dy);
        if (len > 1.0f) {
          float spd = _hardMode ? 2.1f : 1.7f;
          spawnEnemyBullet(e.x, e.y - 8.0f, dx / len * spd, dy / len * spd);
        }
      }
    }

    // 玩家与敌人接触判定
    if (!_p.dead) {
      float pw = _p.prone ? 16.0f : 10.0f;
      float ph = _p.prone ? 8.0f : (_p.duckingWater ? 4.0f : 18.0f);
      float pyTop = _p.y - ph;
      float ex = e.x;
      float eyTop = (e.kind == ENM_WALL_TURRET) ? (e.y - 7.0f) : (e.y - 16.0f);
      float ew = 10.0f;
      float eh = (e.kind == ENM_WALL_TURRET) ? 14.0f : 16.0f;

      if (fabsf(_p.x - ex) < (pw + ew) * 0.45f &&
          pyTop < eyTop + eh && _p.y > eyTop) {
        if (_p.barrierTimer > 0) {
          if (!e.armored) {
            e.active = false;
            ++_kills;
            addScore(200);
            spawnExplosion(e.x, e.y - 8.0f, 10, false);
            _sound.playSfx(SFX_EXPLODE);
          }
        } else {
          killPlayer();
        }
      }
    }
  }
}

void ContraGame::updateBoss() {
  if (!_boss.active || _boss.defeated) return;
  if (_boss.coreFlash > 0) --_boss.coreFlash;
  if (_boss.leftFlash > 0) --_boss.leftFlash;
  if (_boss.rightFlash > 0) --_boss.rightFlash;

  // 1. 墙顶狙击手逻辑
  if (_boss.sniperAlive) {
    if (_boss.sniperTimer > 0) --_boss.sniperTimer;
    if (_boss.sniperTimer == 0) {
      float sx = 2318.0f;
      float sy = 36.0f;
      float dx = _p.x - sx;
      float dy = (_p.y - 10.0f) - sy;
      float len = sqrtf(dx * dx + dy * dy);
      if (len > 1.0f) {
        float spd = _hardMode ? 2.3f : 1.85f;
        spawnEnemyBullet(sx - 6, sy, dx / len * spd, dy / len * spd);
      }
      _boss.sniperTimer = _hardMode ? 65 : 95;
    }
  } else {
    if (_boss.sniperRespawn > 0) --_boss.sniperRespawn;
    if (_boss.sniperRespawn == 0) {
      _boss.sniperAlive = true;
      _boss.sniperTimer = 60;
    }
  }

  // 2. 双联装上层迫击/等离子炮台
  if (_boss.leftCannonHp > 0 || _boss.rightCannonHp > 0) {
    if (_boss.cannonTimer > 0) --_boss.cannonTimer;
    if (_boss.cannonTimer == 0) {
      bool shootLeft = ((_frame / 30) & 1) == 0;
      if (shootLeft && _boss.leftCannonHp <= 0) shootLeft = false;
      if (!shootLeft && _boss.rightCannonHp <= 0) shootLeft = true;

      float cx = shootLeft ? 2296.0f : 2326.0f;
      float cy = 62.0f;
      float vx = shootLeft ? -1.45f : -1.95f;
      if (random(0, 2) == 0) vx -= 0.35f;
      spawnEnemyBullet(cx - 5, cy, vx, -1.55f, 0.055f);
      _boss.cannonTimer = _hardMode ? 32 : 48;
    }
  }
}

void ContraGame::updateBullets() {
  for (int i = 0; i < MAX_BULLETS; ++i) {
    auto& b = _bullets[i];
    if (!b.active) continue;
    ++b.age;

    b.vy += b.gravity;
    b.x += b.vx;
    b.y += b.vy;

    // 螺旋火球 F 弹的轨迹扰动
    if (!b.isEnemy && b.wpn == WPN_F) {
      float perp = sinf(b.age * 0.65f) * 1.4f;
      b.y += perp;
    }

    if (b.x < _camX - 12 || b.x > _camX + SCREEN_W + 12 ||
        b.y < -10 || b.y > SCREEN_H + 10) {
      b.active = false;
      continue;
    }

    if (b.isEnemy) {
      // 敌方子弹撞击地面则销毁（如 Boss 抛物线火球）
      if (b.gravity > 0 && b.y >= 108.0f) {
        spawnExplosion(b.x, 107.0f, 4, false);
        b.active = false;
        continue;
      }
      // 检测命中玩家
      if (!_p.dead && _p.invulnTimer == 0 && _p.barrierTimer == 0) {
        float pw = _p.prone ? 14.0f : 8.0f;
        float ph = _p.prone ? 7.0f : (_p.duckingWater ? 3.0f : 18.0f);
        float pyTop = _p.y - ph;
        if (!_p.duckingWater && fabsf(b.x - _p.x) < pw * 0.5f &&
            b.y >= pyTop && b.y <= _p.y - 1.0f) {
          b.active = false;
          killPlayer();
        }
      }
      continue;
    }

    // ===== 玩家子弹命中逻辑 =====
    // 1. 空中飞囊
    for (int c = 0; c < MAX_CAPSULES; ++c) {
      if (_capsules[c].active &&
          fabsf(b.x - _capsules[c].x) < 9.0f &&
          fabsf(b.y - _capsules[c].y) < 7.0f) {
        _capsules[c].active = false;
        if (!b.pierce) b.active = false;
        spawnExplosion(_capsules[c].x, _capsules[c].y, 10, false);
        _sound.playSfx(SFX_EXPLODE);
        addScore(300);

        for (int d = 0; d < MAX_DROPS; ++d) {
          if (!_drops[d].active) {
            _drops[d].active = true;
            _drops[d].x = _capsules[c].x;
            _drops[d].y = _capsules[c].y;
            _drops[d].vx = 0.45f;
            _drops[d].vy = -1.7f;
            _drops[d].kind = _capsules[c].reward;
            break;
          }
        }
        break;
      }
    }
    if (!b.active) continue;

    // 2. 普通敌人
    for (int eIdx = 0; eIdx < MAX_ENEMIES; ++eIdx) {
      auto& e = _enemies[eIdx];
      if (!e.active) continue;
      float eyCenter = (e.kind == ENM_WALL_TURRET) ? e.y : (e.y - 9.0f);
      if (fabsf(b.x - e.x) < 9.0f && fabsf(b.y - eyCenter) < 10.0f) {
        if (e.armored) {
          b.active = false;
          _sound.playSfx(SFX_HIT);
          break;
        }
        e.hp -= b.dmg;
        e.flashTimer = 4;
        if (!b.pierce || e.kind == ENM_WALL_TURRET || e.kind == ENM_PILLBOX) {
          b.active = false;
        }
        if (e.hp <= 0.0f) {
          e.active = false;
          ++_kills;
          addScore(e.kind == ENM_RUNNER ? 100 : 300);
          spawnExplosion(e.x, eyCenter, 11, e.kind >= ENM_WALL_TURRET);
          _sound.playSfx(SFX_EXPLODE);
        } else {
          _sound.playSfx(SFX_HIT);
        }
        break;
      }
    }
    if (!b.active) continue;

    // 3. Boss 战区各部件命中
    if (_boss.active && !_boss.defeated) {
      // 3a. 墙顶狙击手 (2318, 36)
      if (_boss.sniperAlive && fabsf(b.x - 2318.0f) < 9.0f && fabsf(b.y - 34.0f) < 10.0f) {
        b.active = false;
        _boss.sniperAlive = false;
        _boss.sniperRespawn = 240;
        ++_kills;
        addScore(300);
        spawnExplosion(2318.0f, 34.0f, 10, false);
        _sound.playSfx(SFX_EXPLODE);
        continue;
      }
      // 3b. 左炮台 (2296, 62)
      if (_boss.leftCannonHp > 0 && fabsf(b.x - 2296.0f) < 10.0f && fabsf(b.y - 62.0f) < 9.0f) {
        _boss.leftCannonHp -= b.dmg;
        _boss.leftFlash = 4;
        b.active = false;
        if (_boss.leftCannonHp <= 0) {
          addScore(1000);
          spawnExplosion(2296.0f, 62.0f, 16, true);
          _shakeTimer = 6;
          _sound.playSfx(SFX_EXPLODE);
        } else {
          _sound.playSfx(SFX_HIT);
        }
        continue;
      }
      // 3c. 右炮台 (2326, 62)
      if (_boss.rightCannonHp > 0 && fabsf(b.x - 2326.0f) < 10.0f && fabsf(b.y - 62.0f) < 9.0f) {
        _boss.rightCannonHp -= b.dmg;
        _boss.rightFlash = 4;
        b.active = false;
        if (_boss.rightCannonHp <= 0) {
          addScore(1000);
          spawnExplosion(2326.0f, 62.0f, 16, true);
          _shakeTimer = 6;
          _sound.playSfx(SFX_EXPLODE);
        } else {
          _sound.playSfx(SFX_HIT);
        }
        continue;
      }
      // 3d. 脉动核心 (2298, 92)
      if (b.x >= 2288.0f && b.x <= 2314.0f && b.y >= 80.0f && b.y <= 106.0f) {
        _boss.coreHp -= b.dmg;
        _boss.coreFlash = 4;
        b.active = false;
        if (_boss.coreHp <= 0.0f) {
          _boss.coreHp = 0.0f;
          _boss.defeated = true;
          _boss.deathTimer = 130;
          addScore(10000);
          // 清除所有敌方子弹
          for (int k = 0; k < MAX_BULLETS; ++k) {
            if (_bullets[k].isEnemy) _bullets[k].active = false;
          }
          _state = STATE_BOSS_DYING;
          _shakeTimer = 25;
          _sound.playBgm(BGM_STOP);
          _sound.playSfx(SFX_BOSS_BOOM);
        } else {
          _sound.playSfx(SFX_HIT);
        }
        continue;
      }
      // 打在基地铁墙上的无效火花
      if (b.x >= BOSS_WALL_X) {
        b.active = false;
        _sound.playSfx(SFX_HIT);
      }
    }
  }
}

void ContraGame::updateCapsulesAndDrops() {
  for (int i = 0; i < MAX_CAPSULES; ++i) {
    auto& c = _capsules[i];
    if (!c.active) continue;
    ++c.age;
    c.x += 1.25f;
    c.y = c.baseY + sinf(c.age * 0.14f) * 6.0f;
    if (c.x > _camX + SCREEN_W + 20.0f) {
      c.active = false;
    }
  }

  for (int i = 0; i < MAX_DROPS; ++i) {
    auto& d = _drops[i];
    if (!d.active) continue;

    float prevY = d.y;
    d.vy += 0.11f;
    if (d.vy > 2.2f) d.vy = 2.2f;
    d.x += d.vx;
    d.y += d.vy;

    bool w = false, o = false;
    float gy = queryGroundY(d.x, prevY, d.y + 5.0f, true, w, o);
    if (gy < 9000.0f && d.vy >= 0) {
      d.y = gy - 5.0f;
      d.vx = 0;
      d.vy = 0;
    }

    if (d.x < _camX - 16 || d.y > SCREEN_H + 14) {
      d.active = false;
      continue;
    }

    // 玩家拾取徽章
    if (!_p.dead && fabsf(_p.x - d.x) < 12.0f && fabsf((_p.y - 10.0f) - d.y) < 13.0f) {
      switch (d.kind) {
        case PWR_M: _p.weapon = WPN_M; break;
        case PWR_S: _p.weapon = WPN_S; break;
        case PWR_L: _p.weapon = WPN_L; break;
        case PWR_F: _p.weapon = WPN_F; break;
        case PWR_R: _p.rapid = true; break;
        case PWR_B: _p.barrierTimer = 720; break;
      }
      d.active = false;
      addScore(1000);
      _sound.playSfx(SFX_POWERUP);
    }
  }
}

void ContraGame::updateParticles() {
  for (int i = 0; i < MAX_PARTICLES; ++i) {
    auto& pt = _particles[i];
    if (!pt.active) continue;
    pt.x += pt.vx;
    pt.y += pt.vy;
    pt.vy += 0.04f;
    if (pt.life > 0) --pt.life;
    if (pt.life == 0) pt.active = false;
  }
}

void ContraGame::updateBossDying() {
  if (_shakeTimer > 0) --_shakeTimer;
  if ((_boss.deathTimer % 9) == 0) {
    float ex = BOSS_WALL_X + random(4, 52);
    float ey = 32 + random(0, 72);
    spawnExplosion(ex, ey, 14, true);
    _shakeTimer = 6;
  }
  updateParticles();
  if (_boss.deathTimer > 0) --_boss.deathTimer;
  if (_boss.deathTimer == 0) {
    _state = STATE_STAGE_CLEAR;
    _stateTimer = 260;
    _p.inWater = false;
    _p.prone = false;
    _p.duckingWater = false;
    _sound.playBgm(BGM_CLEAR, false);
  }
}

void ContraGame::updateStageClear(const InputState& in) {
  updateParticles();
  // 通关演出：玩家向右跑进被炸开的大门！
  if (_p.x < 2345.0f) {
    _p.facing = 1;
    _p.vx = 1.4f;
    _p.x += _p.vx;
    _p.y = 108.0f;
    ++_p.runAnim;
  }
  if (_stateTimer > 0) --_stateTimer;
  if (_stateTimer < 160 && (in.btnAPressed || in.btnBPressed || in.joyBtnPressed)) {
    _input.saveSettings();
    startStage(2, true);
    _state = STATE_STAGE_INTRO;
    _stateTimer = 95;
    _sound.playBgm(BGM_STOP);
    _sound.playSfx(SFX_POWERUP);
  } else if (_stateTimer == 0) {
    _input.saveSettings();
    startStage(2, true);
    _state = STATE_STAGE_INTRO;
    _stateTimer = 95;
    _sound.playBgm(BGM_STOP);
    _sound.playSfx(SFX_POWERUP);
  }
}

void ContraGame::updateGameOver(const InputState& in) {
  updateParticles();
  if (_stateTimer > 0) --_stateTimer;
  if ((_stateTimer < 130 && (in.btnAPressed || in.btnBPressed || in.joyBtnPressed)) ||
      _stateTimer == 0) {
    _state = STATE_TITLE;
    _sound.playBgm(BGM_TITLE, true);
  }
}

void ContraGame::updateLED() {
  if (_state == STATE_PLAYING && _currentStage >= 2) {
    if (_currentStage == 2 || _currentStage == 4) {
      _stage2.updateLED(_frame);
    } else if (_currentStage == 3) {
      _stage3.updateLED(_frame);
    } else {
      _sideCampaign.updateLED(_frame);
    }
    return;
  }
  if (_state == STATE_PLAYING || _state == STATE_BOSS_DYING) {
    if (_p.dead) {
      _input.setLED(((_frame / 4) & 1) ? 90 : 0, 0, 0);
    } else if (_p.barrierTimer > 0) {
      uint8_t phase = (_frame * 12) % 255;
      _input.setLED((phase < 85) ? 60 : 10,
                    (phase >= 85 && phase < 170) ? 60 : 10,
                    (phase >= 170) ? 70 : 10);
    } else {
      switch (_p.weapon) {
        case WPN_S: _input.setLED(75, 10, 10); break;
        case WPN_M: _input.setLED(75, 40, 0); break;
        case WPN_L: _input.setLED(0, 60, 75); break;
        case WPN_F: _input.setLED(75, 65, 0); break;
        default:    _input.setLED(0, 45, 12); break;
      }
    }
  } else if (_state == STATE_STAGE_CLEAR) {
    _input.setLED(0, 80, 40);
  } else if (_state == STATE_GAME_OVER) {
    _input.setLED(70, 0, 0);
  } else {
    _input.setLED(10, 25, 45);
  }
}

// =====================================================================
//  渲染管线 (240 x 135 16-bit Sprite 双缓冲)
// =====================================================================
void ContraGame::render(LGFX_Sprite& fb) {
  switch (_state) {
    case STATE_TITLE:       renderTitle(fb); break;
    case STATE_STAGE_INTRO: renderIntro(fb); break;
    case STATE_PLAYING:
    case STATE_BOSS_DYING:
      if (_currentStage == 2 || _currentStage == 4) {
        _stage2.render(fb);
      } else if (_currentStage == 3) {
        _stage3.render(fb);
      } else if (_currentStage >= 5) {
        _sideCampaign.render(fb);
      } else {
        renderWorld(fb);
      }
      if (!(_currentStage >= 5 && _sideCampaign.isEnding())) {
        renderHUD(fb);
      }
      break;
    case STATE_PAUSED:
      if (_currentStage == 2 || _currentStage == 4) {
        _stage2.render(fb);
      } else if (_currentStage == 3) {
        _stage3.render(fb);
      } else if (_currentStage >= 5) {
        _sideCampaign.render(fb);
      } else {
        renderWorld(fb);
      }
      renderHUD(fb);
      renderPauseOverlay(fb);
      break;
    case STATE_CALIBRATE:
      renderCalibrateOverlay(fb);
      break;
    case STATE_STAGE_CLEAR:
      renderWorld(fb);
      renderStageClear(fb);
      break;
    case STATE_GAME_OVER:
      renderGameOver(fb);
      break;
  }
}

void ContraGame::renderTitle(LGFX_Sprite& fb) {
  fb.fillScreen(Pal::BLACK);

  // 丛林渐变装饰条
  fb.fillRect(0, 0, SCREEN_W, 48, 0x1004);
  fb.fillRect(0, 46, SCREEN_W, 2, Pal::ENEMY_RED);

  // 复古金属感 CONTRA 标题
  fb.setTextDatum(MC_DATUM);
  fb.setTextSize(2);
  fb.setTextColor(Pal::ORANGE);
  fb.drawString("CONTRA", SCREEN_W / 2 + 1, 18);
  fb.setTextColor(Pal::YELLOW);
  fb.drawString("CONTRA", SCREEN_W / 2, 17);

  fb.setTextSize(1);
  fb.setTextColor(Pal::CYAN);
  fb.drawString("ALL 8 STAGES [STACKCHAN RC]", SCREEN_W / 2, 36);

  // 右侧站立的比尔像素小人
  drawPixelSprite(fb, 198, 60, HERO_STAND_SPR, 14, 22, true, true, false);
  if (_konami30) {
    fb.setTextColor(Pal::YELLOW);
    fb.drawString("30 LIVES!", 203, 90);
  }

  // 分数与菜单列表
  fb.setTextDatum(TL_DATUM);
  fb.setTextColor(Pal::STEEL_HI);
  fb.drawString("HI", 12, 52);
  fb.setTextColor(Pal::WHITE);
  fb.setCursor(28, 52);
  fb.printf("%07lu", static_cast<unsigned long>(_input.settings().highScore));

  char bufStage[32];
  snprintf(bufStage, sizeof(bufStage), "< STAGE %u: %s >",
           _selectedStartStage, stageTitleName(_selectedStartStage));

  const char* items[4] = {
    bufStage,
    _hardMode ? "DIFFICULTY: HARD (2X)" : "DIFFICULTY: NORMAL",
    _konami30 ? "30 LIVES CODE: ON" : "30 LIVES CODE: OFF",
    "JOYSTICK CALIBRATION"
  };

  for (int i = 0; i < 4; ++i) {
    int y = 68 + i * 13;
    if (i == _titleCursor) {
      fb.fillTriangle(12, y + 1, 12, y + 7, 18, y + 4, Pal::ENEMY_RED);
      fb.setTextColor(Pal::YELLOW);
    } else {
      fb.setTextColor(Pal::STEEL_HI);
    }
    fb.drawString(items[i], 24, y);
  }

  // 底部提示栏
  fb.setTextDatum(BC_DATUM);
  if (!_input.isConnected()) {
    fb.setTextColor(Pal::ENEMY_RED);
    fb.drawString("! NO HAT MINI JOYC (0x54) !", SCREEN_W / 2, SCREEN_H - 2);
  } else {
    fb.setTextColor(Pal::GRASS_HI);
    fb.drawString("M5:JUMP/OK  JOY:MOVE  SIDE:PAUSE", SCREEN_W / 2, SCREEN_H - 2);
  }
}

void ContraGame::renderIntro(LGFX_Sprite& fb) {
  fb.fillScreen(Pal::BLACK);
  fb.setTextDatum(MC_DATUM);
  fb.setTextSize(1);
  fb.setTextColor(Pal::WHITE);
  char sbuf[16];
  snprintf(sbuf, sizeof(sbuf), "STAGE %u", _currentStage);
  fb.drawString(sbuf, SCREEN_W / 2, 46);
  fb.setTextSize(2);
  uint16_t nameCol = (_currentStage == 2 || _currentStage == 3 || _currentStage == 5)
                         ? Pal::CYAN
                         : ((_currentStage == 4 || _currentStage == 8) ? Pal::MAGENTA
                                                                       : Pal::GRASS_HI);
  fb.setTextColor(nameCol);
  fb.drawString(stageTitleName(_currentStage), SCREEN_W / 2, 66);

  fb.setTextSize(1);
  fb.setTextColor(Pal::YELLOW);
  fb.setCursor(SCREEN_W / 2 - 42, 92);
  fb.printf("REST: %02d  %s", _lives, _hardMode ? "[HARD]" : "[NORM]");
}

void ContraGame::renderWorld(LGFX_Sprite& fb) {
  int shakeX = (_shakeTimer > 0) ? random(-2, 3) : 0;
  int shakeY = (_shakeTimer > 0) ? random(-2, 3) : 0;
  int cx = static_cast<int>(_camX) + shakeX;

  // 1. 远景丛林夜空与树影 (视差滚动)
  fb.fillRect(0, 0, SCREEN_W, 82, Pal::SKY_DARK);
  fb.fillRect(0, 82, SCREEN_W, SCREEN_H - 82, Pal::BLACK);

  // 远景树冠剪影 (0.4x 视差)
  int bgOffset = (cx * 2 / 5) % 48;
  for (int x = -bgOffset - 48; x < SCREEN_W + 48; x += 48) {
    fb.fillRect(x + 18, 22, 8, 86, 0x0161);
    fb.fillCircle(x + 22, 26, 16, Pal::JUNGLE_BG1);
    fb.fillCircle(x + 8, 34, 12, Pal::JUNGLE_BG2);
    fb.fillCircle(x + 36, 32, 13, Pal::JUNGLE_BG2);
  }

  // 2. 绘制平台、草地、水流、悬崖
  for (int i = 0; i < NUM_PLATFORMS; ++i) {
    const auto& pl = STAGE1_PLATFORMS[i];
    int sx1 = pl.x1 - cx;
    int sx2 = pl.x2 - cx;
    if (sx2 < 0 || sx1 >= SCREEN_W) continue;
    int drawX = max(0, sx1);
    int drawW = min(SCREEN_W, sx2) - drawX;
    if (drawW <= 0) continue;

    int py = pl.y + shakeY;
    if (pl.type == PLAT_SOLID_GROUND) {
      // 草皮 + 泥土岩石纹理
      fb.fillRect(drawX, py, drawW, 3, Pal::GRASS_TOP);
      fb.fillRect(drawX, py + 3, drawW, SCREEN_H - py - 3, Pal::DIRT_DARK);
      for (int tx = (pl.x1 / 16) * 16; tx < pl.x2; tx += 16) {
        int rx = tx - cx;
        if (rx + 16 < 0 || rx >= SCREEN_W) continue;
        fb.drawFastHLine(rx + 2, py + 1, 5, Pal::GRASS_HI);
        fb.fillRect(rx + 3, py + 7, 8, 5, Pal::DIRT_MID);
        fb.fillRect(rx + 9, py + 15, 6, 5, Pal::ROCK_DARK);
      }
    } else if (pl.type == PLAT_ONEWAY) {
      // 丛林树干桥 / 后段钢架平台
      bool isSteel = (pl.x1 >= 1580);
      fb.fillRect(drawX, py, drawW, 4, isSteel ? Pal::STEEL_HI : Pal::GRASS_TOP);
      fb.fillRect(drawX, py + 4, drawW, 3, isSteel ? Pal::STEEL_DARK : Pal::WOOD_DARK);
      for (int tx = (pl.x1 / 12) * 12; tx < pl.x2; tx += 12) {
        int rx = tx - cx;
        if (rx + 12 < 0 || rx >= SCREEN_W) continue;
        fb.drawFastVLine(rx + 4, py + 1, 6, isSteel ? Pal::STEEL_MID : Pal::WOOD_LIGHT);
      }
    } else {
      // 浅水涉水区 (水面在 py - 8)
      int waterTop = py - 8;
      fb.fillRect(drawX, waterTop, drawW, SCREEN_H - waterTop, Pal::WATER_DEEP);
      fb.fillRect(drawX, waterTop, drawW, 2, Pal::WATER_TOP);
      // 流水动态波纹
      int waveShift = (_frame / 5) % 12;
      for (int wx = drawX - waveShift; wx < drawX + drawW; wx += 12) {
        if (wx >= drawX && wx + 5 < drawX + drawW) {
          fb.drawFastHLine(wx, waterTop + 4, 5, Pal::CYAN);
        }
      }
    }
  }

  // 3. 绘制动态爆破木桥
  for (int b = 0; b < 2; ++b) {
    const auto& bd = STAGE1_BRIDGES[b];
    const auto& rt = _bridges[b];
    int by = bd.y + shakeY;
    for (int s = 0; s < bd.numSegments; ++s) {
      if (!rt.segAlive[s]) continue;
      int sx = bd.startX + s * 16 - cx;
      if (sx + 16 < 0 || sx >= SCREEN_W) continue;
      uint16_t topCol = (rt.segFlash[s] > 0 && (_frame & 1)) ? Pal::YELLOW : Pal::WOOD_LIGHT;
      uint16_t botCol = (rt.segFlash[s] > 0) ? Pal::ENEMY_RED : Pal::WOOD_DARK;
      fb.fillRect(sx, by, 15, 4, topCol);
      fb.fillRect(sx + 1, by + 4, 13, 3, botCol);
      fb.drawFastHLine(sx, by - 2, 16, Pal::ROCK_LIGHT);  // 桥索
    }
  }

  // 4. 关底 BOSS 基地大门绘制
  if (_boss.active || _camX > BOSS_WALL_X - SCREEN_W - 20) {
    int wx = BOSS_WALL_X - cx;
    if (wx < SCREEN_W) {
      // 金属基地巨墙
      fb.fillRect(wx, 24 + shakeY, 76, 84, Pal::STEEL_DARK);
      fb.fillRect(wx, 24 + shakeY, 4, 84, Pal::STEEL_MID);
      fb.drawRect(wx + 6, 28 + shakeY, 64, 78, Pal::STEEL_MID);
      // 墙顶平台
      fb.fillRect(wx - 2, 34 + shakeY, 60, 4, Pal::STEEL_HI);

      if (!_boss.defeated) {
        // 墙顶狙击手
        if (_boss.sniperAlive) {
          drawPixelSprite(fb, 2318 - cx - 7, 34 + shakeY - 14,
                          ENEMY_SNIPER_SPR, 14, 18, true, true, false);
        }
        // 左右双联炮台
        auto drawCannon = [&](int worldX, float hp, uint8_t flash) {
          int px = worldX - cx;
          int py = 62 + shakeY;
          if (hp > 0) {
            uint16_t bodyC = (flash > 0) ? Pal::WHITE : Pal::ENEMY_RED;
            fb.fillRoundRect(px - 7, py - 6, 14, 12, 3, bodyC);
            fb.fillRect(px - 12, py - 2, 7, 4, Pal::STEEL_HI);
            fb.fillCircle(px, py, 3, Pal::YELLOW);
          } else {
            fb.fillRoundRect(px - 7, py - 6, 14, 12, 2, Pal::BLACK);
          }
        };
        drawCannon(2296, _boss.leftCannonHp, _boss.leftFlash);
        drawCannon(2326, _boss.rightCannonHp, _boss.rightFlash);

        // 下方脉动核心
        int coreX = 2298 - cx;
        int coreY = 92 + shakeY;
        uint16_t coreCol = (_boss.coreFlash > 0)
                               ? Pal::WHITE
                               : (((_frame / 6) & 1) ? Pal::ENEMY_RED : Pal::ORANGE);
        fb.fillCircle(coreX, coreY, 10, Pal::STEEL_MID);
        fb.fillCircle(coreX, coreY, 7, coreCol);
        fb.fillCircle(coreX - 2, coreY - 2, 2, Pal::YELLOW);
      } else {
        // 被炸毁的焦黑大门洞口
        fb.fillRect(wx + 6, 62 + shakeY, 44, 46, Pal::BLACK);
      }
    }
  }

  // 5. 空中飞囊 & 地面道具徽章
  for (int i = 0; i < MAX_CAPSULES; ++i) {
    if (!_capsules[i].active) continue;
    int px = static_cast<int>(_capsules[i].x) - cx;
    int py = static_cast<int>(_capsules[i].y) + shakeY;
    fb.fillRoundRect(px - 8, py - 5, 16, 10, 4, Pal::ENEMY_RED);
    fb.fillCircle(px, py, 3, ((_frame / 4) & 1) ? Pal::YELLOW : Pal::WHITE);
    fb.drawFastHLine(px - 10, py, 3, Pal::STEEL_HI);
  }

  for (int i = 0; i < MAX_DROPS; ++i) {
    if (!_drops[i].active) continue;
    int px = static_cast<int>(_drops[i].x) - cx;
    int py = static_cast<int>(_drops[i].y) + shakeY;
    uint16_t bg = powerupColor(_drops[i].kind);
    fb.fillRoundRect(px - 7, py - 5, 14, 10, 2, Pal::STEEL_HI);
    fb.fillRect(px - 5, py - 4, 10, 8, bg);
    fb.setTextDatum(MC_DATUM);
    fb.setTextColor(Pal::BLACK);
    char txt[2] = {powerupLetter(_drops[i].kind), 0};
    fb.drawString(txt, px, py);
  }

  // 6. 敌人绘制
  for (int i = 0; i < MAX_ENEMIES; ++i) {
    const auto& e = _enemies[i];
    if (!e.active) continue;
    int ex = static_cast<int>(e.x) - cx;
    int ey = static_cast<int>(e.y) + shakeY;
    bool flash = (e.flashTimer > 0);
    bool flip = (e.dir < 0);

    if (e.kind == ENM_RUNNER) {
      const char* const* spr = ((e.animTick / 7) & 1) ? ENEMY_RUN1_SPR : ENEMY_RUN2_SPR;
      drawPixelSprite(fb, ex - 6, ey - 16, spr, 12, 20, flip, true, flash);
    } else if (e.kind == ENM_SNIPER) {
      drawPixelSprite(fb, ex - 7, ey - 14, ENEMY_SNIPER_SPR, 14, 18, flip, true, flash);
    } else if (e.kind == ENM_WALL_TURRET) {
      fb.fillCircle(ex, ey, 7, Pal::STEEL_MID);
      fb.fillCircle(ex, ey, 5, flash ? Pal::WHITE : Pal::ENEMY_RED);
      float dx = _p.x - e.x;
      float dy = (_p.y - 10.0f) - e.y;
      float ang = atan2f(dy, dx);
      fb.drawLine(ex, ey, ex + static_cast<int>(cosf(ang) * 8),
                  ey + static_cast<int>(sinf(ang) * 8), Pal::YELLOW);
    } else if (e.kind == ENM_PILLBOX) {
      if (e.armored) {
        fb.fillRoundRect(ex - 7, ey - 6, 14, 6, 2, Pal::STEEL_MID);
      } else {
        fb.fillRoundRect(ex - 7, ey - 12, 14, 12, 3, flash ? Pal::WHITE : Pal::ENEMY_RED);
        fb.fillRect(ex - 5, ey - 10, 10, 4, Pal::YELLOW);
      }
    }
  }

  // 7. 主角绘制 (比尔)
  if (!_p.dead && (_p.invulnTimer == 0 || ((_frame / 3) & 1))) {
    int px = static_cast<int>(_p.x) - cx;
    int py = static_cast<int>(_p.y) + shakeY;
    bool flip = (_p.facing < 0);

    if (_p.barrierTimer > 0) {
      uint16_t bCol = ((_frame / 3) & 1) ? Pal::CYAN : Pal::YELLOW;
      fb.drawCircle(px, py - (_p.prone ? 4 : 10), 12, bCol);
    }

    if (_p.duckingWater) {
      // 潜入水中仅露出小气泡/头巾尖
      fb.fillCircle(px, py - 8, 2, Pal::BANDANA);
      fb.drawPixel(px + 2, py - 11, Pal::WHITE);
    } else if (_p.inWater) {
      drawPixelSprite(fb, px - 7, py - 19, HERO_WADE_SPR, 14, 13, flip, true, false);
    } else if (!_p.onGround) {
      // 空中翻滚跳跃 (带 90度简易旋转感)
      drawPixelSprite(fb, px - 6, py - 14, HERO_SPIN_SPR, 12, 12,
                      ((_frame / 3) & 1) ? !flip : flip, true, false);
    } else if (_p.prone) {
      drawPixelSprite(fb, px - 10, py - 7, HERO_PRONE_SPR, 20, 10, flip, true, false);
    } else if (fabsf(_p.vx) > 0.1f) {
      const char* const* spr = ((_p.runAnim / 6) & 1) ? HERO_RUN1_SPR : HERO_RUN2_SPR;
      drawPixelSprite(fb, px - 7, py - 21, spr, 14, 22, flip, true, false);
    } else {
      drawPixelSprite(fb, px - 7, py - 21, HERO_STAND_SPR, 14, 22, flip, true, false);
    }

    // 清晰绘制枪管指向（8方向反馈）
    if (!_p.duckingWater && !_p.prone) {
      int gx = px;
      int gy = _p.inWater ? (py - 12) : (py - 14);
      fb.drawLine(gx, gy, gx + _p.aimX * 8, gy + _p.aimY * 8, Pal::STEEL_HI);
    }
  }

  // 8. 子弹绘制
  for (int i = 0; i < MAX_BULLETS; ++i) {
    const auto& b = _bullets[i];
    if (!b.active) continue;
    int bx = static_cast<int>(b.x) - cx;
    int by = static_cast<int>(b.y) + shakeY;

    if (b.isEnemy) {
      uint16_t ec = ((_frame / 2) & 1) ? Pal::ORANGE : Pal::WHITE;
      fb.fillCircle(bx, by, 2, ec);
    } else {
      switch (b.wpn) {
        case WPN_N:
          fb.fillCircle(bx, by, 1, Pal::WHITE);
          break;
        case WPN_M:
          fb.fillCircle(bx, by, 2, Pal::ORANGE);
          fb.drawPixel(bx, by, Pal::WHITE);
          break;
        case WPN_S:
          fb.fillCircle(bx, by, 3, Pal::ENEMY_RED);
          fb.fillCircle(bx, by, 1, Pal::YELLOW);
          break;
        case WPN_L:
          drawLaserBeam(fb, bx, by, b.vx, b.vy, _frame);
          break;
        case WPN_F:
          fb.fillCircle(bx, by, 3, Pal::ORANGE);
          fb.fillCircle(bx, by, 2, ((_frame & 1) ? Pal::YELLOW : Pal::WHITE));
          break;
      }
    }
  }

  // 9. 爆炸与水花粒子
  for (int i = 0; i < MAX_PARTICLES; ++i) {
    const auto& pt = _particles[i];
    if (!pt.active) continue;
    int px = static_cast<int>(pt.x) - cx;
    int py = static_cast<int>(pt.y) + shakeY;
    fb.fillRect(px, py, pt.size, pt.size, pt.color);
  }
}

void ContraGame::renderHUD(LGFX_Sprite& fb) {
  // 顶部紧凑 HUD
  fb.setTextDatum(TL_DATUM);
  fb.setTextSize(1);

  // 生命图标 (P1 勋章)
  int showLives = min<int>(_lives, 5);
  for (int i = 0; i < showLives; ++i) {
    fb.fillRect(4 + i * 7, 3, 5, 7, Pal::ENEMY_RED);
    fb.drawPixel(5 + i * 7, 4, Pal::YELLOW);
  }
  if (_lives > 5) {
    fb.setTextColor(Pal::YELLOW);
    fb.setCursor(40, 3);
    fb.printf("x%d", _lives);
  }

  // 分数
  fb.setTextColor(Pal::WHITE);
  fb.setCursor(74, 3);
  fb.printf("%07lu", static_cast<unsigned long>(_score));

  // 当前武器与 R 加速标识
  fb.fillRoundRect(132, 2, 22, 10, 2, Pal::STEEL_DARK);
  fb.drawRoundRect(132, 2, 22, 10, 2, Pal::STEEL_HI);
  fb.setTextColor(Pal::YELLOW);
  fb.setCursor(136, 3);
  fb.printf("%s%s", weaponName(_p.weapon), _p.rapid ? "+" : "");

  // Boss 战血条 or 关卡进度条 (第2关由 Stage2Base 绘制 AREA/CORE)
  if (_currentStage == 1) {
    if (_boss.active && !_boss.defeated) {
      fb.setTextColor(Pal::ENEMY_RED);
      fb.drawString("BOSS", 160, 3);
      float maxHp = _hardMode ? 68.0f : 48.0f;
      int barW = static_cast<int>((_boss.coreHp / maxHp) * 48.0f);
      fb.drawRect(188, 3, 50, 7, Pal::WHITE);
      if (barW > 0) fb.fillRect(189, 4, barW, 5, Pal::ENEMY_RED);
    } else {
      int prog = constrain(static_cast<int>((_camX / BOSS_CAM_X) * 52.0f), 0, 52);
      fb.drawRect(182, 4, 54, 5, Pal::STEEL_MID);
      if (prog > 0) fb.fillRect(183, 5, prog, 3, Pal::GRASS_HI);
    }
  }
}

void ContraGame::renderPauseOverlay(LGFX_Sprite& fb) {
  fb.fillRect(28, 14, 184, 108, 0x0841);
  fb.drawRect(28, 14, 184, 108, Pal::YELLOW);
  fb.setTextDatum(TC_DATUM);
  fb.setTextColor(Pal::YELLOW);
  fb.drawString("== PAUSED ==", SCREEN_W / 2, 18);

  const auto& cfg = _input.settings();
  char bufFire[28];
  snprintf(bufFire, sizeof(bufFire), "FIRE: %s",
           cfg.autoFire ? "AUTO (M5=JUMP)" : "MANUAL (B=FIRE)");
  char bufRot[28];
  snprintf(bufRot, sizeof(bufRot), "SCREEN: %s",
           cfg.rotation == 1 ? "JOY LEFT" : "JOY RIGHT");
  char bufAudio[28];
  snprintf(bufAudio, sizeof(bufAudio), "AUDIO: BGM=%s SFX=%s",
           cfg.bgmEnabled ? "ON" : "OFF", cfg.sfxEnabled ? "ON" : "OFF");

  const char* items[7] = {
    "RESUME GAME",
    bufFire,
    "JOYSTICK CALIBRATE",
    bufRot,
    bufAudio,
    "RESTART STAGE",
    "QUIT TO TITLE"
  };

  fb.setTextDatum(TL_DATUM);
  for (int i = 0; i < 7; ++i) {
    int y = 32 + i * 12;
    fb.setTextColor(i == _pauseCursor ? Pal::YELLOW : Pal::STEEL_HI);
    if (i == _pauseCursor) fb.drawString(">", 36, y);
    fb.drawString(items[i], 46, y);
  }
}

void ContraGame::renderCalibrateOverlay(LGFX_Sprite& fb) {
  fb.fillScreen(0x0022);
  fb.drawRect(8, 8, SCREEN_W - 16, SCREEN_H - 16, Pal::CYAN);
  fb.setTextDatum(TC_DATUM);
  fb.setTextColor(Pal::YELLOW);
  fb.drawString("JOYSTICK CALIBRATION", SCREEN_W / 2, 16);

  fb.setTextColor(Pal::WHITE);
  if (_calStage == 0) {
    fb.drawString("STEP 1: RELEASE STICK", SCREEN_W / 2, 46);
    fb.drawString("KEEP CENTER & PRESS [A]", SCREEN_W / 2, 62);
  } else if (_calStage == 1) {
    fb.drawString("STEP 2: HOLD STICK RIGHT ->", SCREEN_W / 2, 46);
    fb.drawString("KEEP HOLDING & PRESS [A]", SCREEN_W / 2, 62);
  } else if (_calStage == 2) {
    fb.drawString("STEP 3: HOLD STICK UP ^", SCREEN_W / 2, 46);
    fb.drawString("KEEP HOLDING & PRESS [A]", SCREEN_W / 2, 62);
  } else {
    fb.setTextColor(Pal::GRASS_HI);
    fb.drawString("CALIBRATION SAVED!", SCREEN_W / 2, 52);
    fb.drawString("PRESS [A] TO CONTINUE", SCREEN_W / 2, 70);
  }

  fb.setTextColor(Pal::STEEL_HI);
  fb.drawString("PRESS [B] TO CANCEL", SCREEN_W / 2, 110);
}

void ContraGame::renderStageClear(LGFX_Sprite& fb) {
  if (_stateTimer < 185) {
    fb.fillRect(26, 28, 188, 78, 0x0841);
    fb.drawRect(26, 28, 188, 78, Pal::GRASS_HI);
    fb.setTextDatum(MC_DATUM);
    fb.setTextColor(Pal::YELLOW);
    fb.drawString("STAGE 1 CLEAR!", SCREEN_W / 2, 44);
    fb.setTextColor(Pal::WHITE);
    fb.setCursor(52, 60);
    fb.printf("SCORE : %07lu", static_cast<unsigned long>(_score));
    fb.setCursor(52, 72);
    fb.printf("KILLS : %u", _kills);
    fb.setTextColor(Pal::CYAN);
    fb.drawString("PRESS [M5] -> STAGE 2!", SCREEN_W / 2, 92);
  }
}

void ContraGame::renderGameOver(LGFX_Sprite& fb) {
  fb.fillScreen(Pal::BLACK);
  fb.setTextDatum(MC_DATUM);
  fb.setTextSize(2);
  fb.setTextColor(Pal::ENEMY_RED);
  fb.drawString("GAME OVER", SCREEN_W / 2, 46);

  fb.setTextSize(1);
  fb.setTextColor(Pal::WHITE);
  fb.setCursor(SCREEN_W / 2 - 48, 76);
  fb.printf("SCORE: %07lu", static_cast<unsigned long>(_score));
  fb.setTextColor(Pal::STEEL_HI);
  fb.drawString("PRESS [A] TO CONTINUE", SCREEN_W / 2, 104);
}
