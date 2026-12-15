#pragma once
#ifdef MARIO_LOGIC_EXPORTS
#define MARIO_API __declspec(dllexport)
#else
#define MARIO_API __declspec(dllimport)
#endif

struct MARIO_API Block {
    float x, y, w, h;
    bool hit = false;
};

struct MARIO_API Enemy {
    float x, y;
    float vx = -80.0f;
    float w = 40.0f, h = 40.0f;
    bool alive = true;
    int type = 0;
    bool shell = false;
};

struct MARIO_API Coin {
    float x, y;
    float w = 20.0f, h = 20.0f;
    bool collected = false;
};

class MARIO_API Mario {
public:
    float x = 100.0f;
    float y = 300.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    bool onGround = false;
    bool dead = false;
    bool won = false;
    bool facingRight = true;
    int score = 0;
    int lives = 3;
    int highScore = 0;
    float timeLeft = 300.0f;

    float animTimer = 0.0f;
    int animFrame = 0;
    bool moving = false;
    bool jumpWasDown = false;

    void Update(float dt, bool left, bool right, bool jump, float worldWidth);
    void UpdateTimer(float dt);
    bool ResolveBlockCollision(Block& b);
    void CheckEnemyCollision(Enemy& e);
    bool CheckCoinCollision(Coin& c);
    bool CheckFlagCollision(float flagX, float flagY, float flagW, float flagH);
    void Reset(bool fullReset = false);
    void LoadHighScore(const char* path = "highscore.txt");
    void SaveHighScore(const char* path = "highscore.txt");
};