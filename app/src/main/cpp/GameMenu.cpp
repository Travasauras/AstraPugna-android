#include "Game.h"

#include <cstdio>

// Front-end screens: title, single player (skirmish) setup, multiplayer, settings.
// All layout is in a virtual 1280 x 720 space scaled by ui_, like the in-game HUD.

namespace {

enum MenuId {
    M_SINGLE = 1, M_MULTI, M_SETTINGS, M_BACK, M_START, M_HOST, M_JOIN, M_RESUME,
    M_YOURS = 100,    // + count: players on your side
    M_ENEMIES = 120,  // + count: players on the enemy side
    M_FFA = 140,      // + player count
    M_SLOT = 200,     // + slot index: toggle CPU / closed
    M_TEAM = 300,     // + slot index: cycle team
    M_ALLY_D = 400,   // + Difficulty
    M_ENEMY_D = 500,  // + Difficulty
    M_MUSIC = 600,    // + volume level
    M_SOUND = 700,    // + volume level
};
const char *kVolNames[4] = {"OFF", "LOW", "MEDIUM", "HIGH"};

const char *kDiffNames[3] = {"EASY", "NORMAL", "HARD"};
// Matches teamColor() in GameRender.cpp.
const Color kSlotRgb[MAX_PLAYERS] = {{64, 158, 255, 255}, {255, 82, 61, 255}, {77, 217, 89, 255}, {255, 204, 51, 255},
                                     {173, 107, 255, 255}, {255, 140, 31, 255}, {51, 230, 217, 255}, {255, 115, 191, 255}};
const Color kWhite = {255, 255, 255, 255};

int teamsInUse(const MatchSetup &s) {
    bool used[MAX_PLAYERS] = {};
    for (const SlotSetup &sl: s.slots) {
        if (sl.kind != SlotSetup::CLOSED) used[sl.team] = true;
    }
    int n = 0;
    for (bool u: used) n += u;
    return n;
}

}  // namespace

void Game::setDataPath(const std::string &dir) {
    dataPath_ = dir;
    loadSettings();
    audio::setVolumes(musicVol_, sfxVol_);
    FILE *f = fopen(savePath().c_str(), "rb");
    hasSave_ = f != nullptr;
    if (f) fclose(f);
}

void Game::loadSettings() {
    if (dataPath_.empty()) return;
    FILE *f = fopen((dataPath_ + "/settings.txt").c_str(), "r");
    if (!f) return;
    char key[64];
    int v;
    auto clampi = [](int x, int lo, int hi) { return std::min(std::max(x, lo), hi); };
    while (fscanf(f, " %63[^=]=%d", key, &v) == 2) {
        std::string k = key;
        if (k == "allyDifficulty") allyDifficulty_ = clampi(v, D_EASY, D_HARD);
        else if (k == "enemyDifficulty") enemyDifficulty_ = clampi(v, D_EASY, D_HARD);
        else if (k == "musicVolume") musicVol_ = clampi(v, 0, 3);
        else if (k == "soundVolume") sfxVol_ = clampi(v, 0, 3);
        else if (k == "gameSpeed") speed_ = clampi(v, 0, kSpeedCount - 1);
    }
    fclose(f);
}

void Game::saveSettings() const {
    if (dataPath_.empty()) return;
    FILE *f = fopen((dataPath_ + "/settings.txt").c_str(), "w");
    if (!f) return;
    fprintf(f, "allyDifficulty=%d\nenemyDifficulty=%d\nmusicVolume=%d\nsoundVolume=%d\ngameSpeed=%d\n", allyDifficulty_,
            enemyDifficulty_, musicVol_, sfxVol_, speed_);
    fclose(f);
}

void Game::menuButtons(std::vector<MenuButton> &out) const {
    out.clear();
    const float u = ui_, cx = screenW_ * 0.5f;
    Rectf back{40 * u, screenH_ - 100 * u, 240 * u, 70 * u};

    switch (screen_) {
        case SCR_TITLE: {
            float bw = 380 * u, bh = 72 * u, gap = 20 * u, y = screenH_ * 0.42f;
            if (hasSave_) {
                // A match was saved (or the app was closed mid-match): offer it first.
                y = screenH_ * 0.32f;
                MenuButton r{{cx - bw * 0.5f, y, bw, bh}, M_RESUME, "RESUME MATCH"};
                r.selected = true;
                out.push_back(r);
                y += bh + gap;
            }
            const char *labels[3] = {"SINGLE PLAYER", "MULTIPLAYER", "SETTINGS"};
            for (int i = 0; i < 3; ++i) {
                out.push_back({{cx - bw * 0.5f, y + i * (bh + gap), bw, bh}, M_SINGLE + i, labels[i]});
            }
            break;
        }
        case SCR_SKIRMISH: {
            // Mode: [YOUR SIDE 1..7] [FFA 4] / [ENEMY SIDE 1..7] [FFA 8]. Up to 8 players in all.
            float bw = 80 * u, bh = 50 * u, gap = 8 * u, x0 = cx - 299 * u;
            bool teams = ffaPlayers_ == 0 && !customSetup_;
            for (int n = 1; n < MAX_PLAYERS; ++n) {
                float x = x0 + (n - 1) * (bw + gap);
                MenuButton y{{x, 86 * u, bw, bh}, M_YOURS + n, std::to_string(n)};
                y.selected = teams && yourSide_ == n;
                out.push_back(y);
                MenuButton e{{x, 146 * u, bw, bh}, M_ENEMIES + n, std::to_string(n)};
                e.selected = teams && enemySide_ == n;
                out.push_back(e);
            }
            float fx = x0 + 7 * (bw + gap) + 32 * u;
            for (int k = 0; k < 2; ++k) {
                int n = k == 0 ? 4 : 8;
                MenuButton f{{fx, (86 + 60 * k) * u, 150 * u, bh}, M_FFA + n, "FFA " + std::to_string(n)};
                f.selected = !customSetup_ && ffaPlayers_ == n;
                out.push_back(f);
            }
            // Eight slots in two columns of four: [color + who] [team].
            float sw = 400 * u, tw = 130 * u, rh = 62 * u, colGap = 40 * u;
            float colW = sw + 10 * u + tw, sx0 = cx - (2 * colW + colGap) * 0.5f;
            int myTeam = setup_.slots[PLAYER].team;
            for (int i = 0; i < MAX_PLAYERS; ++i) {
                const SlotSetup &s = setup_.slots[i];
                float sx = sx0 + (i / 4) * (colW + colGap), y = 222 * u + (i % 4) * 76 * u;
                std::string label;
                if (s.kind == SlotSetup::CLOSED) {
                    label = "CLOSED";
                } else if (i == PLAYER) {
                    label = "YOU";
                } else {
                    bool ally = s.team == myTeam;
                    int diff = ally ? allyDifficulty_ : enemyDifficulty_;
                    label = std::string(ally ? "CPU ALLY - " : "CPU ENEMY - ") + kDiffNames[diff];
                }
                out.push_back({{sx, y, sw, rh}, M_SLOT + i, label});
                if (s.kind != SlotSetup::CLOSED) {
                    out.push_back({{sx + sw + 10 * u, y, tw, rh}, M_TEAM + i, "TEAM " + std::to_string(s.team + 1)});
                }
            }
            out.push_back({back, M_BACK, "BACK"});
            MenuButton start{{screenW_ - 280 * u, screenH_ - 100 * u, 240 * u, 70 * u}, M_START, "START"};
            start.enabled = teamsInUse(setup_) >= 2;
            start.selected = start.enabled;
            out.push_back(start);
            break;
        }
        case SCR_MULTI: {
            float bw = 320 * u, bh = 72 * u, gap = 30 * u, y = screenH_ * 0.52f;
            MenuButton host{{cx - bw - gap * 0.5f, y, bw, bh}, M_HOST, "HOST GAME"};
            MenuButton join{{cx + gap * 0.5f, y, bw, bh}, M_JOIN, "JOIN GAME"};
            host.enabled = join.enabled = false;   // networking isn't built yet
            out.push_back(host);
            out.push_back(join);
            out.push_back({back, M_BACK, "BACK"});
            break;
        }
        case SCR_SETTINGS: {
            float bw = 200 * u, bh = 64 * u, gap = 16 * u, x0 = cx - (3 * bw + 2 * gap) * 0.5f;
            for (int d = 0; d < 3; ++d) {
                MenuButton a{{x0 + d * (bw + gap), 145 * u, bw, bh}, M_ALLY_D + d, kDiffNames[d]};
                a.selected = allyDifficulty_ == d;
                out.push_back(a);
                MenuButton e{{x0 + d * (bw + gap), 260 * u, bw, bh}, M_ENEMY_D + d, kDiffNames[d]};
                e.selected = enemyDifficulty_ == d;
                out.push_back(e);
            }
            float vx0 = cx - (4 * bw + 3 * gap) * 0.5f;
            for (int v = 0; v < 4; ++v) {
                MenuButton mu{{vx0 + v * (bw + gap), 375 * u, bw, bh}, M_MUSIC + v, kVolNames[v]};
                mu.selected = musicVol_ == v;
                out.push_back(mu);
                MenuButton so{{vx0 + v * (bw + gap), 490 * u, bw, bh}, M_SOUND + v, kVolNames[v]};
                so.selected = sfxVol_ == v;
                out.push_back(so);
            }
            out.push_back({back, M_BACK, "BACK"});
            break;
        }
        default:
            break;
    }
}

void Game::menuTap(Vec2 s) {
    std::vector<MenuButton> bs;
    menuButtons(bs);
    const MenuButton *hit = nullptr;
    for (const MenuButton &b: bs) {
        if (b.r.contains(s)) hit = &b;
    }
    if (!hit || !hit->enabled) return;
    int id = hit->id;
    sfxUi(SFX_CLICK, 0.6f);

    if (id == M_RESUME) {
        if (!loadMatch()) message("SAVED MATCH COULD NOT BE LOADED");
    } else if (id == M_SINGLE) {
        screen_ = SCR_SKIRMISH;
    } else if (id == M_MULTI) {
        screen_ = SCR_MULTI;
    } else if (id == M_SETTINGS) {
        screen_ = SCR_SETTINGS;
    } else if (id == M_BACK) {
        screen_ = SCR_TITLE;
    } else if (id == M_START) {
        MatchSetup m = setup_;
        m.allyDifficulty = allyDifficulty_;
        m.enemyDifficulty = enemyDifficulty_;
        m.seed = 0;
#ifdef SIM_FAST
        m.mapType = MAP_OPEN;                     // test runs: a fixed map type,
        m.slots[PLAYER].kind = SlotSetup::CPU;   // and a CPU in your seat too
#endif
        newGame(m);
    } else if (id >= M_YOURS && id < M_YOURS + MAX_PLAYERS) {
        yourSide_ = id - M_YOURS;
        enemySide_ = std::min(enemySide_, MAX_PLAYERS - yourSide_);   // keep it to 8 in all
        ffaPlayers_ = 0;
        customSetup_ = false;
        setup_ = teamSetup(yourSide_, enemySide_);
    } else if (id >= M_ENEMIES && id < M_ENEMIES + MAX_PLAYERS) {
        enemySide_ = id - M_ENEMIES;
        yourSide_ = std::min(yourSide_, MAX_PLAYERS - enemySide_);
        ffaPlayers_ = 0;
        customSetup_ = false;
        setup_ = teamSetup(yourSide_, enemySide_);
    } else if (id >= M_FFA && id <= M_FFA + MAX_PLAYERS) {
        ffaPlayers_ = id - M_FFA;
        customSetup_ = false;
        setup_ = ffaSetup(ffaPlayers_);
    } else if (id >= M_SLOT && id < M_SLOT + MAX_PLAYERS) {
        // Open a closed slot as a CPU on the first team that isn't yours, or close it.
        if (id - M_SLOT == PLAYER) return;   // your own slot is always open
        SlotSetup &sl = setup_.slots[id - M_SLOT];
        if (sl.kind == SlotSetup::CLOSED) {
            sl.kind = SlotSetup::CPU;
            sl.team = setup_.slots[PLAYER].team == 0 ? 1 : 0;
        } else {
            sl.kind = SlotSetup::CLOSED;
        }
        customSetup_ = true;
    } else if (id >= M_TEAM && id < M_TEAM + MAX_PLAYERS) {
        SlotSetup &sl = setup_.slots[id - M_TEAM];
        sl.team = (sl.team + 1) % MAX_PLAYERS;
        customSetup_ = true;
    } else if (id >= M_ALLY_D && id < M_ALLY_D + 3) {
        allyDifficulty_ = id - M_ALLY_D;
        saveSettings();
    } else if (id >= M_ENEMY_D && id < M_ENEMY_D + 3) {
        enemyDifficulty_ = id - M_ENEMY_D;
        saveSettings();
    } else if (id >= M_MUSIC && id < M_MUSIC + 4) {
        musicVol_ = id - M_MUSIC;
        audio::setVolumes(musicVol_, sfxVol_);
        saveSettings();
    } else if (id >= M_SOUND && id < M_SOUND + 4) {
        sfxVol_ = id - M_SOUND;
        audio::setVolumes(musicVol_, sfxVol_);
        saveSettings();
        sfxUi(SFX_READY, 0.8f);   // a sample at the new level
    }
}

void Game::renderMenuBackdrop(Draw2D &d) {
    float u = ui_;
    d.rect(0, 0, screenW_, screenH_, rgba(.02f, .03f, .07f));
    Rng r(1234);
    for (int i = 0; i < 220; ++i) {
        float x = r.f() * screenW_, y = r.f() * screenH_, s = r.range(1, 2.6f) * u;
        float tw = 0.55f + 0.45f * std::sin(realTime_ * r.range(0.5f, 2.5f) + i);
        d.rect(x, y, s, s, rgba(.8f, .85f, 1, tw));
    }
    Vec2 planet{screenW_ * 0.84f, screenH_ * 1.05f};
    float pr = screenH_ * 0.55f;
    d.circle(planet, pr * 1.04f, rgba(.3f, .5f, 1, .12f), 64);
    d.circle(planet, pr, rgba(.22f, .15f, .12f), 64);
    d.circle(planet + Vec2(-pr * 0.1f, -pr * 0.1f), pr * 0.88f, rgba(.32f, .22f, .16f), 64);
    d.circle(planet + Vec2(-pr * 0.3f, -pr * 0.35f), pr * 0.2f, rgba(.26f, .18f, .13f), 32);
}

void Game::renderMenu(Draw2D &d) {
    const float u = ui_, cx = screenW_ * 0.5f;
    const Color dim = rgba(.7f, .75f, .85f), accent = rgba(.4f, .75f, 1);
    renderMenuBackdrop(d);

    auto header = [&](const char *t) {
        d.textCentered(t, cx + 3 * u, 40 * u + 3 * u, 5 * u, rgba(0, 0, 0, .6f));
        d.textCentered(t, cx, 40 * u, 5 * u, accent);
    };

    switch (screen_) {
        case SCR_TITLE: {
            float tpx = std::min(10 * u, screenW_ / (13 * 6.f + 4));
            d.textCentered("ASTRA PUGNA", cx + 4 * u, screenH_ * 0.14f + 4 * u, tpx, rgba(0, 0, 0, .6f));
            d.textCentered("ASTRA PUGNA", cx, screenH_ * 0.14f, tpx, accent);
            d.textCentered("A REAL-TIME STRATEGY GAME", cx, screenH_ * 0.14f + 9 * tpx, 2.4f * u, rgba(.75f, .8f, .9f));
            d.textCentered("TAP: SELECT / COMMAND    HOLD + DRAG: BOX SELECT    DRAG: SCROLL    PINCH: ZOOM",
                           cx, screenH_ - 50 * u, 1.6f * u, rgba(.6f, .65f, .75f));
            break;
        }
        case SCR_SKIRMISH:
            header("SINGLE PLAYER");
            d.text("YOUR SIDE", cx - 520 * u, 104 * u, 2 * u, dim);
            d.text("ENEMY SIDE", cx - 520 * u, 164 * u, 2 * u, dim);
            d.textCentered(customSetup_ ? "CUSTOM - TAP A SLOT TO OPEN OR CLOSE IT - TAP ITS TEAM TO CHANGE SIDES"
                                        : "TAP A SLOT TO OPEN OR CLOSE IT - TAP ITS TEAM TO CHANGE SIDES",
                           cx, 530 * u, 1.6f * u, dim);
            d.textCentered("STARTS ARE RANDOM - CPU DIFFICULTY IS IN SETTINGS", cx,
                           screenH_ - 140 * u, 1.6f * u, dim);
            break;
        case SCR_MULTI:
            header("MULTIPLAYER");
            d.textCentered("UP TO 8 PLAYERS - 1V1 - 2V2 - 3V1 - 4V4 - FREE FOR ALL\nCPUS FILL ANY EMPTY SLOTS", cx,
                           screenH_ * 0.26f, 2.4f * u, kWhite);
            d.textCentered("COMING SOON", cx, screenH_ * 0.52f + 100 * u, 2.4f * u, rgba(1, .8f, .3f));
            break;
        case SCR_SETTINGS:
            header("SETTINGS");
            d.textCentered("CPU ALLY DIFFICULTY", cx, 118 * u, 2.2f * u, dim);
            d.textCentered("CPU ENEMY DIFFICULTY", cx, 233 * u, 2.2f * u, dim);
            d.textCentered("MUSIC", cx, 348 * u, 2.2f * u, dim);
            d.textCentered("SOUND EFFECTS", cx, 463 * u, 2.2f * u, dim);
            break;
        default:
            break;
    }

    std::vector<MenuButton> bs;
    menuButtons(bs);
    for (const MenuButton &b: bs) {
        bool pressed = b.enabled && numTouches_ > 0 && b.r.contains(touches_[0].cur) && b.r.contains(touches_[0].start);
        Color edge = !b.enabled ? rgba(.3f, .32f, .38f) : (b.selected ? rgba(.35f, 1, .5f) : accent);
        Color fill = pressed ? shade(edge, 0.45f) : (b.selected ? rgba(.08f, .2f, .12f, .92f) : rgba(.08f, .1f, .14f, .9f));
        d.rect(b.r, fill);
        d.rectOutline(b.r, (b.selected ? 3.5f : 2.5f) * u, edge);
        float tx = b.r.x + b.r.w * 0.5f;
        // Slot rows get a color swatch on the left.
        if (b.id >= M_SLOT && b.id < M_SLOT + MAX_PLAYERS && setup_.slots[b.id - M_SLOT].kind != SlotSetup::CLOSED) {
            float sw = b.r.h - 24 * u;
            d.rect(b.r.x + 12 * u, b.r.y + 12 * u, sw, sw, kSlotRgb[b.id - M_SLOT]);
            tx += (sw + 12 * u) * 0.5f;
        }
        float px = (b.r.h < 66 * u ? 2.4f : 3.f) * u;
        // Shrink long labels to fit.
        float w = Draw2D::textWidth(b.label, px);
        if (w > b.r.w - 40 * u) px *= (b.r.w - 40 * u) / w;
        d.textCentered(b.label, tx, b.r.y + (b.r.h - 7 * px) * 0.5f, px, b.enabled ? kWhite : rgba(.5f, .52f, .58f));
    }
}
