#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3_image/SDL_image.h>
#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>
#include "MarioLogic.h"

#pragma comment(lib, "winmm.lib")
namespace fs = std::filesystem;

// ------------------------------------------------------------ 资源查找
// 以前只从当前工作目录找素材，从 VS Code 里直接跑 exe 就全是色块；
// 现在优先从 exe 所在目录（以及其下 Sounds/assets/Sprites）找，再退回当前目录。
static std::string g_exeDir;

static const std::string& ExeDir() {
    if (g_exeDir.empty()) {
        const char* base = SDL_GetBasePath();
        g_exeDir = base ? base : ".";
        if (base) SDL_free(const_cast<char*>(base));
    }
    return g_exeDir;
}

static std::string ToLower(std::string s) {
    for (auto& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

static std::vector<std::string> SearchDirs() {
    const std::string exe = ExeDir();
    std::vector<std::string> dirs = {
        exe,
        (fs::path(exe) / "Sounds").string(),
        (fs::path(exe) / "assets").string(),
        (fs::path(exe) / "assets" / "Sounds").string(),
        (fs::path(exe) / "Sprites").string(),
        ".",
        "Sounds",
        "assets",
        (fs::path("assets") / "Sounds").string(),
        "Sprites",
    };
    return dirs;
}

// 按候选名（不带扩展名）依次尝试，找不到返回空串
static std::string FindAsset(std::initializer_list<const char*> names) {
    const char* exts[] = { ".png", ".bmp", ".jpg", "" };
    for (const char* name : names) {
        for (const auto& dir : SearchDirs()) {
            for (const char* ext : exts) {
                std::error_code ec;
                fs::path p = fs::path(dir) / (std::string(name) + ext);
                if (fs::is_regular_file(p, ec)) return p.string();
            }
        }
    }
    return "";
}

// 按前缀找音频，exts 决定优先级（音乐先 mp3 后 wav，音效只用 wav）
static std::vector<std::string> FindSounds(const std::string& prefix,
                                           const std::vector<std::string>& exts) {
    std::vector<std::string> found;
    const std::string pre = ToLower(prefix);
    for (const auto& ext : exts) {
        for (const auto& dir : SearchDirs()) {
            std::error_code ec;
            if (!fs::is_directory(dir, ec)) continue;
            std::vector<std::string> hits;
            for (const auto& entry : fs::directory_iterator(dir, ec)) {
                if (ec || !entry.is_regular_file()) continue;
                const std::string lower = ToLower(entry.path().filename().string());
                if (lower.size() <= ext.size()) continue;
                if (lower.rfind(pre, 0) != 0) continue;
                if (lower.compare(lower.size() - ext.size(), ext.size(), ext) != 0) continue;
                hits.push_back(entry.path().string());
            }
            std::sort(hits.begin(), hits.end());
            found.insert(found.end(), hits.begin(), hits.end());
        }
    }
    return found;
}

static SDL_Texture* LoadTex(SDL_Renderer* r, const std::string& path) {
    if (path.empty()) return nullptr;
    SDL_Texture* t = IMG_LoadTexture(r, path.c_str());
    if (!t) {
        std::cerr << "贴图加载失败 " << path << " : " << SDL_GetError() << std::endl;
        return nullptr;
    }
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);  // 像素素材别用线性过滤，不然糊
    return t;
}

// 等比缩放进目标框，避免大图被压扁
static void DrawSprite(SDL_Renderer* r, SDL_Texture* t, const SDL_FRect& box,
                       SDL_FlipMode flip = SDL_FLIP_NONE, const SDL_FRect* src = nullptr) {
    if (!t) return;
    SDL_FRect dst = box;
    float tw = 0.0f, th = 0.0f;
    SDL_GetTextureSize(t, &tw, &th);
    if (src) { tw = src->w; th = src->h; }
    if (tw > 0.0f && th > 0.0f) {
        const float scale = std::min(box.w / tw, box.h / th);
        dst.w = tw * scale;
        dst.h = th * scale;
        dst.x = box.x + (box.w - dst.w) * 0.5f;
        dst.y = box.y + (box.h - dst.h) * 0.5f;
    }
    SDL_RenderTextureRotated(r, t, src, &dst, 0.0, NULL, flip);
}

// ------------------------------------------------------------ 音频
// 原来 BGM 和音效都走 PlaySound，而 PlaySound 是单通道：放一次跳跃音效，
// 背景音乐就被顶掉了，而且再也回不来。这里把 BGM 换成 MCI（可同时播放、支持 mp3 循环），
// 音效继续用 PlaySound。
static const char* kBgmAlias = "mario_bgm";
static bool  g_bgmOpen = false;
static bool  g_bgmWantLoop = false;
static bool  g_bgmNativeLoop = false;
static float g_bgmPollTimer = 0.0f;

static bool Mci(const std::string& cmd, char* buf = nullptr, int len = 0) {
    return mciSendStringA(cmd.c_str(), buf, len, NULL) == 0;
}

static void CloseBgm() {
    if (!g_bgmOpen) return;
    Mci(std::string("close ") + kBgmAlias);
    g_bgmOpen = false;
    g_bgmNativeLoop = false;
}

static void StopBgm() {
    CloseBgm();
}

static bool OpenBgm(const std::string& file) {
    CloseBgm();
    const std::string lower = ToLower(file);
    const bool isMp3 = lower.size() > 4 && lower.compare(lower.size() - 4, 4, ".mp3") == 0;
    const std::string alias = std::string(" alias ") + kBgmAlias;
    const std::string typed = "open \"" + file + "\" type " + (isMp3 ? "mpegvideo" : "waveaudio") + alias;
    if (!Mci(typed) && !Mci("open \"" + file + "\"" + alias)) return false;
    g_bgmOpen = true;
    return true;
}

static bool PlayBgmFile(const std::string& file, bool loop) {
    if (!OpenBgm(file)) return false;
    g_bgmWantLoop = loop;
    if (Mci(std::string("play ") + kBgmAlias + " repeat")) {
        g_bgmNativeLoop = true;   // mp3(mpegvideo) 支持 repeat，无缝循环
    } else {
        g_bgmNativeLoop = false;  // wav(waveaudio) 不支持 repeat，靠 UpdateBgm 轮询续播
        Mci(std::string("play ") + kBgmAlias);
    }
    g_bgmPollTimer = 0.0f;
    return true;
}

static void PlayBgm(const std::string& prefix, bool loop = true) {
    const auto files = FindSounds(prefix, { ".mp3", ".wav" });
    for (const auto& file : files) {
        if (PlayBgmFile(file, loop)) return;
    }
    // MCI 实在打不开（缺解码器之类）就退回 PlaySound，至少还有音乐
    if (!files.empty()) {
        PlaySoundA(files.front().c_str(), NULL,
                   SND_FILENAME | SND_ASYNC | SND_NODEFAULT | (loop ? SND_LOOP : 0));
    }
}

static void PlaySfx(const std::string& prefix) {
    for (const auto& file : FindSounds(prefix, { ".wav" })) {
        PlaySoundA(file.c_str(), NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
        return;
    }
}

// wav 音乐的循环兜底：发现播完了就从头再来
static void UpdateBgm(float dt) {
    if (!g_bgmOpen || !g_bgmWantLoop || g_bgmNativeLoop) return;
    g_bgmPollTimer += dt;
    if (g_bgmPollTimer < 0.25f) return;
    g_bgmPollTimer = 0.0f;
    char mode[64] = { 0 };
    if (Mci(std::string("status ") + kBgmAlias + " mode", mode, (int)sizeof(mode)) &&
        std::strcmp(mode, "playing") != 0) {
        Mci(std::string("play ") + kBgmAlias + " from 0");
    }
}

// ------------------------------------------------------------ 关卡数据
constexpr int kLevelCount = 3;

struct Level {
    float worldWidth;
    Block blocks[8];
    int blockCount;
    Enemy enemies[6];
    int enemyCount;
    Coin coins[12];
    int coinCount;
    float flagX, flagY, flagW, flagH;
};

// 开局 / 重来时把砖块、敌人、金币的状态复原
static void ResetLevelEntities(Level& lv) {
    for (int i = 0; i < lv.blockCount; i++) lv.blocks[i].hit = false;
    for (int i = 0; i < lv.enemyCount; i++) {
        lv.enemies[i].alive = true;
        lv.enemies[i].shell = false;
    }
    for (int i = 0; i < lv.coinCount; i++) lv.coins[i].collected = false;
}

static const char* LevelBgm(int level, bool hurry) {
    static const char* normal[kLevelCount] = { "01-main-theme", "03-underwater", "04-castle" };
    static const char* fast[kLevelCount]   = { "18-hurry-overworld", "15-hurry-underwater", "16-hurry-castle" };
    if (level < 0 || level >= kLevelCount) level = 0;
    return hurry ? fast[level] : normal[level];
}

static void InitLevels(Level levels[kLevelCount]) {
    levels[0].worldWidth = 2400.0f;
    levels[0].blocks[0] = { 300.0f, 380.0f, 80.0f, 30.0f };
    levels[0].blocks[1] = { 550.0f, 300.0f, 120.0f, 30.0f };
    levels[0].blocks[2] = { 850.0f, 400.0f, 100.0f, 30.0f };
    levels[0].blocks[3] = { 1200.0f, 320.0f, 140.0f, 30.0f };
    levels[0].blocks[4] = { 1550.0f, 380.0f, 100.0f, 30.0f };
    levels[0].blocks[5] = { 1900.0f, 300.0f, 120.0f, 30.0f };
    levels[0].blockCount = 6;
    levels[0].enemies[0] = { 700.0f, 460.0f, -80.0f, 40.0f, 40.0f, true, 0 };
    levels[0].enemies[1] = { 1100.0f, 460.0f, -100.0f, 40.0f, 40.0f, true, 0 };
    levels[0].enemies[2] = { 1600.0f, 460.0f, -120.0f, 40.0f, 40.0f, true, 1 };
    levels[0].enemies[3] = { 2000.0f, 460.0f, -140.0f, 40.0f, 40.0f, true, 2 };
    levels[0].enemyCount = 4;
    levels[0].coins[0] = { 320.0f, 330.0f };
    levels[0].coins[1] = { 350.0f, 330.0f };
    levels[0].coins[2] = { 580.0f, 250.0f };
    levels[0].coins[3] = { 620.0f, 250.0f };
    levels[0].coins[4] = { 880.0f, 350.0f };
    levels[0].coins[5] = { 1250.0f, 270.0f };
    levels[0].coins[6] = { 1300.0f, 270.0f };
    levels[0].coins[7] = { 1600.0f, 330.0f };
    levels[0].coins[8] = { 1950.0f, 250.0f };
    levels[0].coinCount = 9;
    levels[0].flagX = 2280.0f; levels[0].flagY = 220.0f;
    levels[0].flagW = 30.0f;   levels[0].flagH = 280.0f;

    levels[1].worldWidth = 2600.0f;
    levels[1].blocks[0] = { 250.0f, 360.0f, 100.0f, 30.0f };
    levels[1].blocks[1] = { 500.0f, 280.0f, 140.0f, 30.0f };
    levels[1].blocks[2] = { 800.0f, 380.0f, 100.0f, 30.0f };
    levels[1].blocks[3] = { 1150.0f, 300.0f, 120.0f, 30.0f };
    levels[1].blocks[4] = { 1500.0f, 380.0f, 100.0f, 30.0f };
    levels[1].blocks[5] = { 1850.0f, 300.0f, 140.0f, 30.0f };
    levels[1].blocks[6] = { 2150.0f, 360.0f, 100.0f, 30.0f };
    levels[1].blockCount = 7;
    levels[1].enemies[0] = { 550.0f, 240.0f, -80.0f, 40.0f, 40.0f, true, 2 };
    levels[1].enemies[1] = { 900.0f, 460.0f, -100.0f, 40.0f, 40.0f, true, 0 };
    levels[1].enemies[2] = { 1400.0f, 460.0f, -120.0f, 40.0f, 40.0f, true, 3 };
    levels[1].enemies[3] = { 1950.0f, 460.0f, -100.0f, 40.0f, 40.0f, true, 1 };
    levels[1].enemyCount = 4;
    levels[1].coins[0] = { 270.0f, 310.0f };
    levels[1].coins[1] = { 300.0f, 310.0f };
    levels[1].coins[2] = { 540.0f, 230.0f };
    levels[1].coins[3] = { 580.0f, 230.0f };
    levels[1].coins[4] = { 840.0f, 330.0f };
    levels[1].coins[5] = { 1180.0f, 250.0f };
    levels[1].coins[6] = { 1220.0f, 250.0f };
    levels[1].coins[7] = { 1550.0f, 330.0f };
    levels[1].coins[8] = { 1900.0f, 250.0f };
    levels[1].coins[9] = { 1940.0f, 250.0f };
    levels[1].coinCount = 10;
    levels[1].flagX = 2480.0f; levels[1].flagY = 220.0f;
    levels[1].flagW = 30.0f;   levels[1].flagH = 280.0f;

    levels[2].worldWidth = 3000.0f;
    levels[2].blocks[0] = { 200.0f, 380.0f, 100.0f, 30.0f };
    levels[2].blocks[1] = { 450.0f, 300.0f, 120.0f, 30.0f };
    levels[2].blocks[2] = { 750.0f, 400.0f, 100.0f, 30.0f };
    levels[2].blocks[3] = { 1100.0f, 320.0f, 140.0f, 30.0f };
    levels[2].blocks[4] = { 1450.0f, 380.0f, 100.0f, 30.0f };
    levels[2].blocks[5] = { 1800.0f, 300.0f, 140.0f, 30.0f };
    levels[2].blocks[6] = { 2150.0f, 360.0f, 100.0f, 30.0f };
    levels[2].blocks[7] = { 2550.0f, 300.0f, 140.0f, 30.0f };
    levels[2].blockCount = 8;
    levels[2].enemies[0] = { 600.0f, 460.0f, -100.0f, 40.0f, 40.0f, true, 0 };
    levels[2].enemies[1] = { 1000.0f, 460.0f, -120.0f, 40.0f, 40.0f, true, 1 };
    levels[2].enemies[2] = { 1400.0f, 460.0f, -140.0f, 40.0f, 40.0f, true, 3 };
    levels[2].enemies[3] = { 1900.0f, 460.0f, -120.0f, 40.0f, 40.0f, true, 2 };
    levels[2].enemies[4] = { 2400.0f, 460.0f, -100.0f, 40.0f, 40.0f, true, 0 };
    levels[2].enemyCount = 5;
    levels[2].coins[0] = { 220.0f, 330.0f };
    levels[2].coins[1] = { 470.0f, 250.0f };
    levels[2].coins[2] = { 770.0f, 350.0f };
    levels[2].coins[3] = { 1120.0f, 270.0f };
    levels[2].coins[4] = { 1470.0f, 330.0f };
    levels[2].coins[5] = { 1820.0f, 250.0f };
    levels[2].coins[6] = { 2170.0f, 310.0f };
    levels[2].coins[7] = { 2570.0f, 250.0f };
    levels[2].coins[8] = { 2800.0f, 300.0f };
    levels[2].coins[9] = { 2850.0f, 300.0f };
    levels[2].coinCount = 10;
    levels[2].flagX = 2880.0f; levels[2].flagY = 220.0f;
    levels[2].flagW = 30.0f;   levels[2].flagH = 280.0f;
}

// enemies.png 是精灵表，一格约 19x24；第一行依次是板栗仔帧、踩扁帧、龟壳、乌龟行走帧
static const SDL_FRect kEnemyGoomba = {  0.0f, 0.0f, 19.0f, 24.0f };
static const SDL_FRect kEnemyKoopa  = { 82.0f, 0.0f, 19.0f, 24.0f };
static const SDL_FRect kEnemyShell  = { 57.0f, 0.0f, 19.0f, 24.0f };

int main(int argc, char* argv[]) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "SDL 初始化失败: " << SDL_GetError() << std::endl;
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow("Super Mario C++ V0.6.0", 800, 600, 0);
    if (!window) {
        std::cerr << "窗口创建失败: " << SDL_GetError() << std::endl;
        SDL_Quit();
        return 1;
    }
    SDL_Renderer* renderer = SDL_CreateRenderer(window, NULL);
    if (!renderer) {
        std::cerr << "渲染器创建失败: " << SDL_GetError() << std::endl;
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_SetRenderVSync(renderer, 1);  // 失败也无所谓，主循环里还有帧限速

    // 素材名以磁盘上真实文件为准（原来是 mario_stand.png，实际叫 mario.png，导致马里奥一直是红方块）
    SDL_Texture* texMario  = LoadTex(renderer, FindAsset({ "mario", "mario_stand" }));
    SDL_Texture* texEnemy  = LoadTex(renderer, FindAsset({ "enemies" }));
    SDL_Texture* texBrick  = LoadTex(renderer, FindAsset({ "brick" }));
    SDL_Texture* texGold   = LoadTex(renderer, FindAsset({ "gold", "coin" }));
    SDL_Texture* texGround = LoadTex(renderer, FindAsset({ "ground" }));
    SDL_Texture* texFlag   = LoadTex(renderer, FindAsset({ "flag" }));

    Level levels[kLevelCount];
    InitLevels(levels);

    int currentLevel = 0;
    Level* lv = &levels[currentLevel];
    Mario mario;
    const std::string hsPath = (fs::path(ExeDir()) / "highscore.txt").string();
    mario.LoadHighScore(hsPath.c_str());

    PlayBgm(LevelBgm(currentLevel, false));

    bool running = true;
    SDL_Event event;
    bool left = false, right = false, jump = false;

    float hurryTimer = 0.0f;      // 时间不足的警告音
    float starTimer = 0.0f;       // 每 10 金币的无敌星音乐时长
    float winJingleTimer = 0.0f;  // 旗杆音效之后接通关音乐
    bool  hurry = false;          // 是否已进入 hurry 版配乐
    std::string lastTitle;

    const Uint64 freq = SDL_GetPerformanceFrequency();
    Uint64 lastTick = SDL_GetPerformanceCounter();

    auto restartLevelAudio = [&]() {
        hurry = false;
        hurryTimer = 0.0f;
        starTimer = 0.0f;
        winJingleTimer = 0.0f;
        PlayBgm(LevelBgm(currentLevel, false));
    };

    while (running) {
        // 真·帧间隔：原来写死 0.016，掉帧时整局都会变慢，反而跳得更远
        const Uint64 now = SDL_GetPerformanceCounter();
        float dt = float(double(now - lastTick) / double(freq));
        lastTick = now;
        if (dt > 0.05f) dt = 0.05f;
        if (dt <= 0.0f) dt = 0.001f;

        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (event.type == SDL_EVENT_KEY_DOWN) {
                if (event.key.key == SDLK_LEFT || event.key.key == SDLK_A) left = true;
                if (event.key.key == SDLK_RIGHT || event.key.key == SDLK_D) right = true;
                if (event.key.key == SDLK_SPACE || event.key.key == SDLK_UP || event.key.key == SDLK_W) {
                    if (!jump && mario.onGround && !mario.dead && !mario.won) PlaySfx("smb_jump-small");
                    jump = true;
                }
                if (event.key.key == SDLK_R && mario.won) {
                    currentLevel++;
                    if (currentLevel >= kLevelCount) {
                        currentLevel = 0;
                        mario.Reset(true);
                    } else {
                        mario.Reset(false);
                    }
                    lv = &levels[currentLevel];
                    ResetLevelEntities(*lv);
                    restartLevelAudio();
                }
            } else if (event.type == SDL_EVENT_KEY_UP) {
                if (event.key.key == SDLK_LEFT || event.key.key == SDLK_A) left = false;
                if (event.key.key == SDLK_RIGHT || event.key.key == SDLK_D) right = false;
                if (event.key.key == SDLK_SPACE || event.key.key == SDLK_UP || event.key.key == SDLK_W) jump = false;
            }
        }

        mario.Update(dt, left, right, jump, lv->worldWidth);
        mario.UpdateTimer(dt);

        // 顶砖块：ResolveBlockCollision 原来有返回值但被忽略了，所以顶砖没声音
        for (int i = 0; i < lv->blockCount; i++) {
            if (mario.ResolveBlockCollision(lv->blocks[i])) PlaySfx("smb_bump");
        }

        for (int i = 0; i < lv->enemyCount; i++) {
            Enemy& e = lv->enemies[i];
            if (!e.alive) continue;
            const int prevScore = mario.score;
            if (!e.shell) e.x += e.vx * dt;
            if (e.x < 0.0f || e.x > lv->worldWidth - 40.0f) e.vx = -e.vx;
            mario.CheckEnemyCollision(e);
            if (mario.score > prevScore) PlaySfx("smb_stomp");
        }

        for (int i = 0; i < lv->coinCount; i++) {
            if (mario.CheckCoinCollision(lv->coins[i])) {
                PlaySfx("smb_coin");
                // 每 10 枚金币给一段无敌星音乐，结束后自动切回关卡配乐
                if (mario.score % 10 == 0 && mario.score > 0) {
                    PlayBgm("05-starman", false);
                    starTimer = 6.0f;
                }
            }
        }

        if (mario.CheckFlagCollision(lv->flagX, lv->flagY, lv->flagW, lv->flagH)) {
            StopBgm();
            PlaySfx("smb_flagpole");
            winJingleTimer = 0.9f;
            mario.SaveHighScore(hsPath.c_str());
        }

        // 计时器的音乐切换（警告音 → hurry 版配乐 / 通关音乐 / 无敌星结束）
        if (winJingleTimer > 0.0f) {
            winJingleTimer -= dt;
            if (winJingleTimer <= 0.0f) PlayBgm("06-level-complete", false);
        }
        if (starTimer > 0.0f) {
            starTimer -= dt;
            if (starTimer <= 0.0f && !mario.dead && !mario.won) PlayBgm(LevelBgm(currentLevel, hurry));
        }
        if (hurryTimer > 0.0f) {
            hurryTimer -= dt;
            if (hurryTimer <= 0.0f) PlayBgm(LevelBgm(currentLevel, true));
        }
        if (!hurry && !mario.dead && !mario.won && mario.timeLeft <= 100.0f) {
            hurry = true;
            StopBgm();
            PlaySfx("smb_warning");
            hurryTimer = 1.4f;
        }

        if (mario.dead) {
            // 不管是被敌人撞死还是时间耗尽，死亡演出只放一次
            StopBgm();
            PlaySfx("08-you-re-dead");
            starTimer = 0.0f;
            mario.SaveHighScore(hsPath.c_str());
            SDL_Delay(900);  // 等死亡音效放完，别和背景音乐糊在一起
            if (mario.lives <= 0) {
                PlaySfx("09-game-over");
                SDL_Delay(1600);
                mario.Reset(true);
                ResetLevelEntities(*lv);
            } else {
                mario.Reset(false);
                ResetLevelEntities(*lv);  // 死亡重来也复原金币和敌人，和原作一致
            }
            restartLevelAudio();
        }

        // 标题栏当 HUD，字符串没变化就不重复设置
        std::string title;
        if (mario.won) {
            title = "通关第 " + std::to_string(currentLevel + 1) + " 关！按 R 继续 金币:" +
                    std::to_string(mario.score) + " 最高:" + std::to_string(mario.highScore);
        } else {
            title = "Super Mario C++ V0.6.0 | 第 " + std::to_string(currentLevel + 1) +
                    " 关 生命:" + std::to_string(mario.lives) +
                    " 金币:" + std::to_string(mario.score) +
                    " 最高:" + std::to_string(mario.highScore) +
                    " 时间:" + std::to_string((int)mario.timeLeft);
        }
        if (title != lastTitle) {
            SDL_SetWindowTitle(window, title.c_str());
            lastTitle = title;
        }

        float cameraX = mario.x + 20.0f - 400.0f;
        if (cameraX < 0.0f) cameraX = 0.0f;
        if (cameraX > lv->worldWidth - 800.0f) cameraX = lv->worldWidth - 800.0f;

        if (mario.won) SDL_SetRenderDrawColor(renderer, 50, 160, 80, 255);
        else SDL_SetRenderDrawColor(renderer, 100, 149, 237, 255);
        SDL_RenderClear(renderer);

        if (texGround) {
            for (float gx = 0.0f; gx < lv->worldWidth; gx += 40.0f) {
                SDL_FRect gr = { gx - cameraX, 500.0f, 40.0f, 100.0f };
                SDL_RenderTexture(renderer, texGround, NULL, &gr);
            }
        } else {
            SDL_SetRenderDrawColor(renderer, 139, 69, 19, 255);
            SDL_FRect ground = { -cameraX, 500, lv->worldWidth, 100 };
            SDL_RenderFillRect(renderer, &ground);
        }

        for (int i = 0; i < lv->blockCount; i++) {
            Block& b = lv->blocks[i];
            SDL_FRect rect = { b.x - cameraX, b.y, b.w, b.h };
            SDL_Texture* tex = b.hit ? texGold : texBrick;
            if (tex) {
                SDL_RenderTexture(renderer, tex, NULL, &rect);
            } else {
                SDL_SetRenderDrawColor(renderer, b.hit ? 255 : 205, b.hit ? 215 : 133, b.hit ? 0 : 63, 255);
                SDL_RenderFillRect(renderer, &rect);
            }
        }

        for (int i = 0; i < lv->coinCount; i++) {
            Coin& c = lv->coins[i];
            if (c.collected) continue;
            SDL_FRect cr = { c.x - cameraX, c.y, c.w, c.h };
            if (texGold) {
                SDL_RenderTexture(renderer, texGold, NULL, &cr);
            } else {
                SDL_SetRenderDrawColor(renderer, 255, 215, 0, 255);
                SDL_RenderFillRect(renderer, &cr);
            }
        }

        for (int i = 0; i < lv->enemyCount; i++) {
            Enemy& e = lv->enemies[i];
            if (!e.alive) continue;
            SDL_FRect er = { e.x - cameraX, e.y, e.w, e.h };
            if (texEnemy) {
                // 原来是固定 16x16 取左上角，等于把精灵切掉一半；这里按类型取整格
                const SDL_FRect* src = &kEnemyGoomba;
                if (e.shell) src = &kEnemyShell;
                else if (e.type == 1) src = &kEnemyKoopa;
                DrawSprite(renderer, texEnemy, er, e.vx >= 0.0f ? SDL_FLIP_NONE : SDL_FLIP_HORIZONTAL, src);
            } else {
                SDL_SetRenderDrawColor(renderer, e.shell ? 0 : 139, e.shell ? 200 : 0, 0, 255);
                SDL_RenderFillRect(renderer, &er);
            }
        }

        // 旗杆用色块画（原来把 flag.png 拉伸当杆子用，比例完全变形），旗面有贴图就用贴图
        SDL_FRect pole = { lv->flagX - cameraX, lv->flagY, lv->flagW, lv->flagH };
        SDL_FRect ball = { lv->flagX - 6.0f - cameraX, lv->flagY - 10.0f, lv->flagW + 12.0f, 12.0f };
        SDL_FRect flag = { lv->flagX - 40.0f - cameraX, lv->flagY + 10.0f, 40.0f, 25.0f };
        SDL_SetRenderDrawColor(renderer, 200, 200, 205, 255);
        SDL_RenderFillRect(renderer, &pole);
        SDL_SetRenderDrawColor(renderer, 240, 240, 120, 255);
        SDL_RenderFillRect(renderer, &ball);
        if (texFlag) {
            SDL_RenderTexture(renderer, texFlag, NULL, &flag);
        } else {
            SDL_SetRenderDrawColor(renderer, 230, 30, 30, 255);
            SDL_RenderFillRect(renderer, &flag);
        }

        // 马里奥按原图比例缩放，不会被压扁
        SDL_FRect marioRect = { mario.x - cameraX, mario.y, 40.0f, 40.0f };
        if (texMario) {
            DrawSprite(renderer, texMario, marioRect, mario.facingRight ? SDL_FLIP_NONE : SDL_FLIP_HORIZONTAL);
        } else {
            SDL_SetRenderDrawColor(renderer, 255, 0, 0, 255);
            SDL_RenderFillRect(renderer, &marioRect);
        }

        SDL_RenderPresent(renderer);
        UpdateBgm(dt);
        SDL_Delay(1);  // vsync 生效时这只是让出 CPU，没生效时也自动限到 ~1000fps 以内
    }

    StopBgm();
    PlaySoundA(NULL, NULL, 0);

    SDL_DestroyTexture(texMario);
    SDL_DestroyTexture(texEnemy);
    SDL_DestroyTexture(texBrick);
    SDL_DestroyTexture(texGold);
    SDL_DestroyTexture(texGround);
    SDL_DestroyTexture(texFlag);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}