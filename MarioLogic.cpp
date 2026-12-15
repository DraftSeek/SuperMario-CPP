#include "MarioLogic.h"
#include <algorithm>
#include <fstream>

void Mario::Reset(bool fullReset) {
    x = 100.0f;
    y = 300.0f;
    vx = 0.0f;
    vy = 0.0f;
    onGround = false;
    dead = false;
    won = false;
    facingRight = true;
    animTimer = 0.0f;
    animFrame = 0;
    moving = false;
    jumpWasDown = false;
    timeLeft = 300.0f;
    if (fullReset) {
        score = 0;
        lives = 3;
    }
}

void Mario::UpdateTimer(float dt) {
    if (dead || won) return;
    timeLeft -= dt;
    if (timeLeft <= 0.0f) {
        timeLeft = 0.0f;
        dead = true;
        lives--;
    }
}

void Mario::LoadHighScore(const char* path) {
    std::ifstream in(path);
    if (in) in >> highScore;
    if (highScore < 0) highScore = 0;
}

void Mario::SaveHighScore(const char* path) {
    if (score > highScore) {
        highScore = score;
        std::ofstream out(path);
        if (out) out << highScore;
    }
}

void Mario::Update(float dt, bool left, bool right, bool jump, float worldWidth) {
    if (dead || won) return;

    const float GRAVITY = 1900.0f;
    const float MOVE_SPEED = 200.0f;
    const float JUMP_SPEED = -1050.0f;

    if (left) { vx = -MOVE_SPEED; facingRight = false; }
    else if (right) { vx = MOVE_SPEED; facingRight = true; }
    else vx = 0.0f;

    moving = (left || right) && onGround;

    if (moving) {
        animTimer += dt;
        if (animTimer >= 0.12f) {
            animTimer = 0.0f;
            animFrame = (animFrame == 1) ? 2 : 1;
        }
    } else {
        animFrame = 0;
        animTimer = 0.0f;
    }

    // 只在按下的那一瞬间起跳：原来按住跳跃键落地就自动连跳
    const bool jumpPressed = jump && !jumpWasDown;
    jumpWasDown = jump;

    if (jumpPressed && onGround) {
        vy = JUMP_SPEED;
        onGround = false;
    }

    if (!jump && vy < 0.0f) {
        vy += 2500.0f * dt;
    }

    vy += GRAVITY * dt;
    x += vx * dt;
    y += vy * dt;

    if (x < 0) x = 0;
    if (x > worldWidth - 40.0f) x = worldWidth - 40.0f;

    if (y >= 460.0f) {
        y = 460.0f;
        vy = 0.0f;
        onGround = true;
    }
}

bool Mario::ResolveBlockCollision(Block& b) {
    const float mw = 40.0f, mh = 40.0f;
    if (x < b.x + b.w && x + mw > b.x &&
        y < b.y + b.h && y + mh > b.y)
    {
        float overlapLeft   = (x + mw) - b.x;
        float overlapRight  = (b.x + b.w) - x;
        float overlapTop    = (y + mh) - b.y;
        float overlapBottom = (b.y + b.h) - y;
        float minOverlap = std::min({overlapLeft, overlapRight, overlapTop, overlapBottom});

        if (minOverlap == overlapTop) {
            y = b.y - mh;
            vy = 0.0f;
            onGround = true;
        }
        else if (minOverlap == overlapBottom) {
            y = b.y + b.h;
            if (vy < 0.0f) {
                vy = 80.0f;
                if (!b.hit) {
                    b.hit = true;
                    return true;
                }
            }
        }
        else if (minOverlap == overlapLeft) {
            x = b.x - mw;
            vx = 0.0f;
        }
        else if (minOverlap == overlapRight) {
            x = b.x + b.w;
            vx = 0.0f;
        }
    }
    return false;
}

void Mario::CheckEnemyCollision(Enemy& e) {
    if (dead || won || !e.alive) return;
    const float mw = 40.0f, mh = 40.0f;

    if (x < e.x + e.w && x + mw > e.x &&
        y < e.y + e.h && y + mh > e.y)
    {
        if (vy > 0.0f && (y + mh) - e.y < 25.0f) {
            if (e.type == 1 && !e.shell) {
                e.shell = true;
                e.vx = 0.0f;
            } else {
                e.alive = false;
            }
            vy = -600.0f;
            score += 1;
        } else {
            dead = true;
            lives--;
        }
    }
}

bool Mario::CheckCoinCollision(Coin& c) {
    if (c.collected || dead || won) return false;
    const float mw = 40.0f, mh = 40.0f;
    if (x < c.x + c.w && x + mw > c.x &&
        y < c.y + c.h && y + mh > c.y)
    {
        c.collected = true;
        score++;
        return true;
    }
    return false;
}

bool Mario::CheckFlagCollision(float flagX, float flagY, float flagW, float flagH) {
    if (won || dead) return false;
    const float mw = 40.0f, mh = 40.0f;
    if (x < flagX + flagW && x + mw > flagX &&
        y < flagY + flagH && y + mh > flagY)
    {
        won = true;
        return true;
    }
    return false;
}