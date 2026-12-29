// laoba_vs_firecracker (Windows build v2)
// Upstream: https://github.com/nafangmianbuxing/laoba_vs_firecracker
//
// 相对原始版本（main_original.cpp）的改动，玩法与物理数值完全保持：
// 1) 去掉 POSIX 依赖：<unistd.h> / sleep() 改为 SFML 计时器；
// 2) 修复命中后永久卡死：爆炸/糊脸特效 1.5 秒后投掷物回到出生点；
// 3) 以 -mwindows（Windows 子系统）编译，双击后不再出现黑色控制台窗口，
//    资源改为相对 exe 所在目录加载，快捷方式在任意工作目录都能启动；
// 4) 新增比分 HUD（老8 / 裤衩，先到 7 分获胜）；
// 5) 新增设置界面（ESC 打开）：鼠标点击即可重绑双方 6 个键位，写入 settings.cfg。

#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <box2d/box2d.h>
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <fstream>
#include <cmath>

using namespace sf;

static const float SCALE = 30.f;
static const float DEG = 57.29577f;
static const float BOOM_TIME = 1.5f;
static const int   SCORE_TO_WIN = 7;

enum GameState { PLAYING, SETTINGS, MATCH_OVER };

// 6 个键位：0..2 老8 左/右/跳，3..5 裤衩 左/右/跳
static Keyboard::Key g_keys[6] = { Keyboard::Left, Keyboard::Right, Keyboard::Up,
                                   Keyboard::A,    Keyboard::D,     Keyboard::W };

static const char* g_keyNames[6] = { "laoba_left", "laoba_right", "laoba_jump",
                                     "kucha_left", "kucha_right", "kucha_jump" };

static std::string g_dir;   // exe 所在目录，带结尾反斜杠

static std::string res(const std::string& name) { return g_dir + name; }

static void initDir()
{
    char buf[MAX_PATH + 1] = { 0 };
    DWORD n = GetModuleFileNameA(NULL, buf, MAX_PATH);
    std::string p(buf, n);
    size_t pos = p.find_last_of("\\/");
    g_dir = (pos == std::string::npos) ? std::string("") : p.substr(0, pos + 1);
}

static String U8(const char* s) { return String::fromUtf8(s, s + std::strlen(s)); }

// ---------------- 键位名称 ----------------
static const char* keyName(Keyboard::Key k)
{
    static char buf[16];

    if (k >= Keyboard::A && k <= Keyboard::Z)
    {
        buf[0] = char('A' + (k - Keyboard::A));
        buf[1] = 0;
        return buf;
    }
    if (k >= Keyboard::Num0 && k <= Keyboard::Num9)
    {
        buf[0] = char('0' + (k - Keyboard::Num0));
        buf[1] = 0;
        return buf;
    }
    if (k >= Keyboard::Numpad0 && k <= Keyboard::Numpad9)
    {
        snprintf(buf, sizeof(buf), "NUM%d", int(k - Keyboard::Numpad0));
        return buf;
    }
    if (k >= Keyboard::F1 && k <= Keyboard::F15)
    {
        snprintf(buf, sizeof(buf), "F%d", int(k - Keyboard::F1) + 1);
        return buf;
    }

    switch (k)
    {
    case Keyboard::Left:      return "LEFT";
    case Keyboard::Right:     return "RIGHT";
    case Keyboard::Up:        return "UP";
    case Keyboard::Down:      return "DOWN";
    case Keyboard::Space:     return "SPACE";
    case Keyboard::Enter:     return "ENTER";
    case Keyboard::Tab:       return "TAB";
    case Keyboard::BackSpace: return "BACKSPACE";
    case Keyboard::Escape:    return "ESC";
    case Keyboard::LShift:    return "LSHIFT";
    case Keyboard::RShift:    return "RSHIFT";
    case Keyboard::LControl:  return "LCTRL";
    case Keyboard::RControl:  return "RCTRL";
    case Keyboard::LAlt:      return "LALT";
    case Keyboard::RAlt:      return "RALT";
    case Keyboard::LSystem:   return "LWIN";
    case Keyboard::RSystem:   return "RWIN";
    case Keyboard::Comma:     return "COMMA";
    case Keyboard::Period:    return "PERIOD";
    case Keyboard::Slash:     return "SLASH";
    case Keyboard::Semicolon: return "SEMI";
    case Keyboard::Quote:     return "QUOTE";
    case Keyboard::Hyphen:    return "MINUS";
    case Keyboard::Equal:     return "EQUAL";
    case Keyboard::LBracket:  return "LBRACKET";
    case Keyboard::RBracket:  return "RBRACKET";
    case Keyboard::Backslash: return "BACKSLASH";
    case Keyboard::Tilde:     return "TILDE";
    case Keyboard::Insert:    return "INSERT";
    case Keyboard::Delete:    return "DELETE";
    case Keyboard::Home:      return "HOME";
    case Keyboard::End:       return "END";
    case Keyboard::PageUp:    return "PAGEUP";
    case Keyboard::PageDown:  return "PAGEDOWN";
    default:                  return "?";
    }
}

// ---------------- 键位存档 ----------------
static void saveKeys()
{
    std::ofstream f(res("settings.cfg").c_str());
    if (!f) return;
    for (int i = 0; i < 6; ++i)
        f << g_keyNames[i] << "=" << int(g_keys[i]) << "\n";
}

static void loadKeys()
{
    std::ifstream f(res("settings.cfg").c_str());
    if (!f) return;

    bool found[6] = { false, false, false, false, false, false };
    std::string line;
    while (std::getline(f, line))
    {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        int v = atoi(line.c_str() + eq + 1);
        if (v < 0 || v >= Keyboard::KeyCount) continue;
        for (int i = 0; i < 6; ++i)
            if (!found[i] && key == g_keyNames[i])
            {
                g_keys[i] = (Keyboard::Key)v;
                found[i] = true;
            }
    }
}

// ---------------- 绘制小工具 ----------------
static void drawText(RenderWindow& win, const Font& font, const char* utf8,
                     float x, float y, unsigned size, Color color,
                     bool centered = true)
{
    Text t(U8(utf8), font, size);
    t.setFillColor(color);
    FloatRect b = t.getLocalBounds();
    if (centered)
        t.setPosition(std::floor(x - b.left - b.width / 2.f),
                      std::floor(y - b.top - b.height / 2.f));
    else
        t.setPosition(std::floor(x), std::floor(y - b.top));
    win.draw(t);
}

static void drawPanel(RenderWindow& win, float x, float y, float w, float h,
                      Color fill, Color outline, float thick = 2.f)
{
    RectangleShape r(Vector2f(w, h));
    r.setPosition(x, y);
    r.setFillColor(fill);
    r.setOutlineColor(outline);
    r.setOutlineThickness(thick);
    win.draw(r);
}

// 设置面板布局
static const float PANEL_X = 120.f, PANEL_Y = 85.f, PANEL_W = 560.f, PANEL_H = 400.f;
static const float ROW_W = 220.f, ROW_H = 44.f, ROW_STEP = 54.f, ROW_Y0 = 188.f;
static const float ROW_X[2] = { 140.f, 440.f };
static const float BTN_W = 160.f, BTN_H = 44.f, BTN_Y = 402.f;
static const float BTN_X[3] = { 140.f, 320.f, 500.f };

static FloatRect rowRect(int i)
{
    int col = i / 3;
    int row = i % 3;
    return FloatRect(ROW_X[col], ROW_Y0 + row * ROW_STEP, ROW_W, ROW_H);
}

static FloatRect btnRect(int i) { return FloatRect(BTN_X[i], BTN_Y, BTN_W, BTN_H); }

// ---------------- 物理世界 ----------------
static b2Vec2 Gravity(0.f, 9.8f);
static b2World World(Gravity);

static void setWall(float x, float y, float w, float h)
{
    b2PolygonShape gr;
    gr.SetAsBox(w / SCALE, h / SCALE);

    b2BodyDef bdef;
    bdef.position.Set(x / SCALE, y / SCALE);

    b2Body* ground = World.CreateBody(&bdef);
    ground->CreateFixture(&gr, 1);
}

// ------------------------------------------------------------------
int main()
{
    initDir();
    loadKeys();

    // ---- 音效 ----
    SoundBuffer puke_buffer, aoligei_buffer;
    bool ok_audio = true;
    if (!puke_buffer.loadFromFile(res("sound/puke.wav")))      ok_audio = false;
    if (!aoligei_buffer.loadFromFile(res("sound/aoligei.wav"))) ok_audio = false;
    Sound puke_sound(puke_buffer);
    Sound aoligei_sound(aoligei_buffer);

    // ---- 贴图 ----
    Texture t_bg, t_bianpao, t_lao8, t_kucha, t_boom, t_teng, t_baba, t_chibao, t_burger;
    const char* files[9] = { "pic/bg.png", "pic/bianpao.png", "pic/lao8.png",
                             "pic/kucha.png", "pic/boom.png", "pic/teng.png",
                             "pic/baba.png", "pic/chibao.png", "pic/burger.png" };
    Texture* texs[9] = { &t_bg, &t_bianpao, &t_lao8, &t_kucha, &t_boom,
                         &t_teng, &t_baba, &t_chibao, &t_burger };

    std::string missing;
    for (int i = 0; i < 9; ++i)
        if (!texs[i]->loadFromFile(res(files[i])))
            missing += std::string("\n  ") + files[i];

    if (!ok_audio)
        missing += "\n  sound/puke.wav 或 sound/aoligei.wav";

    if (!missing.empty())
    {
        std::string msg = "素材加载失败，请确认下列文件与 laoba.exe 在同一目录：\n" + missing;
        MessageBoxA(NULL, msg.c_str(), "老八决战裤衩", MB_ICONERROR | MB_OK);
        return 1;
    }

    // ---- 字体 ----
    Font font;
    if (!font.loadFromFile(res("font/game.ttf")))
        if (!font.loadFromFile("C:/Windows/Fonts/simhei.ttf"))
            if (!font.loadFromFile("C:/Windows/Fonts/msyh.ttc"))
            {
                MessageBoxA(NULL, "字体加载失败：缺少 font/game.ttf", "老八决战裤衩",
                            MB_ICONERROR | MB_OK);
                return 1;
            }

    Sprite sBackground(t_bg), sBianPao(t_bianpao), sLao8(t_lao8), sKucha(t_kucha),
           sBoom(t_boom), sTeng(t_teng), sBaba(t_baba), sChibao(t_chibao), sBurger(t_burger);
    sBianPao.setOrigin(32, 32);
    sLao8.setOrigin(32, 32);
    sKucha.setOrigin(32, 32);
    sBaba.setOrigin(32, 32);

    RenderWindow window(VideoMode(800, 600), U8("老八决战裤衩"));
    window.setFramerateLimit(60);

    // ---- 场景碰撞体 ----
    setWall(400, 550, 2000, 10);   // 地板
    setWall(350, 30, 10, 70);      // 上方障碍
    setWall(350, 400, 10, 120);    // 下方障碍
    setWall(0, 0, 10, 2000);       // 左墙
    setWall(800, 0, 10, 2000);     // 右墙
    setWall(400, 0, 2000, 10);     // 天花板

    b2BodyDef bdef;
    bdef.type = b2_dynamicBody;

    // ---- 投掷物 ----
    const b2Vec2 bianpao_spawn(3.f, 1.f);
    const b2Vec2 baba_spawn(17.f, 1.f);

    bdef.position = bianpao_spawn;
    b2Body* pB_bianpao = World.CreateBody(&bdef);
    b2CircleShape c_bianpao;
    c_bianpao.m_radius = 32 / SCALE;
    b2FixtureDef fdef_bianpao;
    fdef_bianpao.shape = &c_bianpao;
    fdef_bianpao.restitution = 0.95f;
    fdef_bianpao.density = 0.2f;
    pB_bianpao->CreateFixture(&fdef_bianpao);

    bdef.position = baba_spawn;
    b2Body* pB_baba = World.CreateBody(&bdef);
    pB_baba->CreateFixture(&fdef_bianpao);

    // ---- 玩家 ----
    const b2Vec2 laoba_spawn(2.f, 15.f);
    const b2Vec2 kucha_spawn(18.f, 15.f);

    bdef.position = laoba_spawn;
    b2CircleShape c_lao8;
    c_lao8.m_radius = 25 / SCALE;
    c_lao8.m_p.Set(0, -20 / SCALE);
    b2Body* pB_laoba = World.CreateBody(&bdef);
    pB_laoba->CreateFixture(&c_lao8, 5);
    pB_laoba->SetFixedRotation(true);

    bdef.position = kucha_spawn;
    b2Body* pB_kucha = World.CreateBody(&bdef);
    pB_kucha->CreateFixture(&c_lao8, 5);
    pB_kucha->SetFixedRotation(true);

    bool boom_flag = false, chibao_flag = false;
    Clock boom_clock, chibao_clock;
    Vector2f boom_pos, burger_pos;

    int score_laoba = 0, score_kucha = 0;
    bool laoba_wins = false;
    GameState state = PLAYING;
    int waiting = -1;          // 正在等待新按键的键位下标

    const Color C_WHITE(255, 255, 255);
    const Color C_DIM(0, 0, 0, 175);
    const Color C_PANEL(28, 30, 36, 238);
    const Color C_EDGE(235, 235, 235, 90);
    const Color C_ROW(255, 255, 255, 16);
    const Color C_ROW_HI(255, 214, 102, 60);
    const Color C_ACCENT(255, 214, 102);

    while (window.isOpen())
    {
        Event e;
        while (window.pollEvent(e))
        {
            if (e.type == Event::Closed)
                window.close();

            if (e.type == Event::KeyPressed)
            {
                if (state == SETTINGS)
                {
                    if (waiting >= 0)
                    {
                        if (e.key.code == Keyboard::Escape)
                            waiting = -1;                       // 取消绑定
                        else if (e.key.code != Keyboard::Unknown)
                        {
                            g_keys[waiting] = e.key.code;
                            waiting = -1;
                            saveKeys();
                        }
                    }
                    else if (e.key.code == Keyboard::Escape)
                        state = PLAYING;
                }
                else if (state == MATCH_OVER)
                {
                    if (e.key.code == Keyboard::Enter || e.key.code == Keyboard::Space)
                    {
                        // 新一局
                        score_laoba = score_kucha = 0;
                        laoba_wins = false;
                        boom_flag = chibao_flag = false;
                        pB_laoba->SetTransform(laoba_spawn, 0.f);
                        pB_laoba->SetLinearVelocity(b2Vec2(0, 0));
                        pB_kucha->SetTransform(kucha_spawn, 0.f);
                        pB_kucha->SetLinearVelocity(b2Vec2(0, 0));
                        pB_bianpao->SetTransform(bianpao_spawn, 0.f);
                        pB_bianpao->SetLinearVelocity(b2Vec2(0, 0));
                        pB_bianpao->SetAngularVelocity(0.f);
                        pB_baba->SetTransform(baba_spawn, 0.f);
                        pB_baba->SetLinearVelocity(b2Vec2(0, 0));
                        pB_baba->SetAngularVelocity(0.f);
                        state = PLAYING;
                    }
                    else if (e.key.code == Keyboard::Escape)
                        state = SETTINGS;
                }
                else if (e.key.code == Keyboard::Escape)
                {
                    state = SETTINGS;
                    waiting = -1;
                }
            }

            if (e.type == Event::MouseButtonPressed && e.mouseButton.button == Mouse::Left
                && state == SETTINGS)
            {
                Vector2f m((float)e.mouseButton.x, (float)e.mouseButton.y);

                if (waiting >= 0)
                {
                    waiting = -1;          // 点击空白处取消
                }
                else
                {
                    bool hit = false;
                    for (int i = 0; i < 6 && !hit; ++i)
                        if (rowRect(i).contains(m))
                        {
                            waiting = i;
                            hit = true;
                        }

                    if (!hit)
                    {
                        if (btnRect(0).contains(m))          // 恢复默认
                        {
                            Keyboard::Key def[6] = { Keyboard::Left, Keyboard::Right, Keyboard::Up,
                                                     Keyboard::A, Keyboard::D, Keyboard::W };
                            for (int i = 0; i < 6; ++i) g_keys[i] = def[i];
                            saveKeys();
                        }
                        else if (btnRect(1).contains(m))     // 清零比分
                        {
                            score_laoba = score_kucha = 0;
                            laoba_wins = false;
                        }
                        else if (btnRect(2).contains(m))     // 返回游戏
                            state = PLAYING;
                    }
                }
            }
        }

        // ---- 物理与输入（仅在游戏进行中）----
        if (state == PLAYING)
        {
            World.Step(1 / 60.f, 8, 3);

            b2Vec2 pos_laoba = pB_laoba->GetPosition();
            b2Vec2 vel_laoba = pB_laoba->GetLinearVelocity();
            b2Vec2 pos_kucha = pB_kucha->GetPosition();
            b2Vec2 vel_kucha = pB_kucha->GetLinearVelocity();

            // 裤衩：默认 WASD
            if (Keyboard::isKeyPressed(g_keys[4])) vel_kucha.x = 5;
            if (Keyboard::isKeyPressed(g_keys[3])) vel_kucha.x = -5;
            if (Keyboard::isKeyPressed(g_keys[5]))
                if (pos_kucha.y * SCALE > 463) vel_kucha.y = -10;

            if (!Keyboard::isKeyPressed(g_keys[4]) && !Keyboard::isKeyPressed(g_keys[3]))
                vel_kucha.x = 0;

            pB_kucha->SetLinearVelocity(vel_kucha);

            // 老8：默认方向键
            if (Keyboard::isKeyPressed(g_keys[1])) vel_laoba.x = 5;
            if (Keyboard::isKeyPressed(g_keys[0])) vel_laoba.x = -5;
            if (Keyboard::isKeyPressed(g_keys[2]))
                if (pos_laoba.y * SCALE > 463) vel_laoba.y = -10;

            if (!Keyboard::isKeyPressed(g_keys[1]) && !Keyboard::isKeyPressed(g_keys[0]))
                vel_laoba.x = 0;

            pB_laoba->SetLinearVelocity(vel_laoba);

            // ---- 命中判定（像素空间，±75 方框，与原版一致）----
            b2Vec2 pos_bianpao = pB_bianpao->GetPosition();
            b2Vec2 pos_baba = pB_baba->GetPosition();

            if (!boom_flag)
            {
                if (pos_bianpao.x * SCALE > pos_kucha.x * SCALE - 75 &&
                    pos_bianpao.x * SCALE < pos_kucha.x * SCALE + 75 &&
                    pos_bianpao.y * SCALE < pos_kucha.y * SCALE + 75 &&
                    pos_bianpao.y * SCALE > pos_kucha.y * SCALE - 75)
                {
                    boom_flag = true;
                    boom_clock.restart();
                    boom_pos = Vector2f(pos_kucha.x * SCALE, pos_kucha.y * SCALE);
                    aoligei_sound.play();
                    ++score_laoba;
                    if (score_laoba >= SCORE_TO_WIN)
                    {
                        laoba_wins = true;
                        state = MATCH_OVER;
                    }
                }
            }
            else if (boom_clock.getElapsedTime().asSeconds() > BOOM_TIME)
            {
                boom_flag = false;
                pB_bianpao->SetTransform(bianpao_spawn, 0.f);
                pB_bianpao->SetLinearVelocity(b2Vec2(0.f, 0.f));
                pB_bianpao->SetAngularVelocity(0.f);
            }

            if (!chibao_flag)
            {
                if (pos_baba.x * SCALE > pos_laoba.x * SCALE - 75 &&
                    pos_baba.x * SCALE < pos_laoba.x * SCALE + 75 &&
                    pos_baba.y * SCALE < pos_laoba.y * SCALE + 75 &&
                    pos_baba.y * SCALE > pos_laoba.y * SCALE - 75)
                {
                    chibao_flag = true;
                    chibao_clock.restart();
                    burger_pos = Vector2f(pos_laoba.x * SCALE, pos_laoba.y * SCALE);
                    puke_sound.play();
                    ++score_kucha;
                    if (score_kucha >= SCORE_TO_WIN)
                    {
                        laoba_wins = false;
                        state = MATCH_OVER;
                    }
                }
            }
            else if (chibao_clock.getElapsedTime().asSeconds() > BOOM_TIME)
            {
                chibao_flag = false;
                pB_baba->SetTransform(baba_spawn, 0.f);
                pB_baba->SetLinearVelocity(b2Vec2(0.f, 0.f));
                pB_baba->SetAngularVelocity(0.f);
            }
        }

        // ---- 绘制 ----
        b2Vec2 pos_laoba_d = pB_laoba->GetPosition();
        b2Vec2 pos_kucha_d = pB_kucha->GetPosition();
        b2Vec2 pos_bianpao_d = pB_bianpao->GetPosition();
        b2Vec2 pos_baba_d = pB_baba->GetPosition();

        window.draw(sBackground);

        sLao8.setPosition(pos_laoba_d.x * SCALE, pos_laoba_d.y * SCALE);
        sLao8.setRotation(pB_laoba->GetAngle() * DEG);
        window.draw(sLao8);

        sKucha.setPosition(pos_kucha_d.x * SCALE, pos_kucha_d.y * SCALE);
        sKucha.setRotation(pB_kucha->GetAngle() * DEG);
        window.draw(sKucha);

        if (boom_flag)
        {
            sBoom.setPosition(boom_pos);
            window.draw(sBoom);
            sTeng.setPosition(0, 30);
            window.draw(sTeng);
        }
        else
        {
            sBianPao.setPosition(pos_bianpao_d.x * SCALE, pos_bianpao_d.y * SCALE);
            sBianPao.setRotation(pB_bianpao->GetAngle() * DEG);
            window.draw(sBianPao);
        }

        if (chibao_flag)
        {
            sBurger.setPosition(burger_pos);
            window.draw(sBurger);
            sChibao.setPosition(0, 30);
            window.draw(sChibao);
        }
        else
        {
            sBaba.setPosition(pos_baba_d.x * SCALE, pos_baba_d.y * SCALE);
            sBaba.setRotation(pB_baba->GetAngle() * DEG);
            window.draw(sBaba);
        }

        // ---- 比分 HUD ----
        drawPanel(window, 262.f, 10.f, 276.f, 44.f, Color(0, 0, 0, 140), Color(255, 255, 255, 60));

        char score_buf[64];
        snprintf(score_buf, sizeof(score_buf), "%d : %d", score_laoba, score_kucha);
        drawText(window, font, "老8", 330.f, 32.f, 20, C_WHITE);
        drawText(window, font, "裤衩", 470.f, 32.f, 20, C_WHITE);
        drawText(window, font, score_buf, 400.f, 32.f, 26, C_ACCENT);

        drawText(window, font, "ESC 设置", 12.f, 578.f, 15, Color(255, 255, 255, 170), false);

        // ---- 设置界面 ----
        if (state == SETTINGS)
        {
            RectangleShape dim(Vector2f(800.f, 600.f));
            dim.setFillColor(C_DIM);
            window.draw(dim);

            drawPanel(window, PANEL_X, PANEL_Y, PANEL_W, PANEL_H, C_PANEL, C_EDGE);

            drawText(window, font, "设置 / 键位绑定", 400.f, 118.f, 26, C_WHITE);
            drawText(window, font, "老8", 250.f, 160.f, 21, Color(120, 200, 255));
            drawText(window, font, "裤衩", 550.f, 160.f, 21, Color(255, 150, 150));

            const char* actions[3] = { "左移", "右移", "跳跃" };

            for (int i = 0; i < 6; ++i)
            {
                FloatRect r = rowRect(i);
                bool is_waiting = (waiting == i);
                drawPanel(window, r.left, r.top, r.width, r.height,
                          is_waiting ? C_ROW_HI : C_ROW,
                          is_waiting ? C_ACCENT : Color(255, 255, 255, 40), 1.f);

                drawText(window, font, actions[i % 3], r.left + 18.f,
                         r.top + r.height / 2.f, 19, Color(230, 230, 230), false);

                // 键位名右对齐
                const char* label = is_waiting ? "按下新键..." : keyName(g_keys[i]);
                Text t(U8(label), font, is_waiting ? 17 : 18);
                t.setFillColor(is_waiting ? C_ACCENT : C_WHITE);
                FloatRect b = t.getLocalBounds();
                t.setPosition(std::floor(r.left + r.width - 18.f - b.width - b.left),
                              std::floor(r.top + r.height / 2.f - b.height / 2.f - b.top));
                window.draw(t);
            }

            const char* btns[3] = { "恢复默认", "清零比分", "返回游戏" };
            for (int i = 0; i < 3; ++i)
            {
                FloatRect r = btnRect(i);
                drawPanel(window, r.left, r.top, r.width, r.height,
                          Color(255, 255, 255, 26), Color(255, 255, 255, 110), 1.f);
                drawText(window, font, btns[i], r.left + r.width / 2.f,
                         r.top + r.height / 2.f, 19, C_WHITE);
            }

            drawText(window, font, "点击键位后按键盘上的新按键即可更换，按 ESC 取消 / 返回", 400.f, 452.f, 15,
                     Color(200, 200, 200, 200));
        }

        // ---- 获胜界面 ----
        if (state == MATCH_OVER)
        {
            RectangleShape dim(Vector2f(800.f, 600.f));
            dim.setFillColor(C_DIM);
            window.draw(dim);

            drawPanel(window, 190.f, 210.f, 420.f, 180.f, C_PANEL, C_EDGE);
            drawText(window, font, laoba_wins ? "老8 获胜！" : "裤衩 获胜！", 400.f, 265.f, 40, C_ACCENT);

            char fin[64];
            snprintf(fin, sizeof(fin), "最终比分  %d : %d", score_laoba, score_kucha);
            drawText(window, font, fin, 400.f, 315.f, 20, C_WHITE);
            drawText(window, font, "按回车开始新一局    ESC 打开设置", 400.f, 355.f, 16,
                     Color(210, 210, 210, 220));
        }

        window.display();
    }

    return 0;
}
