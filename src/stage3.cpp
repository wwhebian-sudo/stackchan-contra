#include "stage3.h"
#include "sprites.h"
#include <cmath>
#include <cstring>

namespace {
constexpr float S3_WORLD_H = 1120.0f;
constexpr float S3_GRAVITY = 0.24f;
constexpr float S3_JUMP_VEL = -4.35f;

constexpr uint8_t S3_SNIPER  = 0;
constexpr uint8_t S3_TURRET  = 1;
constexpr uint8_t S3_BOULDER = 2;
constexpr uint8_t S3_CAPSULE = 3;
constexpr uint8_t S3_DROP    = 4;

uint16_t s3DropColor(PowerupKind k) {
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

char s3DropChar(PowerupKind k) {
  switch (k) {
    case PWR_M: return 'M';
    case PWR_S: return 'S';
    case PWR_L: return 'L';
    case PWR_F: return 'F';
    case PWR_R: return 'R';
    case PWR_B: return 'B';
    default:    return 'S';
  }
}
}  // namespace

Stage3Waterfall::Stage3Waterfall(JoyCInput& input, SoundFX& sound, SharedRunState& shared)
    : _input(input), _sound(sound), _shared(shared) {}

void Stage3Waterfall::addScore(uint32_t pts) {
  _shared.score += pts;
  if (_shared.score > _input.settings().highScore) {
    _input.settings().highScore = _shared.score;
  }
  if (_shared.score >= _shared.nextExtraLifeScore) {
    ++_shared.lives;
    _nextExtraLifeScore:
    _shared.nextExtraLifeScore += 30000;
    _sound.playSfx(SFX_POWERUP);
  }
}

void Stage3Waterfall::spawnExplosion(float x, float y, int count, bool big) {
  for (int i = 0; i < count; ++i) {
    for (int s = 0; s < MAX_PARTS; ++s) {
      if (!_parts[s].active) {
        auto& pt = _parts[s];
        pt.active = true;
        pt.x = x + random(-4, 5);
        pt.y = y + random(-4, 5);
        float a = random(0, 360) * 0.017453f;
        float spd = (big ? 1.8f : 1.1f) * (0.4f + random(0, 10) / 10.0f);
        pt.vx = cosf(a) * spd;
        pt.vy = sinf(a) * spd;
        int c = random(0, 3);
        pt.color = (c == 0) ? Pal::YELLOW : (c == 1 ? Pal::ORANGE : Pal::WHITE);
        pt.life = big ? random(12, 22) : random(8, 15);
        pt.size = big ? random(2, 4) : 2;
        break;
      }
    }
  }
}

void Stage3Waterfall::reset(bool preserveLoadout) {
  _frame = 0;
  _camY = S3_WORLD_H - SCREEN_H;
  _shakeTimer = 0;
  _px = 60;
  _py = 1094;
  _pvx = 0;
  _pvy = 0;
  _facing = 1;
  _aimX = 1;
  _aimY = 0;
  _onGround = true;
  _prone = false;
  _dead = false;
  _invuln = 110;
  _barrier = 0;
  _respawn = 0;
  _fireCd = 0;
  _dropCd = 0;
  _bossActive = false;
  _bossDying = false;
  _stageClear = false;
  _clearTimer = 0;
  _bossDeathTimer = 0;
  _bossMaxHp = _shared.hardMode ? 58.0f : 40.0f;
  _bossHp = _bossMaxHp;
  _leftArmHp = _shared.hardMode ? 14.0f : 10.0f;
  _rightArmHp = _shared.hardMode ? 14.0f : 10.0f;
  _bossFlash = _leftFlash = _rightFlash = 0;
  _bossFireCd = 55;
  _boulderCd = 140;

  if (!preserveLoadout) {
    _shared.weapon = WPN_N;
    _shared.rapid = false;
  }

  memset(_bullets, 0, sizeof(_bullets));
  memset(_enemies, 0, sizeof(_enemies));
  memset(_parts, 0, sizeof(_parts));

  // 生成垂直攀岩交错平台 (每级高差 26~28 px，确保必定可达)
  _numLedges = 0;
  auto addLedge = [&](int16_t x1, int16_t x2, int16_t y, bool moving = false) {
    if (_numLedges >= MAX_LEDGES) return;
    _ledges[_numLedges++] = {x1, x2, y, moving, 1};
  };

  addLedge(0, 240, 1096);  // 起点谷底实心石台
  int curY = 1068;
  int pattern = 0;
  while (curY >= 136) {
    if (pattern == 16 || pattern == 27) {
      addLedge(80, 144, curY, true);  // 左右移动桥梁平台
    } else if (pattern % 4 == 0) {
      addLedge(18, 96, curY);
      addLedge(144, 222, curY);
    } else if (pattern % 4 == 1) {
      addLedge(74, 166, curY);
    } else if (pattern % 4 == 2) {
      addLedge(24, 108, curY);
      addLedge(132, 216, curY);
    } else {
      addLedge(58, 182, curY);
    }
    curY -= 27;
    ++pattern;
  }
  // 衔接平台确保 25px 内稳稳登上山顶 Boss 区
  addLedge(64, 176, 136);
  // Boss 战区平台 (山顶平地 + 左右垫脚高台)
  addLedge(14, 226, 112);
  addLedge(22, 82, 84);
  addLedge(158, 218, 84);

  // 布置悬崖狙击手、炮台与空中飞囊
  int eIdx = 0;
  auto addEnm = [&](uint8_t kind, float x, float y, PowerupKind reward = PWR_S) {
    if (eIdx >= MAX_ENEMIES) return;
    auto& e = _enemies[eIdx++];
    e.active = true;
    e.kind = kind;
    e.x = x;
    e.y = y;
    e.vx = (kind == S3_CAPSULE) ? 1.15f : 0.0f;
    e.vy = 0;
    e.hp = (kind == S3_TURRET) ? (_shared.hardMode ? 6.0f : 4.0f) : 1.0f;
    e.timer = 45 + (eIdx % 4) * 18;
    e.flash = 0;
    e.reward = reward;
  };

  addEnm(S3_CAPSULE, 20, 965, PWR_S);
  addEnm(S3_SNIPER, 180, 1068);
  addEnm(S3_TURRET, 52, 955);
  addEnm(S3_SNIPER, 120, 906);
  addEnm(S3_CAPSULE, 20, 815, PWR_M);
  addEnm(S3_TURRET, 186, 795);
  addEnm(S3_SNIPER, 64, 717);
  addEnm(S3_CAPSULE, 20, 640, PWR_F);
  addEnm(S3_TURRET, 120, 560);
  addEnm(S3_SNIPER, 178, 501);
  addEnm(S3_CAPSULE, 20, 445, PWR_L);
  addEnm(S3_TURRET, 62, 390);
  addEnm(S3_SNIPER, 120, 285);
  addEnm(S3_CAPSULE, 20, 230, PWR_B);
  addEnm(S3_TURRET, 180, 190);
}

float Stage3Waterfall::queryLedgeY(float x, float prevY, float newY, bool allowDrop) const {
  float bestY = 9999.0f;
  for (int i = 0; i < _numLedges; ++i) {
    const auto& l = _ledges[i];
    if (allowDrop && (_bossActive ? l.y <= 92 : l.y < 1090)) continue;
    if (x + 4.0f < l.x1 || x - 4.0f > l.x2) continue;
    float ly = static_cast<float>(l.y);
    if (prevY <= ly + 3.0f && newY >= ly && ly < bestY) {
      bestY = ly;
    }
  }
  return bestY;
}

void Stage3Waterfall::spawnBullet(float x, float y, float vx, float vy,
                                  bool isEnemy, WeaponType wpn, float dmg) {
  for (int i = 0; i < MAX_BULLETS; ++i) {
    if (!_bullets[i].active) {
      auto& b = _bullets[i];
      b.active = true;
      b.isEnemy = isEnemy;
      b.wpn = wpn;
      b.x = x;
      b.y = y;
      b.vx = vx;
      b.vy = vy;
      b.dmg = dmg;
      b.age = 0;
      return;
    }
  }
}

void Stage3Waterfall::firePlayer() {
  int activeCount = 0;
  for (int i = 0; i < MAX_BULLETS; ++i) {
    if (_bullets[i].active && !_bullets[i].isEnemy) ++activeCount;
  }
  int cap = (_shared.weapon == WPN_S) ? 14 : (_shared.weapon == WPN_M ? 8 : 5);
  if (activeCount >= cap) return;

  float mx = _prone ? (_px + _facing * 10.0f) : (_px + _aimX * 8.0f);
  float my = _prone ? (_py - 4.0f) : (_py - 13.0f + _aimY * 8.0f);
  float len = sqrtf(static_cast<float>(_aimX * _aimX + _aimY * _aimY));
  if (len < 0.1f) len = 1.0f;
  float ux = _aimX / len;
  float uy = _aimY / len;
  float rm = _shared.rapid ? 1.28f : 1.0f;

  switch (_shared.weapon) {
    case WPN_N:
      spawnBullet(mx, my, ux * 4.2f * rm, uy * 4.2f * rm, false, WPN_N, 1.0f);
      _fireCd = _shared.rapid ? 7 : 11;
      break;
    case WPN_M:
      spawnBullet(mx, my, ux * 5.0f * rm, uy * 5.0f * rm, false, WPN_M, 1.8f);
      _fireCd = _shared.rapid ? 4 : 7;
      break;
    case WPN_S: {
      float ba = atan2f(uy, ux);
      const float off[5] = {-0.38f, -0.19f, 0.0f, 0.19f, 0.38f};
      for (int k = 0; k < 5; ++k) {
        float a = ba + off[k];
        spawnBullet(mx, my, cosf(a) * 4.3f * rm, sinf(a) * 4.3f * rm, false, WPN_S, 1.4f);
      }
      _fireCd = _shared.rapid ? 8 : 13;
      break;
    }
    case WPN_L:
      spawnBullet(mx, my, ux * 6.8f * rm, uy * 6.8f * rm, false, WPN_L, 3.0f);
      _fireCd = _shared.rapid ? 7 : 11;
      break;
    case WPN_F:
      spawnBullet(mx, my, ux * 3.5f * rm, uy * 3.5f * rm, false, WPN_F, 2.8f);
      _fireCd = _shared.rapid ? 8 : 12;
      break;
  }
  if (!_input.settings().autoFire) _sound.playSfx(SFX_FIRE_N);
}

void Stage3Waterfall::killPlayer() {
  if (_dead || _invuln > 0 || _barrier > 0) return;
  _dead = true;
  _respawn = 80;
  _shakeTimer = 10;
  spawnExplosion(_px, _py - 10.0f, 16, true);
  _sound.playSfx(SFX_DEATH);
}

void Stage3Waterfall::update(const InputState& in, bool& outStageClear, bool& outGameOver) {
  outStageClear = false;
  outGameOver = false;
  ++_frame;
  if (_shakeTimer > 0) --_shakeTimer;

  for (int i = 0; i < MAX_PARTS; ++i) {
    if (!_parts[i].active) continue;
    _parts[i].x += _parts[i].vx;
    _parts[i].y += _parts[i].vy;
    if (_parts[i].life > 0) --_parts[i].life;
    if (_parts[i].life == 0) _parts[i].active = false;
  }

  if (_bossDying) {
    if ((_bossDeathTimer % 8) == 0) {
      spawnExplosion(random(68, 172), random(16, 62), 14, true);
      _shakeTimer = 6;
    }
    if (_bossDeathTimer > 0) --_bossDeathTimer;
    if (_bossDeathTimer == 0) {
      _bossDying = false;
      _stageClear = true;
      _clearTimer = 220;
      _sound.playBgm(BGM_CLEAR, false);
    }
    return;
  }

  if (_stageClear) {
    if (_clearTimer > 0) --_clearTimer;
    if ((_clearTimer < 160 && (in.btnAPressed || in.joyBtnPressed)) || _clearTimer == 0) {
      outStageClear = true;
    }
    return;
  }

  // 移动平台推进
  for (int i = 0; i < _numLedges; ++i) {
    auto& l = _ledges[i];
    if (!l.moving) continue;
    l.x1 += l.dir;
    l.x2 += l.dir;
    if (l.x1 < 18) l.dir = 1;
    if (l.x2 > 222) l.dir = -1;
    if (_onGround && fabsf(_py - l.y) < 1.5f && _px >= l.x1 - 4 && _px <= l.x2 + 4) {
      _px += l.dir;
    }
  }

  // 1. 玩家更新
  if (_dead) {
    if (_respawn > 0) --_respawn;
    if (_respawn == 0) {
      --_shared.lives;
      if (_shared.lives <= 0) {
        outGameOver = true;
        return;
      }
      _dead = false;
      _invuln = 140;
      _barrier = 0;
      _shared.weapon = WPN_N;
      _shared.rapid = false;
      // 寻找当前屏幕中安全可见的最高平台重生
      float safeX = 120.0f, safeY = _camY + 60.0f;
      for (int i = 0; i < _numLedges; ++i) {
        if (_ledges[i].y >= _camY + 35 && _ledges[i].y <= _camY + 115) {
          safeX = (_ledges[i].x1 + _ledges[i].x2) * 0.5f;
          safeY = static_cast<float>(_ledges[i].y);
          break;
        }
      }
      _px = safeX;
      _py = safeY - 12.0f;
      _pvx = 0;
      _pvy = 0;
    }
  } else {
    if (_invuln > 0) --_invuln;
    if (_barrier > 0) --_barrier;
    if (_fireCd > 0) --_fireCd;
    if (_dropCd > 0) --_dropCd;

    if (in.dirX != 0) _facing = in.dirX;
    _prone = (_onGround && in.dirX == 0 && in.dirY > 0);
    if (_prone) {
      _aimX = _facing;
      _aimY = 0;
    } else if (in.dirX == 0 && in.dirY < 0) {
      _aimX = 0;
      _aimY = -1;
    } else if (in.dirX == 0 && in.dirY > 0 && !_onGround) {
      _aimX = 0;
      _aimY = 1;
    } else if (in.dirX != 0 && in.dirY != 0) {
      _aimX = in.dirX;
      _aimY = in.dirY;
    } else {
      _aimX = _facing;
      _aimY = 0;
    }

    _pvx = _prone ? 0.0f : (in.dirX * 1.7f);
    if (_pvx != 0 && _onGround) ++_runAnim;

    if (in.jumpPressed && _onGround) {
      if (in.dirY > 0 && (_bossActive ? _py < 108.0f : _py < 1090.0f)) {
        _dropCd = 14;
        _onGround = false;
        _py += 2.0f;
        _pvy = 1.0f;
      } else {
        _pvy = S3_JUMP_VEL;
        _onGround = false;
        _prone = false;
        _sound.playSfx(SFX_JUMP);
      }
    }

    float prevY = _py;
    _pvy += S3_GRAVITY;
    if (_pvy > 4.5f) _pvy = 4.5f;
    _px += _pvx;
    _py += _pvy;
    if (_px < 10.0f) _px = 10.0f;
    if (_px > SCREEN_W - 10.0f) _px = SCREEN_W - 10.0f;

    float ly = queryLedgeY(_px, prevY, _py, _dropCd > 0);
    if (ly < 9000.0f && _pvy >= 0.0f) {
      _py = ly;
      _pvy = 0;
      _onGround = true;
    } else {
      _onGround = false;
    }

    // 掉出屏幕底部死亡
    if (_py > _camY + SCREEN_H + 14.0f) {
      _invuln = 0;
      _barrier = 0;
      killPlayer();
    } else {
      // 相机单向向上滚动，登上山顶 (py <= 116) 自动平滑锁定 Boss 战区 (camY = 0)
      if (!_bossActive) {
        float targetCamY = _py - 76.0f;
        if (targetCamY < _camY) _camY = targetCamY;
        if (_py <= 116.0f || _camY <= 0.0f) {
          _bossActive = true;
          _sound.playBgm(BGM_BOSS, true);
        }
      }
      if (_bossActive && _camY > 0.0f) {
        _camY -= 1.5f;
        if (_camY < 0.0f) _camY = 0.0f;
      }

      bool wantFire = _input.settings().autoFire || in.fireHeld || in.firePressed;
      if (wantFire && ((in.firePressed && _fireCd <= 2) || _fireCd == 0)) {
        firePlayer();
      }
    }
  }

  // 2. 落石刷新 (未进入 Boss 战前定期从顶端掉落)
  if (!_bossActive) {
    if (_boulderCd > 0) --_boulderCd;
    if (_boulderCd == 0) {
      _boulderCd = _shared.hardMode ? random(95, 145) : random(135, 195);
      for (int i = 0; i < MAX_ENEMIES; ++i) {
        if (!_enemies[i].active) {
          auto& e = _enemies[i];
          e.active = true;
          e.kind = S3_BOULDER;
          e.x = static_cast<float>(random(28, 212));
          e.y = _camY - 6.0f;
          e.vx = 0;
          e.vy = _shared.hardMode ? 1.85f : 1.45f;
          e.hp = 99.0f;
          e.flash = 0;
          break;
        }
      }
    }
  }

  // 3. 敌人与飞囊更新
  for (int i = 0; i < MAX_ENEMIES; ++i) {
    auto& e = _enemies[i];
    if (!e.active) continue;
    if (e.flash > 0) --e.flash;

    if (e.y > _camY + SCREEN_H + 20.0f) {
      e.active = false;
      continue;
    }
    if (e.y < _camY - 24.0f && e.kind != S3_BOULDER) continue;

    if (e.kind == S3_CAPSULE) {
      e.x += e.vx;
      e.y += sinf(_frame * 0.15f) * 0.4f;
      if (e.x > SCREEN_W + 16) e.active = false;
    } else if (e.kind == S3_DROP) {
      float prevY = e.y;
      e.vy += 0.11f;
      if (e.vy > 2.0f) e.vy = 2.0f;
      e.y += e.vy;
      float ly = queryLedgeY(e.x, prevY, e.y + 5.0f, false);
      if (ly < 9000.0f && e.vy >= 0.0f) {
        e.y = ly - 5.0f;
        e.vy = 0;
      }
      if (!_dead && fabsf(_px - e.x) < 13.0f && fabsf((_py - 10.0f) - e.y) < 13.0f) {
        switch (e.reward) {
          case PWR_M: _shared.weapon = WPN_M; break;
          case PWR_S: _shared.weapon = WPN_S; break;
          case PWR_L: _shared.weapon = WPN_L; break;
          case PWR_F: _shared.weapon = WPN_F; break;
          case PWR_R: _shared.rapid = true; break;
          case PWR_B: _barrier = 720; break;
        }
        e.active = false;
        addScore(1000);
        _sound.playSfx(SFX_POWERUP);
      }
    } else if (e.kind == S3_BOULDER) {
      e.y += e.vy;
      if (!_dead && fabsf(_px - e.x) < 10.0f && fabsf((_py - 10.0f) - e.y) < 11.0f) {
        if (_barrier > 0) {
          e.active = false;
          spawnExplosion(e.x, e.y, 8, false);
        } else {
          killPlayer();
        }
      }
    } else {  // SNIPER / TURRET
      if (e.timer > 0) --e.timer;
      if (e.timer == 0) {
        float dx = _px - e.x;
        float dy = (_py - 10.0f) - (e.y - 6.0f);
        float len = sqrtf(dx * dx + dy * dy);
        if (len > 1.0f) {
          float spd = _shared.hardMode ? 1.85f : 1.45f;
          spawnBullet(e.x, e.y - 6.0f, dx / len * spd, dy / len * spd, true, WPN_N, 1.0f);
        }
        e.timer = _shared.hardMode ? 80 : 115;
      }
    }
  }

  // 4. Boss 更新 (瀑布顶端双臂异形机械巨兽)
  if (_bossActive && !_bossDying) {
    if (_bossFlash > 0) --_bossFlash;
    if (_leftFlash > 0) --_leftFlash;
    if (_rightFlash > 0) --_rightFlash;

    if (_bossFireCd > 0) --_bossFireCd;
    if (_bossFireCd == 0) {
      float spd = _shared.hardMode ? 1.9f : 1.5f;
      for (int k = -1; k <= 1; ++k) {
        float ang = 1.5708f + k * 0.36f;
        spawnBullet(120, 42, cosf(ang) * spd, sinf(ang) * spd, true, WPN_N, 1.0f);
      }
      if (_leftArmHp > 0) {
        float dx = _px - 76.0f, dy = (_py - 10.0f) - 48.0f;
        float len = sqrtf(dx * dx + dy * dy);
        if (len > 1) spawnBullet(76, 48, dx / len * spd, dy / len * spd, true, WPN_N, 1.0f);
      }
      if (_rightArmHp > 0) {
        float dx = _px - 164.0f, dy = (_py - 10.0f) - 48.0f;
        float len = sqrtf(dx * dx + dy * dy);
        if (len > 1) spawnBullet(164, 48, dx / len * spd, dy / len * spd, true, WPN_N, 1.0f);
      }
      _bossFireCd = _shared.hardMode ? 58 : 82;
    }
  }

  // 5. 子弹推进与命中检测
  for (int i = 0; i < MAX_BULLETS; ++i) {
    auto& b = _bullets[i];
    if (!b.active) continue;
    ++b.age;
    b.x += b.vx;
    b.y += b.vy;
    if (!b.isEnemy && b.wpn == WPN_F) {
      b.x += sinf(b.age * 0.65f) * 1.2f;
    }
    if (b.x < -10 || b.x > SCREEN_W + 10 ||
        b.y < _camY - 12 || b.y > _camY + SCREEN_H + 12) {
      b.active = false;
      continue;
    }

    if (b.isEnemy) {
      if (!_dead && _invuln == 0 && _barrier == 0) {
        float topY = _py - (_prone ? 8.0f : 18.0f);
        if (fabsf(b.x - _px) < 5.0f && b.y >= topY && b.y <= _py - 1.0f) {
          b.active = false;
          killPlayer();
        }
      }
      continue;
    }

    // 玩家子弹命中普通敌/飞囊
    for (int eIdx = 0; eIdx < MAX_ENEMIES; ++eIdx) {
      auto& e = _enemies[eIdx];
      if (!e.active || e.kind == S3_DROP) continue;
      float ey = (e.kind == S3_SNIPER) ? (e.y - 8.0f) : e.y;
      if (fabsf(b.x - e.x) < 10.0f && fabsf(b.y - ey) < 10.0f) {
        if (e.kind == S3_BOULDER) {
          b.active = false;
          _sound.playSfx(SFX_HIT);
          break;
        }
        if (e.kind == S3_CAPSULE) {
          e.kind = S3_DROP;
          e.vx = 0;
          e.vy = -1.6f;
          if (b.wpn != WPN_L) b.active = false;
          spawnExplosion(e.x, ey, 8, false);
          _sound.playSfx(SFX_EXPLODE);
          addScore(300);
          break;
        }
        e.hp -= b.dmg;
        e.flash = 4;
        if (b.wpn != WPN_L) b.active = false;
        if (e.hp <= 0) {
          e.active = false;
          ++_shared.kills;
          addScore(300);
          spawnExplosion(e.x, ey, 10, true);
          _sound.playSfx(SFX_EXPLODE);
        } else {
          _sound.playSfx(SFX_HIT);
        }
        break;
      }
    }
    if (!b.active) continue;

    // 玩家子弹命中 Boss 主口与双臂
    if (_bossActive && !_bossDying) {
      if (_leftArmHp > 0 && fabsf(b.x - 76.0f) < 12.0f && fabsf(b.y - 46.0f) < 12.0f) {
        _leftArmHp -= b.dmg;
        _leftFlash = 4;
        b.active = false;
        if (_leftArmHp <= 0) {
          addScore(1000);
          spawnExplosion(76, 46, 14, true);
          _sound.playSfx(SFX_EXPLODE);
        } else {
          _sound.playSfx(SFX_HIT);
        }
        continue;
      }
      if (_rightArmHp > 0 && fabsf(b.x - 164.0f) < 12.0f && fabsf(b.y - 46.0f) < 12.0f) {
        _rightArmHp -= b.dmg;
        _rightFlash = 4;
        b.active = false;
        if (_rightArmHp <= 0) {
          addScore(1000);
          spawnExplosion(164, 46, 14, true);
          _sound.playSfx(SFX_EXPLODE);
        } else {
          _sound.playSfx(SFX_HIT);
        }
        continue;
      }
      if (fabsf(b.x - 120.0f) < 18.0f && fabsf(b.y - 36.0f) < 16.0f) {
        _bossHp -= b.dmg;
        _bossFlash = 4;
        b.active = false;
        if (_bossHp <= 0.0f) {
          _bossHp = 0.0f;
          _bossDying = true;
          _bossDeathTimer = 120;
          addScore(12000);
          for (int k = 0; k < MAX_BULLETS; ++k) {
            if (_bullets[k].isEnemy) _bullets[k].active = false;
          }
          _sound.playBgm(BGM_STOP);
          _sound.playSfx(SFX_BOSS_BOOM);
        } else {
          _sound.playSfx(SFX_HIT);
        }
      }
    }
  }
}

void Stage3Waterfall::updateLED(uint32_t frame) {
  if (_dead) {
    _input.setLED(((frame / 4) & 1) ? 90 : 0, 0, 0);
  } else if (_barrier > 0) {
    uint8_t ph = (frame * 12) % 255;
    _input.setLED((ph < 85) ? 60 : 10, (ph >= 85 && ph < 170) ? 60 : 10,
                  (ph >= 170) ? 70 : 10);
  } else {
    _input.setLED(0, 45, 75);
  }
}

void Stage3Waterfall::render(LGFX_Sprite& fb) {
  int sxOff = (_shakeTimer > 0) ? random(-2, 3) : 0;
  int syOff = (_shakeTimer > 0) ? random(-2, 3) : 0;
  int cy = static_cast<int>(_camY) + syOff;

  // 1. 瀑布背景（深蓝岩壁 + 动态下泻白色瀑布水流）
  fb.fillScreen(0x0023);
  fb.fillRect(0, 0, 22, SCREEN_H, Pal::ROCK_DARK);
  fb.fillRect(SCREEN_W - 22, 0, 22, SCREEN_H, Pal::ROCK_DARK);

  int fallShift = (_frame * 3) % 24;
  for (int x = 36; x <= 196; x += 64) {
    fb.fillRect(x, 0, 22, SCREEN_H, Pal::WATER_DEEP);
    for (int y = -24 + fallShift; y < SCREEN_H; y += 24) {
      fb.drawFastVLine(x + 5, y, 12, Pal::WATER_TOP);
      fb.drawFastVLine(x + 14, y + 6, 10, Pal::CYAN);
    }
  }

  // 2. 攀岩平台
  for (int i = 0; i < _numLedges; ++i) {
    const auto& l = _ledges[i];
    int sy = l.y - cy;
    if (sy < -8 || sy > SCREEN_H + 8) continue;
    uint16_t topCol = l.moving ? Pal::STEEL_HI : Pal::GRASS_TOP;
    uint16_t botCol = l.moving ? Pal::ORANGE : Pal::ROCK_DARK;
    fb.fillRect(l.x1 + sxOff, sy, l.x2 - l.x1, 3, topCol);
    fb.fillRect(l.x1 + sxOff, sy + 3, l.x2 - l.x1, 4, botCol);
  }

  // 3. Boss 异形触手巨兽
  if (_bossActive || cy < 95) {
    int by = 36 - cy;
    if (!_bossDying && !_stageClear) {
      // 主体甲壳与口器
      fb.fillRoundRect(96 + sxOff, by - 20, 48, 34, 8, Pal::ROCK_DARK);
      fb.drawRoundRect(96 + sxOff, by - 20, 48, 34, 8, Pal::STEEL_HI);
      uint16_t coreCol = (_bossFlash > 0) ? Pal::WHITE
                                          : (((_frame / 5) & 1) ? Pal::ENEMY_RED : Pal::ORANGE);
      fb.fillCircle(120 + sxOff, by, 10, coreCol);
      fb.fillCircle(117 + sxOff, by - 2, 3, Pal::YELLOW);

      // 左右摆动机械触手臂
      auto drawArm = [&](int ax, float hp, uint8_t flash, int side) {
        if (hp <= 0) return;
        int wave = static_cast<int>(sinf(_frame * 0.12f + side) * 4.0f);
        fb.drawLine(120 + side * 20, by - 4, ax + sxOff, by + 10 + wave, Pal::STEEL_MID);
        fb.fillCircle(ax + sxOff, by + 10 + wave, 8, (flash > 0) ? Pal::WHITE : Pal::ENEMY_RED);
        fb.fillCircle(ax + sxOff, by + 10 + wave, 3, Pal::YELLOW);
      };
      drawArm(76, _leftArmHp, _leftFlash, -1);
      drawArm(164, _rightArmHp, _rightFlash, 1);
    }
  }

  // 4. 敌人与道具
  for (int i = 0; i < MAX_ENEMIES; ++i) {
    const auto& e = _enemies[i];
    if (!e.active) continue;
    int ex = static_cast<int>(e.x) + sxOff;
    int ey = static_cast<int>(e.y) - cy;
    if (ey < -18 || ey > SCREEN_H + 18) continue;

    if (e.kind == S3_SNIPER) {
      drawPixelSprite(fb, ex - 7, ey - 14, ENEMY_SNIPER_SPR, 14, 18,
                      (_px < e.x), true, e.flash > 0);
    } else if (e.kind == S3_TURRET) {
      fb.fillCircle(ex, ey, 7, Pal::STEEL_MID);
      fb.fillCircle(ex, ey, 5, (e.flash > 0) ? Pal::WHITE : Pal::ENEMY_RED);
      fb.fillCircle(ex, ey, 2, Pal::YELLOW);
    } else if (e.kind == S3_BOULDER) {
      fb.fillCircle(ex, ey, 6, Pal::DIRT_MID);
      fb.drawCircle(ex, ey, 6, Pal::ROCK_LIGHT);
      fb.fillCircle(ex - 2, ey - 2, 2, Pal::ORANGE);
    } else if (e.kind == S3_CAPSULE) {
      fb.fillRoundRect(ex - 8, ey - 5, 16, 10, 4, Pal::ENEMY_RED);
      fb.fillCircle(ex, ey, 3, ((_frame / 4) & 1) ? Pal::YELLOW : Pal::WHITE);
    } else if (e.kind == S3_DROP) {
      fb.fillRoundRect(ex - 6, ey - 5, 12, 10, 2, Pal::STEEL_HI);
      fb.fillRect(ex - 5, ey - 4, 10, 8, s3DropColor(e.reward));
      fb.setTextDatum(MC_DATUM);
      fb.setTextColor(Pal::BLACK);
      char txt[2] = {s3DropChar(e.reward), 0};
      fb.drawString(txt, ex, ey);
    }
  }

  // 5. 玩家绘制
  if (!_dead && (_invuln == 0 || ((_frame / 3) & 1))) {
    int px = static_cast<int>(_px) + sxOff;
    int py = static_cast<int>(_py) - cy;
    bool flip = (_facing < 0);

    if (_barrier > 0) {
      fb.drawCircle(px, py - (_prone ? 4 : 10), 12,
                    ((_frame / 3) & 1) ? Pal::CYAN : Pal::YELLOW);
    }
    if (!_onGround) {
      drawPixelSprite(fb, px - 6, py - 14, HERO_SPIN_SPR, 12, 12,
                      ((_frame / 3) & 1) ? !flip : flip, true, false);
    } else if (_prone) {
      drawPixelSprite(fb, px - 10, py - 7, HERO_PRONE_SPR, 20, 10, flip, true, false);
    } else if (fabsf(_pvx) > 0.1f) {
      const char* const* spr = ((_runAnim / 6) & 1) ? HERO_RUN1_SPR : HERO_RUN2_SPR;
      drawPixelSprite(fb, px - 7, py - 21, spr, 14, 22, flip, true, false);
    } else {
      drawPixelSprite(fb, px - 7, py - 21, HERO_STAND_SPR, 14, 22, flip, true, false);
    }
    if (!_prone) {
      fb.drawLine(px, py - 14, px + _aimX * 8, py - 14 + _aimY * 8, Pal::STEEL_HI);
    }
  }

  // 6. 子弹与粒子
  for (int i = 0; i < MAX_BULLETS; ++i) {
    const auto& b = _bullets[i];
    if (!b.active) continue;
    int bx = static_cast<int>(b.x) + sxOff;
    int by = static_cast<int>(b.y) - cy;
    if (b.isEnemy) {
      fb.fillCircle(bx, by, 2, ((_frame / 2) & 1) ? Pal::ORANGE : Pal::WHITE);
    } else if (b.wpn == WPN_L) {
      drawLaserBeam(fb, bx, by, b.vx, b.vy, _frame);
    } else {
      uint16_t bc = Pal::WHITE;
      int r = 1;
      if (b.wpn == WPN_M) { bc = Pal::ORANGE; r = 2; }
      else if (b.wpn == WPN_S) { bc = Pal::ENEMY_RED; r = 3; }
      else if (b.wpn == WPN_F) { bc = Pal::YELLOW; r = 3; }
      fb.fillCircle(bx, by, r, bc);
    }
  }

  for (int i = 0; i < MAX_PARTS; ++i) {
    if (!_parts[i].active) continue;
    fb.fillRect(static_cast<int>(_parts[i].x), static_cast<int>(_parts[i].y) - cy,
                _parts[i].size, _parts[i].size, _parts[i].color);
  }

  // 7. 攀岩进度或 Boss 血条
  if (_bossActive && !_bossDying && !_stageClear) {
    fb.setTextDatum(TL_DATUM);
    fb.setTextColor(Pal::ENEMY_RED);
    fb.drawString("BOSS", 160, 3);
    int barW = static_cast<int>((_bossHp / _bossMaxHp) * 48.0f);
    fb.drawRect(188, 3, 50, 7, Pal::WHITE);
    if (barW > 0) fb.fillRect(189, 4, barW, 5, Pal::ENEMY_RED);
  } else if (!_bossActive) {
    int prog = constrain(static_cast<int>(((S3_WORLD_H - SCREEN_H - _camY) /
                                           (S3_WORLD_H - SCREEN_H)) * 52.0f), 0, 52);
    fb.drawRect(182, 4, 54, 5, Pal::STEEL_MID);
    if (prog > 0) fb.fillRect(183, 5, prog, 3, Pal::CYAN);
  }

  // 8. 通关框
  if (_stageClear && _clearTimer < 185) {
    fb.fillRect(22, 26, 196, 82, 0x0841);
    fb.drawRect(22, 26, 196, 82, Pal::CYAN);
    fb.setTextDatum(MC_DATUM);
    fb.setTextColor(Pal::YELLOW);
    fb.drawString("STAGE 3 WATERFALL CLEAR!", SCREEN_W / 2, 42);
    fb.setTextColor(Pal::WHITE);
    fb.setCursor(52, 58);
    fb.printf("SCORE : %07lu", static_cast<unsigned long>(_shared.score));
    fb.setCursor(52, 70);
    fb.printf("KILLS : %u", _shared.kills);
    fb.setTextColor(Pal::GRASS_HI);
    fb.drawString("PRESS [M5] -> STAGE 4!", SCREEN_W / 2, 92);
  }
}
