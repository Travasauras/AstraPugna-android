#include "Game.h"

#include <android/log.h>
#include <ctime>
#include <functional>
#include <queue>

// clang-format off
const TypeDef kTypes[T_COUNT] = {
//   name                bld    rad  tw th  hp    arm  speed  range      dmg  cd     splash sight      cost fuel sup prov time  requires        producer
    {"WORKER",           false, 9,   0, 0,  40,   0,   88,    6,         5,   1.1f,  0,     7 * TILE,  50,  0,   1,  0,   10,  T_COUNT,        T_HQ},
    {"GRUNT",            false, 9,   0, 0,  45,   0,   80,    5 * TILE,  6,   0.8f,  0,     9 * TILE,  50,  0,   1,  0,   14,  T_COUNT,        T_BARRACKS},
    {"SHARPSHOOTER",     false, 9,   0, 0,  35,   0,   72,    8 * TILE,  24,  2.4f,  0,     10 * TILE, 75,  15,  1,  0,   20,  T_COUNT,        T_BARRACKS},
    {"OFFICER",          false, 9,   0, 0,  60,   1,   80,    4 * TILE,  4,   1.0f,  0,     9 * TILE,  100, 25,  2,  0,   24,  T_FACTORY,      T_BARRACKS},
    // Rockets: triple damage to vehicles and airships, slow to reload.
    {"ROCKET TROOPER",   false, 9,   0, 0,  50,   0,   74,    6 * TILE,  10,  2.0f,  0,     9 * TILE,  75,  25,  1,  0,   20,  T_COUNT,        T_BARRACKS},
    // Medics heal nearby soldiers; unarmed.
    {"FIELD MEDIC",      false, 9,   0, 0,  45,   0,   82,    3 * TILE,  0,   0,     0,     8 * TILE,  75,  15,  1,  0,   18,  T_COUNT,        T_BARRACKS},
    // Flamers: short range, splash; extra damage to soldiers and bunkers. Can't hit airships.
    {"FLAMER",           false, 9,   0, 0,  70,   1,   76,    2.5f * TILE, 7, 0.35f, 24,    8 * TILE,  75,  25,  1,  0,   18,  T_COUNT,        T_BARRACKS},
    // Infiltrators hide when still and plant charges on structures.
    {"INFILTRATOR",      false, 9,   0, 0,  40,   0,   90,    1 * TILE,  0,   0,     0,     9 * TILE,  100, 50,  1,  0,   22,  T_ARMORY,       T_BARRACKS},
    {"TANK",             false, 15,  0, 0,  160,  1,   64,    7 * TILE,  28,  2.2f,  40,    10 * TILE, 150, 100, 3,  0,   24,  T_COUNT,        T_FACTORY},
    {"ROVER",            false, 13,  0, 0,  120,  1,   128,   0,         0,   0,     0,     9 * TILE,  100, 50,  2,  0,   18,  T_COUNT,        T_FACTORY},
    // Howitzer: very long range, must stop to fire, can't hit anything within 4 tiles or in the air.
    {"HOWITZER",         false, 14,  0, 0,  130,  1,   50,    13 * TILE, 45,  4.0f,  48,    9 * TILE,  200, 125, 3,  0,   32,  T_MACHINE_SHOP, T_FACTORY},
    // Flak crawler: anti-air only, bursts hurt every airship nearby.
    {"FLAK CRAWLER",     false, 13,  0, 0,  140,  1,   72,    7 * TILE,  14,  1.0f,  28,    10 * TILE, 125, 75,  2,  0,   22,  T_COUNT,        T_FACTORY},
    {"REPAIR RIG",       false, 13,  0, 0,  150,  1,   80,    2 * TILE,  0,   0,     0,     8 * TILE,  100, 50,  2,  0,   20,  T_COUNT,        T_FACTORY},
    {"MINE LAYER",       false, 13,  0, 0,  120,  1,   80,    0,         0,   0,     0,     8 * TILE,  125, 50,  2,  0,   22,  T_MACHINE_SHOP, T_FACTORY},
    // Airships fly over rock and buildings. The heavy gunship's bombs only hit the ground.
    // Fuel: grunts and the basic buildings are free of it, so the opening never waits on oil.
    {"SKY SCOUT",        false, 10,  0, 0,  60,   0,   170,   0,         0,   0,     0,     12 * TILE, 50,  25,  1,  0,   12,  T_COUNT,        T_AIRFIELD},
    {"LIGHT GUNSHIP",    false, 13,  0, 0,  140,  0,   130,   5 * TILE,  9,   0.8f,  0,     10 * TILE, 125, 100, 2,  0,   24,  T_COUNT,        T_AIRFIELD},
    {"HEAVY GUNSHIP",    false, 18,  0, 0,  380,  2,   70,    6 * TILE,  40,  2.6f,  40,    9 * TILE,  250, 200, 4,  0,   40,  T_COUNT,        T_AIRFIELD},
    {"AIR TRANSPORT",    false, 16,  0, 0,  220,  1,   110,   0,         0,   0,     0,     9 * TILE,  125, 100, 2,  0,   22,  T_COUNT,        T_AIRFIELD},
    // Interceptor: fast, fragile, hits airships only.
    {"INTERCEPTOR",      false, 11,  0, 0,  110,  0,   190,   6 * TILE,  16,  0.7f,  0,     11 * TILE, 100, 75,  2,  0,   18,  T_COUNT,        T_AIRFIELD},
    // Siege dirigible: huge and slow, bombards structures from long range.
    {"SIEGE DIRIGIBLE",  false, 24,  0, 0,  900,  3,   40,    11 * TILE, 90,  5.0f,  56,    10 * TILE, 400, 300, 6,  0,   60,  T_SKY_DOCK,     T_AIRFIELD},
    // Drone tender: launches and rebuilds up to four attack drones.
    {"DRONE TENDER",     false, 18,  0, 0,  350,  1,   90,    0,         0,   0,     0,     10 * TILE, 225, 150, 4,  0,   40,  T_SKY_DOCK,     T_AIRFIELD},
    // Medevac: carries soldiers and heals them on board and around it.
    {"MEDEVAC",          false, 16,  0, 0,  260,  1,   115,   0,         0,   0,     0,     9 * TILE,  150, 100, 2,  0,   26,  T_COUNT,        T_AIRFIELD},
    {"DRONE",            false, 6,   0, 0,  30,   0,   200,   3 * TILE,  4,   0.5f,  0,     6 * TILE,  0,   0,   0,  0,   0,   T_COUNT,        T_COUNT},
    {"MINE",             false, 6,   0, 0,  20,   0,   0,     0,         0,   0,     0,     1 * TILE,  0,   0,   0,  0,   0,   T_COUNT,        T_COUNT},
    {"HQ",               true,  0,   4, 4,  1500, 1,   0,     0,         0,   0,     0,     11 * TILE, 400, 0,   0,  10,  60,  T_COUNT,        T_COUNT},
    {"STORAGE FACILITY", true,  0,   2, 2,  400,  1,   0,     0,         0,   0,     0,     7 * TILE,  100, 0,   0,  8,   18,  T_COUNT,        T_COUNT},
    {"BARRACKS",         true,  0,   3, 3,  1000, 1,   0,     0,         0,   0,     0,     8 * TILE,  150, 0,   0,  0,   35,  T_STORAGE,      T_COUNT},
    {"FACTORY",          true,  0,   3, 3,  1250, 1,   0,     0,         0,   0,     0,     8 * TILE,  200, 50,  0,  0,   40,  T_BARRACKS,     T_COUNT},
    {"AIRFIELD",         true,  0,   3, 3,  1100, 1,   0,     0,         0,   0,     0,     8 * TILE,  175, 100, 0,  0,   45,  T_FACTORY,      T_COUNT},
    // Upgrade centers: research weapons and armor for one branch of the army.
    {"ARMORY",           true,  0,   3, 2,  700,  1,   0,     0,         0,   0,     0,     6 * TILE,  150, 50,  0,  0,   40,  T_BARRACKS,     T_COUNT},
    {"MACHINE SHOP",     true,  0,   3, 2,  800,  1,   0,     0,         0,   0,     0,     6 * TILE,  150, 100, 0,  0,   40,  T_FACTORY,      T_COUNT},
    {"SKY DOCK",         true,  0,   3, 2,  700,  1,   0,     0,         0,   0,     0,     6 * TILE,  150, 125, 0,  0,   40,  T_AIRFIELD,     T_COUNT},
    {"TURRET",           true,  0,   2, 2,  300,  1,   0,     7 * TILE,  12,  0.9f,  0,     10 * TILE, 100, 25,  0,  0,   22,  T_BARRACKS,     T_COUNT},
    // Bunker damage is per soldier inside: 4 soldiers = 4x damage per shot.
    {"BUNKER",           true,  0,   2, 2,  400,  1,   0,     6 * TILE,  8,   0.8f,  0,     9 * TILE,  100, 0,   0,  0,   25,  T_BARRACKS,     T_COUNT},
    // Walls block everyone; gates let your own team through.
    {"WALL",             true,  0,   1, 1,  500,  3,   0,     0,         0,   0,     0,     2 * TILE,  20,  0,   0,  0,   6,   T_COUNT,        T_COUNT},
    {"GATE",             true,  0,   1, 1,  600,  3,   0,     0,         0,   0,     0,     2 * TILE,  40,  0,   0,  0,   8,   T_COUNT,        T_COUNT},
    {"FLAK CANNON",      true,  0,   2, 2,  450,  2,   0,     9 * TILE,  18,  1.0f,  32,    11 * TILE, 125, 50,  0,  0,   25,  T_BARRACKS,     T_COUNT},
    {"RADAR TOWER",      true,  0,   2, 2,  350,  1,   0,     0,         0,   0,     0,     16 * TILE, 125, 75,  0,  0,   30,  T_FACTORY,      T_COUNT},
    {"FIELD HOSPITAL",   true,  0,   3, 2,  600,  1,   0,     0,         0,   0,     0,     7 * TILE,  150, 50,  0,  0,   30,  T_BARRACKS,     T_COUNT},
    {"REPAIR BAY",       true,  0,   3, 2,  700,  1,   0,     0,         0,   0,     0,     7 * TILE,  175, 75,  0,  0,   32,  T_FACTORY,      T_COUNT},
    {"SHIELD GENERATOR", true,  0,   2, 2,  500,  2,   0,     0,         0,   0,     0,     8 * TILE,  200, 150, 0,  0,   40,  T_MACHINE_SHOP, T_COUNT},
    {"ORBITAL UPLINK",   true,  0,   3, 3,  1200, 2,   0,     0,         0,   0,     0,     8 * TILE,  500, 400, 0,  0,   90,  T_SKY_DOCK,     T_COUNT},
    {"SMELTER",          true,  0,   2, 1,  300,  1,   0,     0,         0,   0,     0,     5 * TILE,  75,  0,   0,  0,   15,  T_COUNT,        T_COUNT},
    {"OIL REFINERY",     true,  0,   2, 2,  500,  1,   0,     0,         0,   0,     0,     7 * TILE,  100, 0,   0,  0,   25,  T_COUNT,        T_COUNT},
    {"ORE DEPOSIT",      true,  0,   2, 1,  1,    0,   0,     0,         0,   0,     0,     0,         0,   0,   0,  0,   0,   T_COUNT,        T_COUNT},
    {"CRUDE OIL",        true,  0,   2, 2,  1,    0,   0,     0,         0,   0,     0,     0,         0,   0,   0,  0,   0,   T_COUNT,        T_COUNT},
};
// clang-format on

Game::Game() : rng_((uint32_t) time(nullptr)) {
    setup_ = teamSetup(yourSide_, enemySide_);
}

// ---------------------------------------------------------------------------------------------
// Setup
// ---------------------------------------------------------------------------------------------

MatchSetup teamSetup(int yours, int enemies) {
    yours = std::max(1, std::min(yours, MAX_PLAYERS - 1));
    enemies = std::max(1, std::min(enemies, MAX_PLAYERS - yours));
    MatchSetup s;
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        SlotSetup &sl = s.slots[i];
        if (i < yours + enemies) sl.kind = i == PLAYER ? SlotSetup::HUMAN : SlotSetup::CPU;
        sl.team = i < yours ? 0 : 1;
    }
    return s;
}

MatchSetup ffaSetup(int players) {
    MatchSetup s;
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        SlotSetup &sl = s.slots[i];
        if (i < players) sl.kind = i == PLAYER ? SlotSetup::HUMAN : SlotSetup::CPU;
        sl.team = i;
    }
    return s;
}

// Adds the copies of point p (in tiles) under the map's symmetry: mirrored left/right,
// top/bottom and across the diagonals. Points on a diagonal have only four distinct copies.
static void addSiteImages(Vec2 p, float W, std::vector<MapSite> &out) {
    const MapSite img[8] = {{{p.x, p.y}, 1},         {{W - p.x, p.y}, -1},    {{p.x, W - p.y}, -1},
                            {{W - p.x, W - p.y}, 1}, {{p.y, p.x}, -1},        {{W - p.y, p.x}, 1},
                            {{p.y, W - p.x}, 1},     {{W - p.y, W - p.x}, -1}};
    for (const MapSite &s: img) {
        bool dup = false;
        for (const MapSite &o: out) dup |= dist(o.p, s.p) < 1.5f;
        if (!dup) out.push_back(s);
    }
}

void Game::newGame(const MatchSetup &setup) {
    ents_.clear();
    live_.clear();
    fx_.clear();
    shots_.clear();
    sel_.clear();
    strikes_.clear();
    gameTime_ = simAccum_ = fogTimer_ = battleHeat_ = battleHold_ = anyAlertCd_ = 0;
    for (float &c: alertCd_) c = 0;
    selfDestructArm_ = -1;
    paused_ = false;
    lastSquad_ = -1;
    for (auto &s: squads_) s.clear();
    deleteSave();   // a new match replaces any saved one
    alertCooldown_ = pingT_ = msgT_ = 0;
    mode_ = MODE_NORMAL;
    gesture_ = G_NONE;
    numTouches_ = 0;

    int players = 0;
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        const SlotSetup &s = setup.slots[i];
        pl_[i] = PlayerState();
        pl_[i].active = pl_[i].alive = s.kind != SlotSetup::CLOSED;
        pl_[i].human = s.kind == SlotSetup::HUMAN;
        pl_[i].team = s.team;
        players += pl_[i].active;
        ore_[i] = 50;
        fuel_[i] = supplyUsed_[i] = supplyCap_[i] = lost_[i] = 0;
        for (auto &line: upg_[i]) line[0] = line[1] = line[2] = 0;
        stats_[i] = MatchStats();
        armyHist_[i].clear();
    }
    static const float kIncome[3] = {0.75f, 1.0f, 1.3f};
    static const int kWave[3] = {10, 8, 7};
    static const float kFirst[3] = {360, 250, 170};
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        if (!isAI(i)) continue;
        PlayerState &p = pl_[i];
        p.difficulty = allied(i, PLAYER) ? setup.allyDifficulty : setup.enemyDifficulty;
        p.aiIncome = kIncome[p.difficulty];
        p.aiWaveSize = kWave[p.difficulty];
        p.aiFirstAttack = kFirst[p.difficulty];
        p.aiTimer = 0.06f * i;   // spread the CPUs' thinking over different frames
    }

    uint32_t seed = setup.seed ? setup.seed : rng_.next();
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        teamTarget_[i] = -1;
        teamTargetT_[i] = -1000;
        if (isAI(i)) aiRollBrain(i, seed);
    }
    generateMap(seed, setup.mapType);

    // Every player gets a random start. The map is symmetric, so all starts are equivalent.
    std::vector<int> order(starts_.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = (int) i;
    Rng cr(seed ^ 0x51ED270Bu);
    for (int i = (int) order.size() - 1; i > 0; --i) std::swap(order[i], order[cr.irange(0, i)]);
    int next = 0;
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        if (active(i)) pl_[i].corner = order[next++];
    }

    // Unused starts keep their resources and become rich expansions.
    for (const MapSite &s: starts_) placeResources(s, true);
    for (const MapSite &s: expansions_) placeResources(s, false);
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        if (active(i)) setupBase(i, pl_[i].corner);
    }

    rebuildLive();
    updateSupply();
    updateFog();
    screen_ = SCR_PLAY;
    needCenter_ = true;
    if (mapType_ == MAP_ISLAND_BASES) message("ISLAND MAP - BUILD AN AIRFIELD TO REACH THE ENEMY");
    else if (mapType_ == MAP_ISLAND_EXPANSIONS) message("SOME EXPANSIONS CAN ONLY BE REACHED BY AIR");
    else message("DESTROY ALL ENEMY STRUCTURES");
}

void Game::generateMap(uint32_t seed, int mapType) {
    mapW_ = mapH_ = 160;
    const int N = mapW_ * mapH_;
    terrain_.assign(N, 0);
    occ_.assign(N, -1);
    vis_.assign(N, 0);
    shade_.assign(N, 0);
    gCost_.assign(N, 0);
    parent_.assign(N, -1);
    openGen_.assign(N, 0);
    closedGen_.assign(N, 0);
    searchGen_ = 0;
    for (auto &v: teamVis_) v.assign(N, 0);
    for (auto &v: teamDet_) v.assign(N, 0);

    const float W = (float) mapW_, Q = W * 0.5f;
    Rng r(seed);

    // Map type: most maps are open; some wall off expansions; some wall in every base.
    if (mapType < 0) {
        float roll = r.f();
        mapType = roll < 0.55f ? MAP_OPEN : (roll < 0.8f ? MAP_ISLAND_EXPANSIONS : MAP_ISLAND_BASES);
    }
    mapType_ = mapType;
    const float kBaseWall = 20, kExpWall = 10;   // radius of the walls that make islands

    // Eight starts, two per corner, one along each edge. The corners themselves are contested
    // expansions between neighbors. With fewer than 8 players the empty starts are expansions.
    starts_.clear();
    expansions_.clear();
    addSiteImages({14, std::round(W * 0.31f)}, W, starts_);
    addSiteImages({11, 11}, W, expansions_);
    // One random expansion per eighth of the map: kept off the diagonal and the center lines
    // so its mirror images don't collide, and away from every start (farther on island-base
    // maps, so it sits outside the walls).
    float startGap = mapType == MAP_ISLAND_BASES ? 34 : 22;
    Vec2 extra{-1, -1};
    for (int tries = 0; tries < 800; ++tries) {
        Vec2 p{r.range(10, Q - 12), r.range(10, Q - 12)};
        if (p.y > p.x - 10) continue;
        bool ok = true;
        for (const MapSite &s: starts_) ok &= dist(p, s.p) >= startGap;
        for (const MapSite &s: expansions_) ok &= dist(p, s.p) >= 18;
        if (!ok) continue;
        extra = p;
        addSiteImages(p, W, expansions_);
        break;
    }
    // On expansion-island maps the corners are always islands, and the other expansions are
    // too about half the time (when they're far enough from the bases to wall off).
    bool extraIsland = false;
    if (mapType == MAP_ISLAND_EXPANSIONS && extra.x > 0) {
        bool farEnough = true;
        for (const MapSite &s: starts_) farEnough &= dist(extra, s.p) >= 26;
        extraIsland = farEnough && r.f() < 0.5f;
    }

    enum ZoneKind { Z_OPEN, Z_ISLAND, Z_START };
    struct Zone {
        float x, y, r;
        ZoneKind kind;
    };
    std::vector<Zone> zones = {{Q, Q, 6, Z_OPEN}};
    for (const MapSite &s: starts_) zones.push_back({s.p.x, s.p.y, 12, Z_START});
    for (size_t i = 0; i < expansions_.size(); ++i) {
        const MapSite &s = expansions_[i];
        bool corner = i < 4;
        bool island = mapType == MAP_ISLAND_EXPANSIONS && (corner || extraIsland);
        zones.push_back({s.p.x, s.p.y, 9, island ? Z_ISLAND : Z_OPEN});
    }

    std::vector<uint8_t> reach(N);
    auto flood = [&](int from) {
        std::fill(reach.begin(), reach.end(), 0);
        if (terrain_[from]) return;
        std::vector<int> stack = {from};
        reach[from] = 1;
        while (!stack.empty()) {
            int c = stack.back();
            stack.pop_back();
            int cx = c % mapW_, cy = c / mapW_;
            const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
            for (int k = 0; k < 4; ++k) {
                int nx = cx + dx[k], ny = cy + dy[k];
                if (!inMap(nx, ny)) continue;
                int n = idx(nx, ny);
                if (terrain_[n] || reach[n]) continue;
                reach[n] = 1;
                stack.push_back(n);
            }
        }
    };
    auto zoneIdx = [&](const Zone &z) { return idx((int) z.x, (int) z.y); };

    for (int attempt = 0; attempt < 64; ++attempt) {
        Rng rr(seed + attempt * 7919u);
        terrain_.assign(N, 0);
        occ_.assign(N, -1);

        // Everything is painted into all eight symmetric copies.
        auto paint = [&](int x, int y) {
            if (!inMap(x, y)) return;
            const int X[2] = {x, mapW_ - 1 - x}, Y[2] = {y, mapH_ - 1 - y};
            for (int a: X) {
                for (int b: Y) {
                    terrain_[idx(a, b)] = 1;
                    terrain_[idx(b, a)] = 1;
                }
            }
        };
        auto isProtected = [&](float x, float y, float pad) {
            for (const auto &z: zones) {
                if (dist({x, y}, {z.x, z.y}) < z.r + pad) return true;
            }
            return false;
        };
        // A closed rock wall, two tiles thick, around c (the map edge closes it where it's cut).
        auto wall = [&](Vec2 c, float rad) {
            int R = (int) (rad + 3);
            for (int y = (int) c.y - R; y <= (int) c.y + R; ++y) {
                for (int x = (int) c.x - R; x <= (int) c.x + R; ++x) {
                    float d = dist({x + 0.5f, y + 0.5f}, c);
                    if (d >= rad && d <= rad + 2.2f) paint(x, y);
                }
            }
        };

        for (int x = 0; x < mapW_; ++x) paint(x, 0);

        // Rock outcrops
        for (int i = 0; i < 22; ++i) {
            float cx = rr.range(3, Q + 3), cy = rr.range(3, Q + 3), rad = rr.range(1.2f, 3.6f);
            if (isProtected(cx, cy, rad + 1)) continue;
            for (int y = (int) (cy - rad - 1); y <= (int) (cy + rad + 1); ++y) {
                for (int x = (int) (cx - rad - 1); x <= (int) (cx + rad + 1); ++x) {
                    float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
                    if (dx * dx + dy * dy <= rad * rad) paint(x, y);
                }
            }
        }
        // Winding ridges that form chokes
        for (int i = 0; i < 6; ++i) {
            float x = rr.range(8, Q), y = rr.range(8, Q), ang = rr.range(0, 2 * kPi);
            int len = rr.irange(6, 16);
            for (int s = 0; s < len; ++s) {
                if (!isProtected(x, y, 2)) {
                    paint((int) x, (int) y);
                    paint((int) x + 1, (int) y);
                    paint((int) x, (int) y + 1);
                    paint((int) x + 1, (int) y + 1);
                }
                ang += rr.range(-0.45f, 0.45f);
                x += std::cos(ang);
                y += std::sin(ang);
            }
        }
        // Island walls (one call walls in every symmetric copy).
        if (mapType == MAP_ISLAND_BASES) wall(starts_[0].p, kBaseWall);
        if (mapType == MAP_ISLAND_EXPANSIONS) {
            wall(expansions_[0].p, kExpWall);
            if (extraIsland) wall(extra, kExpWall);
        }

        // Connectivity rules for this map type.
        bool ok = true;
        for (const Zone &z: zones) ok &= !terrain_[zoneIdx(z)];
        if (ok && mapType == MAP_ISLAND_BASES) {
            // The open middle must hang together; the bases must be cut off from it.
            flood(zoneIdx(zones[0]));
            for (const Zone &z: zones) ok &= (z.kind == Z_START) != (bool) reach[zoneIdx(z)];
        } else if (ok) {
            // Bases and open expansions all connected; islands cut off.
            flood(zoneIdx(zones[1]));
            for (const Zone &z: zones) ok &= (z.kind == Z_ISLAND) != (bool) reach[zoneIdx(z)];
        }
        if (!ok && attempt < 63) continue;
        break;
    }

    // Label every walkable area, and fill in pockets that hold no base, expansion or center.
    region_.assign(N, -1);
    int regions = 0;
    std::vector<int> stack;
    for (int i = 0; i < N; ++i) {
        if (terrain_[i] || region_[i] >= 0) continue;
        region_[i] = regions;
        stack = {i};
        while (!stack.empty()) {
            int c = stack.back();
            stack.pop_back();
            int cx = c % mapW_, cy = c / mapW_;
            const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
            for (int k = 0; k < 4; ++k) {
                int nx = cx + dx[k], ny = cy + dy[k];
                if (!inMap(nx, ny)) continue;
                int n = idx(nx, ny);
                if (terrain_[n] || region_[n] >= 0) continue;
                region_[n] = regions;
                stack.push_back(n);
            }
        }
        regions++;
    }
    std::vector<uint8_t> keep(regions, 0);
    for (const Zone &z: zones) {
        int rg = region_[zoneIdx(z)];
        if (rg >= 0) keep[rg] = 1;
    }
    for (int i = 0; i < N; ++i) {
        if (region_[i] >= 0 && !keep[region_[i]]) {
            terrain_[i] = 1;
            region_[i] = -1;
        }
    }
    Rng sr(seed ^ 0xA5A5A5A5u);
    for (auto &s: shade_) s = (uint8_t) (sr.next() & 0xFF);
}

int Game::regionAt(Vec2 p) const {
    int x = (int) std::floor(p.x / TILE), y = (int) std::floor(p.y / TILE);
    // A point on rock counts as the nearest walkable ground next to it.
    for (int r = 0; r <= 2; ++r) {
        for (int yy = y - r; yy <= y + r; ++yy) {
            for (int xx = x - r; xx <= x + r; ++xx) {
                if (inMap(xx, yy) && region_[idx(xx, yy)] >= 0) return region_[idx(xx, yy)];
            }
        }
    }
    return -1;
}

bool Game::reachable(Vec2 a, Vec2 b) const {
    int ra = regionAt(a);
    return ra >= 0 && ra == regionAt(b);
}

// Ore line facing away from the map center, with a crude oil well to each side.
void Game::placeResources(const MapSite &s, bool main) {
    Vec2 away = s.p - Vec2(mapW_ * 0.5f, mapH_ * 0.5f);
    float angle = std::atan2(away.y, away.x);
    if (main) placeOre(s.p.x, s.p.y, angle, 8, 5.8f, 1500);
    else placeOre(s.p.x, s.p.y, angle, 7, 6.f, 1200);
    // Two crude wells, one on each side of the ore line.
    for (float side: {1.f, -1.f}) {
        Vec2 oil = s.p + fromAngle(angle + 1.75f * side * s.hand) * 7.f;
        placeOil(oil.x, oil.y, main ? 2500 : 2000);
    }
}

void Game::placeOre(float cx, float cy, float angle, int count, float radius, int amount) {
    for (int k = 0; k < count; ++k) {
        float a = angle + (k - (count - 1) * 0.5f) * 0.34f;
        for (float rr = radius + (k % 2) * 0.8f; rr < radius + 3.5f; rr += 0.5f) {
            float fx = cx + std::cos(a) * rr, fy = cy + std::sin(a) * rr;
            int tx = (int) std::floor(fx - 1.f), ty = (int) std::floor(fy - 0.5f);
            if (tx < 1 || ty < 1 || tx + 2 > mapW_ - 1 || ty + 1 > mapH_ - 1) continue;
            if (blocked(tx, ty) || blocked(tx + 1, ty)) continue;
            int id = spawnBuilding(T_ORE, NEUTRAL, tx, ty, true);
            ents_[id].amount = amount;
            break;
        }
    }
}

void Game::placeOil(float cx, float cy, int amount) {
    // Nearest open 2x2 spot to the requested center.
    int bestX = -1, bestY = -1;
    float bestD = 1e18f;
    for (int ty = (int) cy - 5; ty <= (int) cy + 4; ++ty) {
        for (int tx = (int) cx - 5; tx <= (int) cx + 4; ++tx) {
            if (tx < 1 || ty < 1 || tx + 2 > mapW_ - 1 || ty + 2 > mapH_ - 1) continue;
            if (blocked(tx, ty) || blocked(tx + 1, ty) || blocked(tx, ty + 1) || blocked(tx + 1, ty + 1)) continue;
            float d = distSq({tx + 1.f, ty + 1.f}, {cx, cy});
            if (d < bestD) {
                bestD = d;
                bestX = tx;
                bestY = ty;
            }
        }
    }
    if (bestX < 0) return;
    int id = spawnBuilding(T_OIL, NEUTRAL, bestX, bestY, true);
    ents_[id].amount = amount;
}

void Game::setupBase(int owner, int site) {
    Vec2 c = startHome(site);
    int hq = spawnBuilding(T_HQ, owner, (int) std::lround(c.x / TILE) - 2, (int) std::lround(c.y / TILE) - 2, true);
    c = ents_[hq].pos;
    Vec2 away = c - Vec2(mapW_ * TILE * 0.5f, mapH_ * TILE * 0.5f);
    float mineralAngle = std::atan2(away.y, away.x);   // the ore line faces away from the center
    rebuildLive();   // orderGather() searches live_ for the HQ and ore
    for (int i = 0; i < 6; ++i) {
        Vec2 p = c + fromAngle(mineralAngle + (i - 2.5f) * 0.35f) * (3.f * TILE);
        int w = spawn(T_WORKER, owner, p);
        orderGather(ents_[w], -1);
    }
}

int Game::spawn(EType t, int owner, Vec2 pos) {
    Entity e;
    e.id = (int) ents_.size();
    e.type = t;
    e.owner = owner;
    e.pos = pos;
    e.dest = pos;
    e.stuckRef = pos;
    e.hp = kTypes[t].hp;
    Vec2 toCenter = Vec2(mapW_ * TILE * 0.5f, mapH_ * TILE * 0.5f) - pos;   // face the middle
    e.facing = std::atan2(toCenter.y, toCenter.x);
    ents_.push_back(std::move(e));
    return (int) ents_.size() - 1;
}

int Game::spawnBuilding(EType t, int owner, int tx, int ty, bool complete) {
    const TypeDef &td = kTypes[t];
    int id = spawn(t, owner, footprintCenter(t, tx, ty));
    Entity &e = ents_[id];
    e.tx = tx;
    e.ty = ty;
    e.complete = complete;
    e.progress = complete ? 1.f : 0.f;
    e.hp = complete ? td.hp : td.hp * 0.1f;
    if (depositFor(t) != T_COUNT && inMap(tx, ty)) {
        // Smelters and refineries cover the deposit they're built on.
        if (Entity *dep = ent(occ_[idx(tx, ty)])) {
            e.deposit = dep->id;
            dep->cover = id;
        }
    }
    for (int y = ty; y < ty + td.tilesH; ++y) {
        for (int x = tx; x < tx + td.tilesW; ++x) {
            if (inMap(x, y)) occ_[idx(x, y)] = id;
        }
    }
    return id;
}

Vec2 Game::footprintCenter(EType t, int tx, int ty) {
    return {(tx + kTypes[t].tilesW * 0.5f) * TILE, (ty + kTypes[t].tilesH * 0.5f) * TILE};
}

void Game::kill(Entity &e) {
    if (!e.alive) return;
    e.alive = false;
    e.hp = 0;
    const TypeDef &td = kTypes[e.type];
    if (Entity *v = ent(e.transport)) {
        v->passengers.erase(std::remove(v->passengers.begin(), v->passengers.end(), e.id), v->passengers.end());
    }
    if (e.type == T_AIR_TRANSPORT) {
        // Nobody survives an airship going down.
        std::vector<int> riders = e.passengers;
        e.passengers.clear();
        for (int id: riders) {
            if (Entity *p = ent(id)) {
                p->transport = -1;
                kill(*p);
            }
        }
    } else if (isTransport(e.type)) {
        // Passengers bail out of a wrecked vehicle, and a tank's driver climbs out as a marine.
        unload(e);
        if (e.type == T_TANK && active(e.owner) && pl_[e.owner].alive && !noDrivers_) {
            spawn(T_GRUNT, e.owner, e.pos + fromAngle(e.facing + kPi) * (td.radius * 0.5f));
        }
    }
    if (td.building) {
        for (int y = e.ty; y < e.ty + td.tilesH; ++y) {
            for (int x = e.tx; x < e.tx + td.tilesW; ++x) {
                if (inMap(x, y) && occ_[idx(x, y)] == e.id) occ_[idx(x, y)] = -1;
            }
        }
        // A destroyed smelter or refinery uncovers the deposit for anyone to use.
        if (Entity *dep = ent(e.deposit)) {
            dep->cover = -1;
            const TypeDef &dd = kTypes[dep->type];
            for (int y = dep->ty; y < dep->ty + dd.tilesH; ++y) {
                for (int x = dep->tx; x < dep->tx + dd.tilesW; ++x) {
                    if (inMap(x, y) && occ_[idx(x, y)] < 0) occ_[idx(x, y)] = dep->id;
                }
            }
        }
    }
    if (e.owner >= 0) lost_[e.owner]++;
    if (isDeposit(e.type)) return;
    if (e.owner >= 0 && e.type != T_MINE && e.type != T_DRONE) (td.building ? stats_[e.owner].buildingsLost : stats_[e.owner].unitsLost)++;
    if (td.building) sfxAt(SFX_EXPLODE_L, e.pos, 0.85f);
    else if (!inside(e)) sfxAt(SFX_EXPLODE_S, e.pos, isInfantry(e.type) || e.type == T_WORKER ? 0.3f : 0.7f);
    if (td.building) {
        float hx, hy;
        halfExtents(e, hx, hy);
        for (int i = 0; i < 5; ++i) {
            Vec2 p = e.pos + Vec2(rng_.range(-hx, hx), rng_.range(-hy, hy)) * 0.7f;
            addFx(FX_EXPLODE, p, p, 0.6f + rng_.f() * 0.5f, hx * rng_.range(0.6f, 1.1f),
                  rgba(1, .6f, .2f));
        }
    } else {
        addFx(FX_EXPLODE, e.pos, e.pos, 0.45f, td.radius * 2.2f, rgba(1, .55f, .2f));
    }
}

// Removes a building without counting it as a loss (a smelter whose ore ran out).
void Game::retire(Entity &e) {
    if (!e.alive) return;
    const TypeDef &td = kTypes[e.type];
    e.alive = false;
    for (int y = e.ty; y < e.ty + td.tilesH; ++y) {
        for (int x = e.tx; x < e.tx + td.tilesW; ++x) {
            if (inMap(x, y) && occ_[idx(x, y)] == e.id) occ_[idx(x, y)] = -1;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Main loop
// ---------------------------------------------------------------------------------------------

void Game::update(float dt) {
    realTime_ += dt;
    for (int &n: sfxThisFrame_) n = 0;
    updateMusic(dt);
    msgT_ -= dt;
    for (auto &f: fx_) f.t += dt;
    fx_.erase(std::remove_if(fx_.begin(), fx_.end(), [](const Fx &f) { return f.t >= f.dur; }),
              fx_.end());

    if (screen_ == SCR_PLAY) {
        // A finger held still on the map turns into a selection box.
        if (gesture_ == G_TAP && numTouches_ == 1 && realTime_ - touches_[0].t0 > 0.3f) {
            gesture_ = G_BOX;
        }
        const float kStep = 1.f / 60.f;
        if (!paused_) simAccum_ += std::min(dt, 0.1f) * (singlePlayer() ? kSpeeds[speed_] : 1.f);
#ifdef SIM_FAST
        simAccum_ += std::min(dt, 0.1f) * 7;
#endif
        while (simAccum_ >= kStep && screen_ == SCR_PLAY && !paused_) {
            step(kStep);
            simAccum_ -= kStep;
        }
    } else if (screen_ == SCR_END) {
        endTimer_ += dt;
    }
}

// Buckets every player-owned entity into coarse cells so target searches only look nearby, and
// collects officers for aura checks.
void Game::rebuildGrid() {
    gridW_ = (mapW_ + kGridCell - 1) / kGridCell;
    gridH_ = (mapH_ + kGridCell - 1) / kGridCell;
    gridHead_.assign(gridW_ * gridH_, -1);
    gridNext_.assign(ents_.size(), -1);
    officers_.clear();
    shields_.clear();
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (!e.alive || e.owner < 0) continue;
        if (e.type == T_OFFICER) officers_.push_back(id);
        if (e.type == T_SHIELD_GEN && e.complete) shields_.push_back(id);
        int gx = clampf(e.pos.x / (TILE * kGridCell), 0.f, gridW_ - 1.f);
        int gy = clampf(e.pos.y / (TILE * kGridCell), 0.f, gridH_ - 1.f);
        int c = gy * gridW_ + gx;
        gridNext_[id] = gridHead_[c];
        gridHead_[c] = id;
    }
}

void Game::rebuildLive() {
    live_.clear();
    for (size_t i = 0; i < ents_.size(); ++i) {
        if (ents_[i].alive) live_.push_back((int) i);
    }
}

#ifdef SIM_FAST
#include <chrono>
static double gProf[6];
struct ProfScope {
    int k;
    std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
    explicit ProfScope(int k_) : k(k_) {}
    ~ProfScope() { gProf[k] += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); }
};
#define PROF(k) ProfScope prof_##k(k)
#else
#define PROF(k)
#endif

void Game::step(float dt) {
    gameTime_ += dt;
    alertCooldown_ -= dt;
    anyAlertCd_ -= dt;
    for (float &c: alertCd_) c -= dt;
    pingT_ -= dt;

    rebuildLive();
    rebuildGrid();
    size_t n = live_.size();
    { PROF(0);
    for (size_t k = 0; k < n; ++k) {
        Entity &e = ents_[live_[k]];
        if (!e.alive) continue;
        if (isBuilding(e)) {
            if (!isDeposit(e.type)) updateBuilding(e, dt);
        } else {
            updateUnit(e, dt);
        }
    }
    }
    { PROF(1); updateShots(dt); }
    updateStrikes(dt);
    rebuildLive();
    { PROF(2); resolveCollisions(); }
    updateSupply();

    fogTimer_ -= dt;
    if (fogTimer_ <= 0) {
        PROF(3);
        updateFog();
        fogTimer_ = 0.1f;
    }
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        PlayerState &p = pl_[i];
        if (!isAI(i) || !p.alive) continue;
        p.aiTimer -= dt;
        if (p.aiTimer <= 0) {
            PROF(4);
            aiThink(i);
            p.aiTimer = 0.5f;
        }
    }
    if ((int) (gameTime_ / kHistoryStep) != (int) ((gameTime_ - dt) / kHistoryStep)) {
        int army[MAX_PLAYERS] = {};
        for (int id: live_) {
            const Entity &e = ents_[id];
            if (e.alive && e.owner >= 0 && !isBuilding(e) && e.type != T_WORKER) army[e.owner] += kTypes[e.type].supply;
        }
        for (int i = 0; i < MAX_PLAYERS; ++i) {
            if (active(i)) armyHist_[i].push_back((uint16_t) army[i]);
        }
    }
    checkVictory();
#ifdef SIM_FAST
    if ((int) (gameTime_ / 30) != (int) ((gameTime_ - dt) / 30)) {
        int u[MAX_PLAYERS] = {}, b[MAX_PLAYERS] = {}, w[MAX_PLAYERS] = {}, hq[MAX_PLAYERS] = {}, hqLvl[MAX_PLAYERS] = {};
        auto upgSum = [this](int p) {
            int s = 0;
            for (auto &l: upg_[p]) s += l[0] + l[1] + l[2];
            return s;
        };
        for (int id: live_) {
            const Entity &e = ents_[id];
            if (!e.alive || e.owner < 0) continue;
            hq[e.owner] += e.type == T_HQ;
            if (e.type == T_HQ) hqLvl[e.owner] = std::max(hqLvl[e.owner], e.level);
            if (isBuilding(e)) b[e.owner]++; else if (e.type == T_WORKER) w[e.owner]++; else u[e.owner]++;
        }
        __android_log_print(ANDROID_LOG_INFO, "SIMTEST", "PROF ms/30s units=%.0f (paths=%.0f) shots=%.0f coll=%.0f fog=%.0f ai=%.0f live=%d",
                            gProf[0], gProf[5], gProf[1], gProf[2], gProf[3], gProf[4], (int) live_.size());
        for (double &p: gProf) p = 0;
        for (int i = 0; i < MAX_PLAYERS; ++i) {
            if (!active(i)) continue;
            __android_log_print(ANDROID_LOG_INFO, "SIMTEST",
                                "t=%d P%d %s plan=%d [ore=%d fuel=%d sup=%d/%d w=%d army=%d bld=%d hq=%d upg=%d hqlvl=%d] wave=%d attacking=%d",
                                (int) gameTime_, i, aiStyleName(pl_[i].brain.style), (int) pl_[i].brain.plan, ore_[i], fuel_[i], supplyUsed_[i], supplyCap_[i], w[i], u[i],
                                b[i], hq[i], upgSum(i), hqLvl[i], pl_[i].aiWave, pl_[i].aiAttacking);
        }
    }
#endif
}

static const char *kSideNames[MAX_PLAYERS] = {"BLUE", "RED", "GREEN", "GOLD", "PURPLE", "ORANGE", "TEAL", "PINK"};

// A player with no structures left is out, and their remaining units self-destruct. A team
// is out when all its players are; the match ends when the local player's team is out or is
// the only one left. If you fall but your allies stand, you keep watching until it's decided.
void Game::checkVictory() {
    int buildings[MAX_PLAYERS] = {};
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (e.alive && e.owner >= 0 && isBuilding(e) && e.type != T_WALL && e.type != T_GATE) buildings[e.owner]++;
    }
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        if (active(i) && pl_[i].alive && buildings[i] == 0) eliminate(i);
    }
    bool teamAlive[MAX_PLAYERS] = {};
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        if (active(i) && pl_[i].alive) teamAlive[pl_[i].team] = true;
    }
    int teamsLeft = 0;
    for (bool t: teamAlive) teamsLeft += t;
    bool mine = teamAlive[pl_[PLAYER].team];
#ifdef SIM_FAST
    if (teamsLeft <= 1) {   // test runs play on until one team is left
#else
    if (!mine || teamsLeft <= 1) {
#endif
        victory_ = mine;
        screen_ = SCR_END;
        endTimer_ = 0;
        mode_ = MODE_NORMAL;
        paused_ = false;
        deleteSave();
        sfxUi(mine ? SFX_VICTORY : SFX_DEFEAT);
    }
}

void Game::eliminate(int owner) {
    pl_[owner].alive = false;
    for (int id: live_) {
        Entity &e = ents_[id];
        if (e.alive && e.owner == owner) kill(e);
    }
    sel_.erase(std::remove_if(sel_.begin(), sel_.end(), [this](int id) { return !ent(id); }), sel_.end());
    if (owner == PLAYER) {
        message("YOU HAVE BEEN ELIMINATED - YOUR ALLIES FIGHT ON");
    } else {
        message(std::string(kSideNames[owner]) + (allied(owner, PLAYER) ? " (ALLY)" : "") + " ELIMINATED");
    }
}

void Game::updateSupply() {
    for (int s = 0; s < MAX_PLAYERS; ++s) supplyUsed_[s] = supplyCap_[s] = 0;
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (!e.alive || e.owner < 0) continue;
        const TypeDef &td = kTypes[e.type];
        if (!td.building) {
            supplyUsed_[e.owner] += td.supply;
        } else {
            if (e.complete) supplyCap_[e.owner] += td.supplyProvided;
            for (EType q: e.queue) supplyUsed_[e.owner] += kTypes[q].supply;
        }
    }
}

void Game::updateFog() {
    bool teamUsed[MAX_PLAYERS] = {};
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        if (active(i)) teamUsed[pl_[i].team] = true;
    }
    for (int t = 0; t < MAX_PLAYERS; ++t) {
        if (!teamUsed[t]) continue;
        for (auto &v: teamVis_[t]) v = v != 0;   // in sight (2) -> explored (1); unexplored stays 0
        std::fill(teamDet_[t].begin(), teamDet_[t].end(), 0);
    }
    // Detectors (radar towers, sky scouts, command centers) reveal hidden units around them.
    for (int id: live_) {
        const Entity &e = ents_[id];
        float r = detectRadius(e.type) / TILE;
        int team = teamOf(e.owner);
        if (!e.alive || r <= 0 || team < 0 || (isBuilding(e) && !e.complete)) continue;
        int R = (int) std::ceil(r), cx = (int) (e.pos.x / TILE), cy = (int) (e.pos.y / TILE);
        for (int dy = -R; dy <= R; ++dy) {
            int y = cy + dy;
            if (y < 0 || y >= mapH_) continue;
            int half = (int) std::sqrt(std::max(0.f, r * r - (float) (dy * dy)));
            int xa = std::max(0, cx - half), xb = std::min(mapW_ - 1, cx + half);
            if (xa <= xb) std::fill(teamDet_[team].begin() + idx(xa, y), teamDet_[team].begin() + idx(xb, y) + 1, (uint8_t) 1);
        }
    }
    // Every unit and building lights up its whole team's map.
    for (int id: live_) {
        const Entity &e = ents_[id];
        int team = teamOf(e.owner);
        if (!e.alive || team < 0) continue;
        std::vector<uint8_t> &grid = teamVis_[team];
        float sight = kTypes[e.type].sight / TILE;
        if (isBuilding(e) && !e.complete) sight = std::max(3.f, sight * 0.5f);
        int R = (int) std::ceil(sight);
        int cx = (int) (e.pos.x / TILE), cy = (int) (e.pos.y / TILE);
        float r2 = sight * sight;
        for (int dy = -R; dy <= R; ++dy) {
            int y = cy + dy;
            if (y < 0 || y >= mapH_) continue;
            int half = (int) std::sqrt(std::max(0.f, r2 - (float) (dy * dy)));
            int xa = std::max(0, cx - half), xb = std::min(mapW_ - 1, cx + half);
            if (xa <= xb) std::fill(grid.begin() + idx(xa, y), grid.begin() + idx(xb, y) + 1, (uint8_t) 2);
        }
    }
    // Remember which teams have spotted each structure (it stays on their map as last seen).
    int myTeam = pl_[PLAYER].team;
    for (int id: live_) {
        Entity &e = ents_[id];
        if (!e.alive || !isBuilding(e) || teamOf(e.owner) < 0) continue;
        for (int t = 0; t < MAX_PLAYERS; ++t) {
            if (teamUsed[t] && !(e.seenBy & (1 << t)) && visibleTo(t, e)) e.seenBy |= (uint8_t) (1 << t);
        }
        e.seen = (e.seenBy >> myTeam) & 1;
    }
    vis_ = teamVis_[myTeam];
#ifdef SIM_FAST
    std::fill(vis_.begin(), vis_.end(), 1);   // test runs: show the whole map's terrain
#endif
}

bool Game::visibleTo(int team, const Entity &e) const {
    if (team < 0) return false;
    if (teamOf(e.owner) == team) return true;   // your own team is never hidden
    const std::vector<uint8_t> &grid = teamVis_[team];
    if (isBuilding(e)) {
        const TypeDef &td = kTypes[e.type];
        for (int y = e.ty; y < e.ty + td.tilesH; ++y) {
            for (int x = e.tx; x < e.tx + td.tilesW; ++x) {
                if (inMap(x, y) && grid[idx(x, y)] == 2) return true;
            }
        }
        return false;
    }
    int x = (int) (e.pos.x / TILE), y = (int) (e.pos.y / TILE);
    if (!inMap(x, y) || grid[idx(x, y)] != 2) return false;
    return !cloaked(e) || teamDet_[team][idx(x, y)] != 0;   // hidden units need a detector
}

void Game::addFx(FxKind k, Vec2 a, Vec2 b, float dur, float size, Color c) {
    if (fx_.size() > 600) return;
    fx_.push_back({k, a, b, 0, dur, size, c});
}

// Battlefield sounds play only for what your team can see, louder near the middle of the view
// and panned to where it happened. Each sound plays at most a few times a frame.
void Game::sfxAt(Sfx s, Vec2 p, float vol, float pitchIn) {
    if (screen_ != SCR_PLAY || screenW_ <= 0 || sfxThisFrame_[s] >= 3) return;
    int tx = (int) (p.x / TILE), ty = (int) (p.y / TILE);
    if (!inMap(tx, ty) || vis_.empty() || vis_[idx(tx, ty)] != 2) return;
    float x0 = cam_.x, x1 = cam_.x + screenW_ / scale_;
    float y0 = cam_.y + topH_ / scale_, y1 = cam_.y + panelY_ / scale_;
    float dx = std::max({x0 - p.x, 0.f, p.x - x1}), dy = std::max({y0 - p.y, 0.f, p.y - y1});
    float reach = (x1 - x0) * 0.6f;
    float fall = 1.f - std::sqrt(dx * dx + dy * dy) / reach;
    if (fall <= 0) return;
    // Zoomed far out, everything is a bit quieter.
    float zoom = clampf(scale_ / (1.35f * ui_), 0.45f, 1.f);
    sfxThisFrame_[s]++;
    bool gun = s == SFX_RIFLE || s == SFX_SNIPER || s == SFX_TURRET;
    static Rng sfxRng(77);   // not the match RNG: sounds must never change the simulation
    float pitch = gun ? 0.88f + 0.26f * sfxRng.f() : 1.f;
    if (pitchIn > 0) pitch = pitchIn * (gun ? 0.92f + 0.16f * sfxRng.f() : 1.f);
    audio::play(s, vol * fall * fall * (0.55f + 0.45f * zoom), ((p.x - x0) / (x1 - x0) * 2 - 1) * 0.75f, pitch);
}

void Game::sfxUi(Sfx s, float vol) {
    if (sfxThisFrame_[s]++ >= 2) return;
    audio::play(s, vol, 0);
}

// The music follows how much fighting you're in: every hit you take or deal adds heat,
// which cools over a few seconds.
void Game::updateMusic(float dt) {
    bool fighting = screen_ == SCR_PLAY && !paused_;
    if (fighting) {
        float gdt = dt * (singlePlayer() ? kSpeeds[speed_] : 1.f);
        battleHeat_ *= std::exp(-gdt / 5.f);
        battleHold_ -= gdt;
        if (battleHeat_ > 4) battleHold_ = 10;   // a few hits start the battle theme
    }
    // Battle: 0.7 and up (the battle theme), rising with how heavy the fighting is. Otherwise a
    // little tension creeps into the calm music as shots ring out.
    float x = 0;
    if (fighting) {
        x = battleHold_ > 0 ? 0.7f + 0.3f * clampf((battleHeat_ - 4) / 30.f, 0.f, 1.f)
                            : 0.3f * clampf(battleHeat_ / 4.f, 0.f, 1.f);
    }
    audio::setIntensity(x);
}

void Game::message(const std::string &m, float seconds) {
    msg_ = m;
    msgT_ = seconds;
    msgIsAlert_ = false;
}

// Sounds the alarm when you or an ally come under attack somewhere you aren't looking (your
// base always counts). The banner can be tapped to jump there, an arrow at the screen edge
// points the way, and the minimap pings it.
void Game::underAttackAlert(const Entity &t) {
    const bool mine = t.owner == PLAYER;
    if (!mine && !allied(t.owner, PLAYER)) return;
    if (!active(t.owner) || !pl_[t.owner].alive || screen_ != SCR_PLAY) return;
    if (onScreen(t.pos) && !(mine && isBuilding(t))) return;   // you can already see it
    if (alertCd_[t.owner] > 0 || anyAlertCd_ > 0) return;
    alertCd_[t.owner] = mine ? 15.f : 20.f;
    anyAlertCd_ = 3.f;
    std::string what;
    if (mine) what = isBuilding(t) ? "YOUR BASE IS UNDER ATTACK" : "YOUR FORCES ARE UNDER ATTACK";
    else what = std::string("ALLY ") + kSideNames[t.owner] + (isBuilding(t) ? "'S BASE IS UNDER ATTACK" : " IS UNDER ATTACK");
    message(what + " - TAP TO VIEW", 5.f);
    msgIsAlert_ = true;
    sfxUi(mine ? SFX_ALERT : SFX_ALLY_ALERT, 1.f);
    pingPos_ = t.pos;
    pingT_ = 6.f;
    pingOwner_ = t.owner;
}

// ---------------------------------------------------------------------------------------------
// Units
// ---------------------------------------------------------------------------------------------

void Game::updateUnit(Entity &e, float dt) {
    if (inside(e)) {
        updatePassenger(e, dt);
        return;
    }
    const TypeDef &td = kTypes[e.type];
    const bool armed = td.damage > 0;
    e.cd -= dt;
    e.repath -= dt;
    e.scan -= dt;
    e.flash = std::max(0.f, e.flash - dt);
    e.underAttack -= dt;
    e.moving = false;
    e.firing = false;

    bool workerJob = e.type == T_WORKER &&
                     (e.order == O_GATHER || e.order == O_RETURN || e.order == O_BUILD ||
                      e.order == O_CONSTRUCT || e.order == O_REPAIR);
    if (updateSpecialUnit(e, dt)) {
        // medics, rigs, mines, drones, infiltrator charges: handled
    } else if (workerJob) {
        updateWorker(e, dt);
    } else {
        switch (e.order) {
            case O_IDLE:
                if (e.type != T_WORKER && armed && e.scan <= 0) {
                    e.scan = 0.25f;
                    int t = acquire(e, td.sight);
                    if (t >= 0) {
                        e.order = O_ATTACK_MOVE;
                        e.dest = e.pos;
                        e.target = t;
                        e.path.clear();
                        e.pathIdx = 0;
                    }
                }
                break;
            case O_HOLD: {
                if (!armed) break;
                Entity *t = ent(e.target);
                if (!t || !canTarget(e, *t) || !inRange(e, *t)) {
                    t = nullptr;
                    e.target = -1;
                    if (e.scan <= 0) {
                        e.scan = 0.2f;
                        e.target = acquire(e, td.range);
                        t = ent(e.target);
                    }
                }
                if (t) fight(e, *t, dt, false);
                break;
            }
            case O_MOVE:
                if (follow(e, dt)) e.order = O_IDLE;
                break;
            case O_ATTACK_MOVE: {
                // Unarmed vehicles just drive; their passengers do the shooting.
                Entity *t = armed ? ent(e.target) : nullptr;
                if (t && (!canTarget(e, *t) || gap(e, *t) > td.sight * 1.25f)) {
                    t = nullptr;
                    e.target = -1;
                    e.path.clear();
                    e.pathIdx = 0;
                }
                if (!t && armed && e.scan <= 0) {
                    e.scan = 0.2f;
                    e.target = acquire(e, td.sight);
                    t = ent(e.target);
                    if (t) {
                        e.path.clear();
                        e.pathIdx = 0;
                    }
                }
                if (t) {
                    fight(e, *t, dt, true);
                    break;
                }
                if (e.pathIdx >= e.path.size()) {
                    if (dist(e.pos, e.dest) <= TILE * 1.5f) {
                        e.order = O_IDLE;
                        break;
                    }
                    if (e.repath <= 0) {
                        setPath(e, e.dest);
                        e.repath = 1.f;
                    }
                }
                follow(e, dt);
                break;
            }
            case O_ATTACK: {
                Entity *t = ent(e.target);
                if (!t || !canTarget(e, *t)) {
                    e.order = O_IDLE;
                    e.target = -1;
                    e.path.clear();
                    e.pathIdx = 0;
                    break;
                }
                if (armed) fight(e, *t, dt, true);
                else approach(e, *t, 3.5f * TILE, dt);   // close in so passengers can fire
                break;
            }
            case O_BOARD: {
                Entity *v = ent(e.target);
                if (!v || v->owner != e.owner || !canBoard(e.type, v->type) || !v->complete ||
                    (int) v->passengers.size() >= seatsOf(*v)) {
                    orderStop(e, false);
                    break;
                }
                if (approach(e, *v, 6.f, dt)) board(e, *v);
                break;
            }
            default:
                e.order = O_IDLE;
                break;
        }
    }

    // Stuck detection: if a moving ground unit barely makes progress, repath or give up.
    if (e.moving && !isAir(e.type)) {
        e.stuckT += dt;
        if (e.stuckT >= 0.5f) {
            float moved = dist(e.pos, e.stuckRef);
            e.stuckCount = moved < td.speed * 0.5f * 0.25f ? e.stuckCount + 1 : 0;
            e.stuckRef = e.pos;
            e.stuckT = 0;
            if (e.stuckCount >= 3) {
                e.stuckCount = 0;
                if (e.order == O_MOVE || (e.order == O_ATTACK_MOVE && e.target < 0)) {
                    if (dist(e.pos, e.dest) < TILE * 4 || ++e.repathCount > 3) {
                        e.order = O_IDLE;
                        e.path.clear();
                        e.pathIdx = 0;
                    } else {
                        setPath(e, e.dest);
                    }
                } else {
                    e.repath = 0;
                    e.path.clear();
                    e.pathIdx = 0;
                }
            }
        }
    } else {
        e.stuckT = 0;
        e.stuckCount = 0;
        e.stuckRef = e.pos;
    }
    // Infiltrators fade from view after holding still; howitzers dig in before firing.
    if (e.type == T_INFILTRATOR) e.stealthT = e.moving || e.firing ? 0.f : e.stealthT + dt;
    if (e.type == T_HOWITZER) e.deployT = e.moving ? 0.f : e.deployT + dt;
}

void Game::updatePassenger(Entity &e, float dt) {
    Entity *v = ent(e.transport);
    if (!v) {
        e.transport = -1;
        orderStop(e, false);
        return;
    }
    e.pos = v->pos;
    e.dest = v->pos;
    e.cd -= dt;
    e.scan -= dt;
    e.flash = std::max(0.f, e.flash - dt);
    e.moving = e.firing = false;
    if (v->type != T_ROVER || kTypes[e.type].damage <= 0) return;

    // Rover passengers shoot on the move, favoring whatever the driver was told to attack.
    Entity *t = nullptr;
    if (v->order == O_ATTACK) {
        t = ent(v->target);
        if (t && (!canTarget(e, *t) || !inRange(e, *t))) t = nullptr;
    }
    if (!t) {
        t = ent(e.target);
        if (t && (!canTarget(e, *t) || !inRange(e, *t))) t = nullptr;
    }
    if (!t && e.scan <= 0) {
        e.scan = 0.2f;
        t = ent(acquire(e, kTypes[e.type].range));
    }
    e.target = t ? t->id : -1;
    if (t) fight(e, *t, dt, false);
}

void Game::board(Entity &e, Entity &vehicle) {
    vehicle.passengers.push_back(e.id);
    e.transport = vehicle.id;
    e.pos = vehicle.pos;
    e.order = O_IDLE;
    e.target = -1;
    e.path.clear();
    e.pathIdx = 0;
}

void Game::unload(Entity &vehicle) {
    if (vehicle.type == T_AIR_TRANSPORT && regionAt(vehicle.pos) < 0) {
        if (vehicle.owner == PLAYER) message("FLY OVER OPEN GROUND TO UNLOAD");
        return;
    }
    float hx, hy;
    halfExtents(vehicle, hx, hy);
    float r = isBuilding(vehicle) ? std::max(hx, hy) + 14.f : unitRadius(vehicle) + 10.f;
    for (size_t i = 0; i < vehicle.passengers.size(); ++i) {
        Entity *p = ent(vehicle.passengers[i]);
        if (!p) continue;
        p->transport = -1;
        p->pos = vehicle.pos + fromAngle(vehicle.facing + kPi * 0.5f + i * kPi * 0.5f) * r;
        orderStop(*p, false);
        p->cd = 0.3f;
        pushOutOfTerrain(*p);
    }
    vehicle.passengers.clear();
}

// True when the site has no room for another worker: an ore patch holds one, a refinery two.
bool Game::mineralBusy(const Entity &m, int except) const {
    auto working = [&](int id) {
        const Entity *w = ent(id);
        return w && w->id != except && w->order == O_GATHER && w->mineral == m.id && w->work > 0;
    };
    if (m.type == T_REFINERY) return working(m.miner) && working(m.miner2);
    return working(m.miner);
}

// One of `owner`'s finished refineries with crude left under it.
bool Game::isOilSite(const Entity &m, int owner) const {
    if (!m.alive || m.type != T_REFINERY || m.owner != owner || !m.complete) return false;
    const Entity *dep = ent(m.deposit);
    return dep && dep->amount > 0;
}

// Somewhere a worker of `owner` can mine: open ore, or one of its own finished smelters.
bool Game::isOreSite(const Entity &m, int owner) const {
    if (!m.alive) return false;
    if (m.type == T_ORE) return m.cover < 0;
    if (m.type != T_SMELTER || m.owner != owner || !m.complete) return false;
    const Entity *dep = ent(m.deposit);
    return dep && dep->amount > 0;
}

int Game::findFreeOre(Vec2 p, float maxDist, int exclude, int owner) const {
    int best = -1;
    float bestD = maxDist;
    for (int id: live_) {
        const Entity &m = ents_[id];
        if (!isOreSite(m, owner) || id == exclude || mineralBusy(m, -1)) continue;
        float d = dist(p, m.pos);
        if (d < bestD) {
            bestD = d;
            best = id;
        }
    }
    return best;
}

void Game::updateWorker(Entity &e, float dt) {
    switch (e.order) {
        case O_GATHER: {
            if (e.cargo >= kCargo) {
                e.order = O_RETURN;
                e.path.clear();
                e.pathIdx = 0;
                return;
            }
            Entity *m = ent(e.mineral);
            // Ore that just got a smelter built on it: keep mining it through the smelter.
            if (m && m->type == T_ORE && m->cover >= 0 && isOreSite(ents_[m->cover], e.owner)) {
                e.mineral = m->cover;
                m = &ents_[m->cover];
            }
            if (!m || !isGatherSite(*m, e.owner)) {
                int hq = nearestHQ(e.owner, e.pos);
                e.mineral = nearestOre(hq >= 0 ? ents_[hq].pos : e.pos, 14 * TILE, e.owner);
                m = ent(e.mineral);
                e.path.clear();
                e.pathIdx = 0;
                if (!m) {
                    e.order = e.cargo > 0 ? O_RETURN : O_IDLE;
                    return;
                }
            }
            if (!approach(e, *m, 5.f, dt)) {
                e.work = 0;
                return;
            }
            Vec2 d = m->pos - e.pos;
            e.facing = std::atan2(d.y, d.x);
            const bool oil = m->type == T_REFINERY;
            if (mineralBusy(*m, e.id)) {
                // A full refinery: wait for a turn.
                if (oil) {
                    e.work = 0;
                    return;
                }
                // Someone else is mining this patch; hop to a free one nearby if there is one.
                int alt = findFreeOre(e.pos, 5 * TILE, m->id, e.owner);
                if (alt >= 0) {
                    e.mineral = alt;
                    e.path.clear();
                    e.pathIdx = 0;
                }
                e.work = 0;
                return;
            }
            if (oil) {
                // Take a free slot of the two (or keep the one we have).
                if (m->miner != e.id && m->miner2 != e.id) {
                    const Entity *w = ent(m->miner);
                    bool firstTaken = w && w->order == O_GATHER && w->mineral == m->id && w->work > 0;
                    (firstTaken ? m->miner2 : m->miner) = e.id;
                }
            } else {
                m->miner = e.id;
            }
            e.work += dt;
            bool smelter = m->type == T_SMELTER;
            if (rng_.f() < dt * 6) {
                Vec2 p = closestPoint(*m, e.pos);
                Color c = oil ? rgba(.35f, .3f, .45f) : (smelter ? rgba(1, .65f, .25f) : rgba(.85f, .6f, .4f));
                addFx(FX_SPARK, p, p, 0.12f, 4, c);
            }
            if (e.work >= (oil ? kOilTime : smelter ? kSmelterMineTime : kMineTime)) {
                Entity *dep = (smelter || oil) ? ent(m->deposit) : m;
                int take = std::min(oil ? kOilCargo : kCargo, dep->amount);
                dep->amount -= take;
                e.cargo = smelter ? (int) std::lround(take * kSmelterYield) : take;
                e.cargoFuel = oil;
                e.work = 0;
                if (m->miner == e.id) m->miner = -1;
                if (m->miner2 == e.id) m->miner2 = -1;
                if (dep->amount <= 0) {
                    if (smelter || oil) {
                        if (m->owner == PLAYER) message(oil ? "OIL DEPOSIT DEPLETED" : "ORE DEPOSIT DEPLETED");
                        retire(*m);
                    }
                    kill(*dep);
                }
                e.order = O_RETURN;
                e.path.clear();
                e.pathIdx = 0;
            }
            break;
        }
        case O_RETURN: {
            int h = nearestHQ(e.owner, e.pos);
            if (h < 0) {
                e.order = O_IDLE;
                return;
            }
            if (!approach(e, ents_[h], 6.f, dt)) return;
            {
                int &stock = e.cargoFuel ? fuel_[e.owner] : ore_[e.owner];
                (e.cargoFuel ? stats_[e.owner].fuelMined : stats_[e.owner].oreMined) += e.cargo;
                if (isAI(e.owner)) {
                    PlayerState &p = pl_[e.owner];
                    float &bank = e.cargoFuel ? p.aiFuelBank : p.aiBank;
                    bank += e.cargo * p.aiIncome;
                    int whole = (int) bank;
                    stock += whole;
                    bank -= whole;
                } else {
                    stock += e.cargo;
                }
            }
            e.cargo = 0;
            e.cargoFuel = false;
            e.order = O_GATHER;
            e.path.clear();
            e.pathIdx = 0;
            break;
        }
        case O_BUILD: {
            const TypeDef &bt = kTypes[e.buildType];
            Vec2 c = footprintCenter(e.buildType, e.bx, e.by);
            float reach = std::max(bt.tilesW, bt.tilesH) * TILE * 0.5f + 20.f;
            if (dist(e.pos, c) > reach) {
                if (e.pathIdx >= e.path.size()) {
                    if (e.repath <= 0) {
                        setPath(e, c);
                        e.repath = 1.f;
                    } else {
                        moveDirect(e, c, dt);
                    }
                }
                follow(e, dt);
                return;
            }
            bool isPlayer = e.owner == PLAYER;
            if (!canPlace(e.buildType, e.bx, e.by, e.owner)) {
                if (isPlayer) message("CAN'T BUILD THERE");
                e.order = O_IDLE;
                return;
            }
            if (bt.requires != T_COUNT && !hasComplete(e.owner, bt.requires)) {
                if (isPlayer) message(std::string("REQUIRES ") + kTypes[bt.requires].name);
                e.order = O_IDLE;
                return;
            }
            if (const char *why = lacking(e.owner, e.buildType)) {
                if (isPlayer) message(why);
                e.order = O_IDLE;
                return;
            }
            spend(e.owner, e.buildType);
            int b = spawnBuilding(e.buildType, e.owner, e.bx, e.by, false);
            orderConstruct(e, b);
            break;
        }
        case O_REPAIR: {
            // Patch up a damaged building: heals over time and costs ore as it goes (about 30% of
            // the building's price for a full repair). Several workers stack.
            Entity *b = ent(e.target);
            if (!b || b->owner != e.owner || !isBuilding(*b) || !b->complete || isDeposit(b->type) ||
                b->hp >= maxHp(*b)) {
                orderGather(e, -1);
                return;
            }
            if (!approach(e, *b, 10.f, dt)) return;
            Vec2 p = closestPoint(*b, e.pos);
            Vec2 d = p - e.pos;
            e.facing = std::atan2(d.y, d.x);
            float heal = std::min(std::max(12.f, maxHp(*b) / 45.f) * dt, maxHp(*b) - b->hp);
            e.work += heal * std::max(0.02f, 0.3f * kTypes[b->type].cost / maxHp(*b));   // ore owed
            if (e.work >= 1) {
                int pay = (int) e.work;
                if (ore_[e.owner] < pay) {
                    if (e.owner == PLAYER) message("NOT ENOUGH ORE TO REPAIR");
                    orderStop(e, false);
                    return;
                }
                ore_[e.owner] -= pay;
                e.work -= (float) pay;
            }
            b->hp += heal;
            if (rng_.f() < dt * 8) addFx(FX_SPARK, p, p, 0.15f, 5, rgba(.5f, .9f, 1));
            if (b->hp >= maxHp(*b) && b->owner == PLAYER) message(std::string(kTypes[b->type].name) + " REPAIRED");
            break;
        }
        case O_CONSTRUCT: {
            Entity *b = ent(e.target);
            if (!b || b->complete) {
                orderGather(e, -1);
                return;
            }
            if (b->builder != e.id) {
                const Entity *other = ent(b->builder);
                if (other && other->order == O_CONSTRUCT && other->target == b->id) {
                    orderGather(e, -1);
                    return;
                }
                b->builder = e.id;
            }
            if (!approach(e, *b, 10.f, dt)) return;
            const TypeDef &bt = kTypes[b->type];
            float inc = dt / bt.buildTime;
            b->progress += inc;
            b->hp = std::min(bt.hp, b->hp + bt.hp * 0.9f * inc);
            Vec2 p = closestPoint(*b, e.pos);
            Vec2 d = p - e.pos;
            e.facing = std::atan2(d.y, d.x);
            if (rng_.f() < dt * 10) addFx(FX_SPARK, p, p, 0.15f, 5, rgba(1, .85f, .4f));
            if (b->progress >= 1.f) {
                b->progress = 1.f;
                b->complete = true;
                stats_[b->owner].buildingsBuilt++;
                if (b->owner == PLAYER && b->type != T_WALL && b->type != T_GATE) {
                    message(std::string(bt.name) + " COMPLETE");
                    sfxUi(SFX_BUILT, 0.7f);
                }
                // Walls and gates: carry on to the next unbuilt foundation nearby.
                int next = -1;
                if (b->type == T_WALL || b->type == T_GATE) {
                    float bestD = (10 * TILE) * (10 * TILE);
                    for (int id: live_) {
                        const Entity &f = ents_[id];
                        if (!f.alive || f.owner != e.owner || f.complete || f.builder >= 0 ||
                            (f.type != T_WALL && f.type != T_GATE)) {
                            continue;
                        }
                        float d = distSq(f.pos, e.pos);
                        if (d < bestD) {
                            bestD = d;
                            next = id;
                        }
                    }
                }
                if (next >= 0) orderConstruct(e, next);
                else orderGather(e, isOilSite(*b, e.owner) ? b->id : -1);   // the builder starts drawing fuel
            }
            break;
        }
        default:
            break;
    }
}

// ---------------------------------------------------------------------------------------------
// Movement
// ---------------------------------------------------------------------------------------------

void Game::setPath(Entity &e, Vec2 goal) {
    if (isAir(e.type)) {
        e.path = {Vec2(clampf(goal.x, TILE, mapW_ * TILE - TILE), clampf(goal.y, TILE, mapH_ * TILE - TILE))};
    } else {
        findPath(e.pos, goal, e.path);
    }
    e.pathIdx = 0;
    e.stuckCount = 0;
    e.stuckT = 0;
    e.stuckRef = e.pos;
}

bool Game::follow(Entity &e, float dt) {
    const float speed = kTypes[e.type].speed;
    while (e.pathIdx < e.path.size()) {
        Vec2 wp = e.path[e.pathIdx];
        Vec2 d = wp - e.pos;
        float l = length(d);
        bool last = e.pathIdx + 1 == e.path.size();
        if (l <= (last ? 2.f : TILE * 0.45f)) {
            e.pathIdx++;
            continue;
        }
        float step = speed * dt;
        e.pos += d * (std::min(step, l) / l);
        e.facing = std::atan2(d.y, d.x);
        e.moving = true;
        return false;
    }
    return true;
}

void Game::moveDirect(Entity &e, Vec2 goal, float dt) {
    Vec2 d = goal - e.pos;
    float l = length(d);
    if (l < 0.5f) return;
    float step = kTypes[e.type].speed * dt;
    e.pos += d * (std::min(step, l) / l);
    e.facing = std::atan2(d.y, d.x);
    e.moving = true;
}

void Game::moveToward(Entity &e, const Entity &t, float dt, float repathInterval) {
    float r = unitRadius(e);
    Vec2 goal = t.pos;
    if (isBuilding(t)) {
        Vec2 cp = closestPoint(t, e.pos);
        goal = cp + normalize(e.pos - cp) * (r + 2.f);
    }
    if (isAir(e.type) || lineClear(e.pos, goal, r * 0.7f)) {
        e.path.clear();
        e.pathIdx = 0;
        moveDirect(e, goal, dt);
        return;
    }
    if (e.repath <= 0 || e.pathIdx >= e.path.size()) {
        if (e.repath <= 0) {
            setPath(e, t.pos);
            e.repath = repathInterval;
        }
    }
    follow(e, dt);
}

bool Game::approach(Entity &e, const Entity &t, float within, float dt) {
    if (gap(e, t) <= within) {
        e.path.clear();
        e.pathIdx = 0;
        return true;
    }
    moveToward(e, t, dt, isBuilding(t) ? 1.f : 0.4f);
    return false;
}

void Game::resolveCollisions() {
    // Unit-vs-unit separation. Mining workers ghost through other units, like the classics.
    auto ghost = [](const Entity &e) {
        return e.type == T_WORKER && (e.order == O_GATHER || e.order == O_RETURN);
    };
    auto weight = [](const Entity &e) {
        if (e.order == O_HOLD || e.firing) return 0.15f;
        return e.moving ? 0.6f : 1.f;
    };
    std::vector<int> units, solid, air;
    units.reserve(live_.size());
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (!e.alive || isBuilding(e) || inside(e) || e.type == T_MINE) continue;
        if (isAir(e.type)) {
            air.push_back(id);
        } else {
            units.push_back(id);
            if (!ghost(e)) solid.push_back(id);
        }
    }
    // Airships only nudge each other apart, gently, and stay over the map.
    for (size_t i = 0; i < air.size(); ++i) {
        Entity &a = ents_[air[i]];
        for (size_t j = i + 1; j < air.size(); ++j) {
            Entity &b = ents_[air[j]];
            float minD = (unitRadius(a) + unitRadius(b)) * 0.8f;
            Vec2 d = b.pos - a.pos;
            float d2 = lengthSq(d);
            if (d2 >= minD * minD) continue;
            float l = std::sqrt(d2);
            Vec2 n = l > 1e-3f ? d / l : fromAngle((float) (air[i] * 7 + air[j]));
            Vec2 push = n * ((minD - l) * 0.25f);
            a.pos -= push;
            b.pos += push;
        }
    }
    for (int id: air) {
        Entity &a = ents_[id];
        a.pos.x = clampf(a.pos.x, TILE * 0.5f, mapW_ * TILE - TILE * 0.5f);
        a.pos.y = clampf(a.pos.y, TILE * 0.5f, mapH_ * TILE - TILE * 0.5f);
    }
    // Bucket units by tile so each one is only checked against its neighbors. Unit radii are
    // under half a tile, so touching units are always in the same or an adjacent tile.
    collHead_.assign(mapW_ * mapH_, -1);
    collNext_.assign(solid.size(), -1);
    auto cellOf = [this](Vec2 p) {
        int x = clampf(p.x / TILE, 0.f, mapW_ - 1.f), y = clampf(p.y / TILE, 0.f, mapH_ - 1.f);
        return idx(x, y);
    };
    for (size_t i = 0; i < solid.size(); ++i) {
        int c = cellOf(ents_[solid[i]].pos);
        collNext_[i] = collHead_[c];
        collHead_[c] = (int) i;
    }
    for (size_t i = 0; i < solid.size(); ++i) {
        Entity &a = ents_[solid[i]];
        float ra = unitRadius(a);
        int c = cellOf(a.pos), cx = c % mapW_, cy = c / mapW_;
        for (int ny = std::max(cy - 1, 0); ny <= std::min(cy + 1, mapH_ - 1); ++ny) {
        for (int nx = std::max(cx - 1, 0); nx <= std::min(cx + 1, mapW_ - 1); ++nx) {
        for (int j = collHead_[idx(nx, ny)]; j >= 0; j = collNext_[j]) {
            if (j <= (int) i) continue;   // each pair once
            Entity &b = ents_[solid[j]];
            float minD = ra + unitRadius(b);
            Vec2 d = b.pos - a.pos;
            if (std::fabs(d.x) >= minD || std::fabs(d.y) >= minD) continue;
            float d2 = lengthSq(d);
            if (d2 >= minD * minD) continue;
            float l = std::sqrt(d2);
            Vec2 n = l > 1e-3f ? d / l : fromAngle((float) (solid[i] * 7 + solid[j]));
            float overlap = minD - l;
            float wa = weight(a), wb = weight(b);
            a.pos -= n * (overlap * wa / (wa + wb));
            b.pos += n * (overlap * wb / (wa + wb));
        }
        }
        }
    }
    for (int id: units) {
        pushOutOfTerrain(ents_[id]);
        pushOffGates(ents_[id]);
    }
}

void Game::pushOutOfTerrain(Entity &e) {
    float r = unitRadius(e);
    int tx = (int) std::floor(e.pos.x / TILE), ty = (int) std::floor(e.pos.y / TILE);
    if (blocked(tx, ty)) {
        int fx = tx, fy = ty;
        if (nearestFree(fx, fy, tx, ty)) {
            float lo = std::min(r, TILE * 0.5f);
            e.pos.x = clampf(e.pos.x, fx * TILE + lo, (fx + 1) * TILE - lo);
            e.pos.y = clampf(e.pos.y, fy * TILE + lo, (fy + 1) * TILE - lo);
        }
        return;
    }
    int x0 = (int) std::floor((e.pos.x - r) / TILE), x1 = (int) std::floor((e.pos.x + r) / TILE);
    int y0 = (int) std::floor((e.pos.y - r) / TILE), y1 = (int) std::floor((e.pos.y + r) / TILE);
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            if (!blocked(x, y)) continue;
            Vec2 q{clampf(e.pos.x, x * TILE, (x + 1) * TILE), clampf(e.pos.y, y * TILE, (y + 1) * TILE)};
            Vec2 d = e.pos - q;
            float l2 = lengthSq(d);
            if (l2 < r * r && l2 > 1e-4f) {
                float l = std::sqrt(l2);
                e.pos += d * ((r - l) / l);
            }
        }
    }
}

// Gates open for their own team; everyone else is pushed back as if they were walls.
void Game::pushOffGates(Entity &e) {
    float r = unitRadius(e);
    int x0 = (int) std::floor((e.pos.x - r) / TILE), x1 = (int) std::floor((e.pos.x + r) / TILE);
    int y0 = (int) std::floor((e.pos.y - r) / TILE), y1 = (int) std::floor((e.pos.y + r) / TILE);
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            if (!inMap(x, y)) continue;
            int o = occ_[idx(x, y)];
            if (o < 0 || ents_[o].type != T_GATE || allied(ents_[o].owner, e.owner)) continue;
            Vec2 q{clampf(e.pos.x, x * TILE, (x + 1) * TILE), clampf(e.pos.y, y * TILE, (y + 1) * TILE)};
            Vec2 d = e.pos - q;
            float l2 = lengthSq(d);
            if (l2 < 1e-4f) {
                // Standing inside the gate: step out the nearest side.
                Vec2 c = tileCenter(x, y), off = e.pos - c;
                if (std::fabs(off.x) > std::fabs(off.y)) e.pos.x = off.x > 0 ? (x + 1) * TILE + r : x * TILE - r;
                else e.pos.y = off.y > 0 ? (y + 1) * TILE + r : y * TILE - r;
            } else if (l2 < r * r) {
                float l = std::sqrt(l2);
                e.pos += d * ((r - l) / l);
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Combat
// ---------------------------------------------------------------------------------------------

float Game::gap(const Entity &a, const Entity &b) const {
    bool ab = isBuilding(a), bb = isBuilding(b);
    if (!ab && !bb) return dist(a.pos, b.pos) - unitRadius(a) - unitRadius(b);
    float ahx, ahy, bhx, bhy;
    halfExtents(a, ahx, ahy);
    halfExtents(b, bhx, bhy);
    if (!ab) return pointRectDist(a.pos, b.pos, bhx, bhy) - unitRadius(a);
    if (!bb) return pointRectDist(b.pos, a.pos, ahx, ahy) - unitRadius(b);
    float dx = std::max(std::fabs(a.pos.x - b.pos.x) - ahx - bhx, 0.f);
    float dy = std::max(std::fabs(a.pos.y - b.pos.y) - ahy - bhy, 0.f);
    return std::sqrt(dx * dx + dy * dy);
}

bool Game::inRange(const Entity &e, const Entity &t) const {
    float g = gap(e, t);
    return g <= kTypes[e.type].range && g >= minRange(e.type);
}

bool Game::canTarget(const Entity &e, const Entity &t) const {
    if (!t.alive || !hostile(e.owner, t.owner) || inside(t)) return false;
    if (isAir(t.type) && !hitsAir(e.type)) return false;   // most things can't aim up
    if (!isAir(t.type) && !hitsGround(e.type)) return false;   // anti-air only
    if (buildingsOnly(e.type) && !isBuilding(t)) return false;
    return visibleTo(teamOf(e.owner), t);   // nobody shoots into the fog
}

int Game::acquire(const Entity &e, float range) const {
    int best = -1;
    float bestScore = 1e9f;
    const int team = teamOf(e.owner);
    // Only the grid cells within range (plus the largest building's half-size) can hold a target.
    float reach = range + kTypes[e.type].radius + 2 * TILE + TILE;
    float cell = TILE * kGridCell;
    int x0 = std::max(0, (int) ((e.pos.x - reach) / cell)), x1 = std::min(gridW_ - 1, (int) ((e.pos.x + reach) / cell));
    int y0 = std::max(0, (int) ((e.pos.y - reach) / cell)), y1 = std::min(gridH_ - 1, (int) ((e.pos.y + reach) / cell));
    for (int gy = y0; gy <= y1; ++gy)
    for (int gx = x0; gx <= x1; ++gx)
    for (int id = gridHead_[gy * gridW_ + gx]; id >= 0; id = gridNext_[id]) {
        const Entity &t = ents_[id];
        if (!t.alive || !hostile(e.owner, t.owner) || inside(t)) continue;
        if (isAir(t.type) && !hitsAir(e.type)) continue;
        if (!isAir(t.type) && !hitsGround(e.type)) continue;
        if (buildingsOnly(e.type) && (!isBuilding(t) || isDeposit(t.type))) continue;
        float g = gap(e, t);
        if (g > range || g < minRange(e.type)) continue;
        if (!visibleTo(team, t)) continue;
        // Prefer things that shoot back, then workers, then structures.
        float score = g;
        bool shootsBack = (kTypes[t.type].damage > 0 && t.type != T_BUNKER) ||
                          ((t.type == T_ROVER || t.type == T_BUNKER) && !t.passengers.empty());
        if (t.type == T_WORKER) score += 150.f;
        else if (!shootsBack) score += 400.f;
        if (score < bestScore) {
            bestScore = score;
            best = id;
        }
    }
    return best;
}

bool Game::buffed(const Entity &e) const {
    if (isBuilding(e)) return false;
    for (int id: officers_) {
        const Entity &o = ents_[id];
        if (o.alive && o.type == T_OFFICER && o.owner == e.owner && o.id != e.id &&
            distSq(o.pos, e.pos) <= kAuraRadius * kAuraRadius) {
            return true;
        }
    }
    return false;
}

void Game::fight(Entity &e, Entity &t, float dt, bool canMove) {
    if (minRange(e.type) > 0 && gap(e, t) < minRange(e.type)) {
        // Too close for the howitzer: back off.
        if (canMove) moveDirect(e, e.pos + normalize(e.pos - t.pos) * (2 * TILE), dt);
        return;
    }
    if (inRange(e, t)) {
        e.path.clear();
        e.pathIdx = 0;
        Vec2 d = t.pos - e.pos;
        e.facing = std::atan2(d.y, d.x);
        e.firing = true;
        if (e.type == T_HOWITZER && e.deployT < kDeployTime) return;   // still digging in
        if (e.cd <= 0) {
            fire(e, t);
            e.cd = kTypes[e.type].cooldown * (buffed(e) ? kAuraCooldown : 1.f);
        }
    } else if (canMove) {
        moveToward(e, t, dt, 0.5f);
    }
}

void Game::fire(Entity &e, Entity &t) {
    const TypeDef &td = kTypes[e.type];
    Vec2 aim = isBuilding(t) ? closestPoint(t, e.pos) : t.pos;
    Vec2 dir = normalize(aim - e.pos);
    float off = isBuilding(e) ? 16.f : td.radius + 7.f;
    Vec2 muzzle = e.pos + dir * off;
    float d = dist(muzzle, aim);
    float dmg = td.damage * (buffed(e) ? kAuraDamage : 1.f) * weaponMult(e);
    if (e.type == T_BUNKER) dmg = td.damage * (float) e.passengers.size() * weaponMult(e);
    switch (e.type) {
        case T_ROCKET: sfxAt(SFX_ROCKET, e.pos, 0.7f); break;
        case T_FLAMER: sfxAt(SFX_FLAME, e.pos, 0.6f); break;
        case T_HOWITZER: sfxAt(SFX_CANNON, e.pos, 1.f, 0.7f); break;
        case T_FLAK:
        case T_FLAK_CANNON: sfxAt(SFX_FLAK, e.pos, 0.75f); break;
        case T_INTERCEPTOR: sfxAt(SFX_RIFLE, e.pos, 0.6f, 1.3f); break;
        case T_DRONE: sfxAt(SFX_RIFLE, e.pos, 0.3f, 1.7f); break;
        case T_GRUNT:
        case T_OFFICER:
        case T_AIR_LIGHT: sfxAt(SFX_RIFLE, e.pos, 0.55f); break;
        case T_BUNKER: sfxAt(SFX_RIFLE, e.pos, 0.8f); break;
        case T_SNIPER: sfxAt(SFX_SNIPER, e.pos, 0.75f); break;
        case T_TANK: sfxAt(SFX_CANNON, e.pos, 0.8f); break;
        case T_TURRET: sfxAt(SFX_TURRET, e.pos, 0.7f); break;
        default: break;
    }
    switch (e.type) {
        case T_WORKER:
            addFx(FX_SPARK, aim, aim, 0.15f, 6, rgba(1, .9f, .4f));
            damage(t, dmg, e.id);
            break;
        case T_GRUNT:
        case T_OFFICER: {
            Vec2 jitter{rng_.range(-4, 4), rng_.range(-4, 4)};
            addFx(FX_TRACER, muzzle, aim + jitter, 0.07f, 1.5f, rgba(1, .95f, .55f));
            addFx(FX_FLASH, muzzle, muzzle, 0.05f, 4, rgba(1, .9f, .5f));
            damage(t, dmg, e.id);
            break;
        }
        case T_SNIPER:
            addFx(FX_TRACER, muzzle, aim, 0.18f, 2.2f, rgba(.75f, .95f, 1));
            addFx(FX_FLASH, muzzle, muzzle, 0.08f, 6, rgba(.8f, .95f, 1));
            addFx(FX_SPARK, aim, aim, 0.15f, 6, rgba(.8f, .95f, 1));
            damage(t, dmg, e.id);
            break;
        case T_AIR_LIGHT: {
            // Twin guns under the gondola.
            for (int k = -1; k <= 1; k += 2) {
                Vec2 m = muzzle + Vec2(-dir.y, dir.x) * (4.f * k);
                Vec2 jitter{rng_.range(-4, 4), rng_.range(-4, 4)};
                addFx(FX_TRACER, m, aim + jitter, 0.06f, 1.5f, rgba(1, .9f, .5f));
            }
            addFx(FX_FLASH, muzzle, muzzle, 0.05f, 5, rgba(1, .9f, .5f));
            damage(t, dmg, e.id);
            break;
        }
        case T_AIR_HEAVY:
            // A bomb dropped from the belly: falls straight onto the target point.
            shots_.push_back({e.pos, aim, 0, 0.45f, -1, e.owner, e.id, dmg, td.splash});
            break;
        case T_DIRIGIBLE:
            // A heavy bomb lobbed from far off.
            shots_.push_back({e.pos, aim, 0, std::max(0.7f, d / 300.f), -1, e.owner, e.id, dmg, td.splash});
            break;
        case T_ROCKET:
            shots_.push_back({muzzle, aim, 0, std::max(0.15f, d / 480.f), t.id, e.owner, e.id, dmg, 0});
            addFx(FX_FLASH, muzzle, muzzle, 0.08f, 7, rgba(1, .7f, .3f));
            break;
        case T_FLAMER: {
            for (int k = 0; k < 4; ++k) {
                Vec2 j{rng_.range(-8, 8), rng_.range(-8, 8)};
                addFx(FX_TRACER, muzzle, aim + j, 0.18f, 5.f, rgba(1, .45f + .1f * k, .1f));
            }
            addFx(FX_FLASH, aim, aim, 0.2f, td.splash * 0.7f, rgba(1, .5f, .15f));
            splashDamage(aim, td.splash, dmg, e.owner, e.id);
            break;
        }
        case T_HOWITZER:
            shots_.push_back({muzzle, aim, 0, std::max(0.6f, d / 330.f), -1, e.owner, e.id, dmg, td.splash});
            addFx(FX_FLASH, muzzle, muzzle, 0.14f, 13, rgba(1, .8f, .4f));
            break;
        case T_FLAK:
        case T_FLAK_CANNON: {
            Shot s{muzzle, aim, 0, std::max(0.1f, d / 700.f), -1, e.owner, e.id, dmg, td.splash};
            s.air = true;
            shots_.push_back(s);
            addFx(FX_FLASH, muzzle, muzzle, 0.07f, 7, rgba(1, .9f, .6f));
            break;
        }
        case T_INTERCEPTOR:
            for (int k = -1; k <= 1; k += 2) {
                Vec2 m = muzzle + Vec2(-dir.y, dir.x) * (3.f * k);
                addFx(FX_TRACER, m, aim, 0.06f, 1.6f, rgba(.6f, 1, .9f));
            }
            damage(t, dmg, e.id);
            break;
        case T_DRONE:
            addFx(FX_TRACER, muzzle, aim, 0.05f, 1.2f, rgba(1, .9f, .6f));
            damage(t, dmg, e.id);
            break;
        case T_TANK:
            shots_.push_back({muzzle, aim, 0, std::max(0.12f, d / 650.f), -1, e.owner, e.id,
                              dmg, td.splash});
            addFx(FX_FLASH, muzzle, muzzle, 0.1f, 9, rgba(1, .8f, .4f));
            break;
        case T_TURRET:
            shots_.push_back({muzzle, aim, 0, std::max(0.08f, d / 900.f), t.id, e.owner, e.id,
                              dmg, 0});
            addFx(FX_FLASH, muzzle, muzzle, 0.06f, 6, rgba(.6f, .9f, 1));
            break;
        case T_BUNKER:
            // One tracer per soldier firing out of the slits.
            for (size_t i = 0; i < e.passengers.size(); ++i) {
                Vec2 m = muzzle + Vec2(rng_.range(-10, 10), rng_.range(-10, 10));
                Vec2 jitter{rng_.range(-5, 5), rng_.range(-5, 5)};
                addFx(FX_TRACER, m, aim + jitter, 0.07f, 1.5f, rgba(1, .95f, .55f));
                addFx(FX_FLASH, m, m, 0.05f, 4, rgba(1, .9f, .5f));
            }
            damage(t, dmg, e.id);
            break;
        default:
            break;
    }
}

void Game::updateShots(float dt) {
    for (size_t i = 0; i < shots_.size();) {
        Shot &s = shots_[i];
        s.t += dt;
        if (s.t < s.dur) {
            ++i;
            continue;
        }
        Shot hit = s;
        shots_[i] = shots_.back();
        shots_.pop_back();
        Entity *tgt = ent(hit.target);
        if (hit.bomb) {
            if (tgt) {
                addFx(FX_EXPLODE, hit.to, hit.to, 0.7f, 30, rgba(1, .6f, .2f));
                sfxAt(SFX_EXPLODE_L, hit.to, 0.8f);
                damage(*tgt, hit.damage, hit.attacker);
            }
        } else if (hit.air) {
            addFx(FX_EXPLODE, hit.to, hit.to, 0.3f, hit.splash * 0.8f, rgba(.9f, .85f, .7f));
            splashAir(hit.to, hit.splash, hit.damage, hit.owner, hit.attacker);
        } else if (hit.splash > 0) {
            addFx(FX_EXPLODE, hit.to, hit.to, 0.4f, hit.splash, rgba(1, .7f, .25f));
            sfxAt(SFX_EXPLODE_S, hit.to, 0.45f);
            splashDamage(hit.to, hit.splash, hit.damage, hit.owner, hit.attacker);
        } else if (tgt) {
            Vec2 p = isBuilding(*tgt) ? hit.to : tgt->pos;
            addFx(FX_EXPLODE, p, p, 0.2f, 7, rgba(.6f, .9f, 1));
            damage(*tgt, hit.damage, hit.attacker);
        }
    }
}

void Game::splashDamage(Vec2 p, float radius, float amount, int owner, int attacker) {
    for (int id: live_) {
        Entity &e = ents_[id];
        if (!e.alive || !hostile(owner, e.owner) || inside(e) || isAir(e.type)) continue;
        float d;
        if (isBuilding(e)) {
            float hx, hy;
            halfExtents(e, hx, hy);
            d = pointRectDist(p, e.pos, hx, hy);
        } else {
            d = std::max(0.f, dist(p, e.pos) - unitRadius(e));
        }
        if (d <= radius) damage(e, d <= radius * 0.4f ? amount : amount * 0.5f, attacker);
    }
}

void Game::damage(Entity &t, float amount, int attacker) {
    if (!t.alive) return;
    if (attacker >= 0 && attacker < (int) ents_.size()) amount *= damageBonus(ents_[attacker].type, t.type);
    amount *= shieldFactor(t);
    float armor = armorOf(t) + upgradeArmor(t) + (buffed(t) ? kAuraArmor : 0.f);
    t.hp -= std::max(0.5f, amount - armor);
    t.flash = 0.12f;
    t.underAttack = 3.f;
    // Whoever fired gets the credit, even if it has died since (a shell still in the air).
    Entity *shooter = attacker >= 0 && attacker < (int) ents_.size() ? &ents_[attacker] : nullptr;
    if (shooter && hostile(shooter->owner, t.owner)) {
        // Fighting you're in drives the music hardest; your allies' fights count for half.
        if (t.owner == PLAYER || shooter->owner == PLAYER) battleHeat_ = std::min(60.f, battleHeat_ + 1);
        else if (allied(t.owner, PLAYER) || allied(shooter->owner, PLAYER)) battleHeat_ = std::min(60.f, battleHeat_ + 0.5f);
        underAttackAlert(t);
    }
    if (t.hp <= 0) {
        if (shooter && hostile(shooter->owner, t.owner)) {
            shooter->kills++;
            (isBuilding(t) ? stats_[shooter->owner].razed : stats_[shooter->owner].kills)++;
        }
        kill(t);
        return;
    }
    // Idle soldiers shot from beyond their sight walk toward the shooter.
    const Entity *a = ent(attacker);
    if (a && !isBuilding(t) && t.type != T_WORKER && kTypes[t.type].damage > 0 && t.order == O_IDLE &&
        (!isAir(a->type) || hitsAir(t.type))) {
        t.order = O_ATTACK_MOVE;
        t.dest = a->pos;
        t.target = -1;
        t.path.clear();
        t.pathIdx = 0;
        t.repath = 0;
    }
}

// ---------------------------------------------------------------------------------------------
// Buildings
// ---------------------------------------------------------------------------------------------

void Game::updateBuilding(Entity &e, float dt) {
    const TypeDef &td = kTypes[e.type];
    e.flash = std::max(0.f, e.flash - dt);
    e.underAttack -= dt;
    if (!e.complete) return;
    updateSpecialBuilding(e, dt);


    if (e.upgrading) {
        e.trainT += dt;
        if (e.trainT >= e.upgradeTime) {
            e.upgrading = false;
            e.trainT = 0;
            if (e.research) {
                static const char *kLine[U_LINES] = {"TROOP", "VEHICLE", "AIRSHIP"};
                int line = researchLine(e.type);
                int level = ++upg_[e.owner][line][e.research - 1];
                if (e.owner == PLAYER) {
                    static const char *kKind[4] = {"", " WEAPONS ", " ARMOR ", " CARGO BAY "};
                    message(std::string(kLine[line]) + kKind[e.research] + std::to_string(level) + " COMPLETE");
                }
                e.research = 0;
            } else {
                e.level++;
                e.hp += fortifyHp(e.type);
                if (e.owner == PLAYER) {
                    message(std::string(td.name) + (e.type == T_HQ ? " REINFORCED TO LEVEL " : " FORTIFIED TO LEVEL ") +
                            std::to_string(e.level));
                }
            }
        }
    }

    // Bunkers only shoot with soldiers inside.
    if (td.damage > 0 && (e.type != T_BUNKER || !e.passengers.empty())) {
        e.cd -= dt;
        e.scan -= dt;
        Entity *t = ent(e.target);
        if (!t || !canTarget(e, *t) || !inRange(e, *t)) {
            t = nullptr;
            e.target = -1;
            if (e.scan <= 0) {
                e.scan = 0.2f;
                e.target = acquire(e, td.range);
                t = ent(e.target);
            }
        }
        if (t) {
            Vec2 d = t->pos - e.pos;
            e.facing = std::atan2(d.y, d.x);
            if (e.cd <= 0) {
                fire(e, *t);
                e.cd = td.cooldown;
            }
        }
    }

    if (!e.queue.empty()) {
        EType u = e.queue.front();
        e.trainT += dt;
        if (e.trainT >= kTypes[u].buildTime) {
            e.queue.erase(e.queue.begin());
            e.trainT = 0;
            spawnTrained(e, u);
        }
    }
}

void Game::spawnTrained(Entity &b, EType t) {
    const TypeDef &bt = kTypes[b.type];
    Vec2 want = b.hasRally ? b.rally : b.pos + Vec2(0, bt.tilesH * TILE);
    int bestX = -1, bestY = -1;
    float bestD = 1e18f;
    for (int y = b.ty - 1; y <= b.ty + bt.tilesH; ++y) {
        for (int x = b.tx - 1; x <= b.tx + bt.tilesW; ++x) {
            bool edge = x == b.tx - 1 || x == b.tx + bt.tilesW || y == b.ty - 1 || y == b.ty + bt.tilesH;
            if (!edge || blocked(x, y)) continue;
            float d = distSq(tileCenter(x, y), want);
            if (d < bestD) {
                bestD = d;
                bestX = x;
                bestY = y;
            }
        }
    }
    Vec2 p = bestX >= 0 ? tileCenter(bestX, bestY) : b.pos + Vec2(0, bt.tilesH * TILE * 0.5f + 12);
    int owner = b.owner;
    bool hasRally = b.hasRally;
    Vec2 rally = b.rally;
    int rallyTarget = b.rallyTarget;
    int id = spawn(t, owner, p);
    Entity &n = ents_[id];
    stats_[owner].unitsBuilt++;
    if (owner == PLAYER) sfxUi(SFX_READY, 0.6f);
    Vec2 d = want - p;
    n.facing = std::atan2(d.y, d.x);
    if (t == T_WORKER) {
        const Entity *m = ent(rallyTarget);
        bool ore = m && isGatherSite(*m, owner);
        if (hasRally && !ore) orderMove(n, rally, false);
        else orderGather(n, ore ? rallyTarget : -1);
    } else if (hasRally) {
        orderMove(n, rally, false);
    }
}

bool Game::tryTrain(Entity &b, EType t) {
    const TypeDef &td = kTypes[t];
    bool isPlayer = b.owner == PLAYER;
    if (!b.complete) return false;
    if (b.queue.size() >= 5) {
        if (isPlayer) message("QUEUE IS FULL");
        return false;
    }
    if (const char *why = lacking(b.owner, t)) {
        if (isPlayer) message(why);
        return false;
    }
    if (supplyUsed_[b.owner] + td.supply > supplyCap_[b.owner]) {
        if (isPlayer) {
            message("NOT ENOUGH SUPPLY - BUILD STORAGE");
        }
        return false;
    }
    spend(b.owner, t);
    supplyUsed_[b.owner] += td.supply;
    b.queue.push_back(t);
    return true;
}

bool Game::tryFortify(Entity &b) {
    bool isPlayer = b.owner == PLAYER;
    if (!b.complete || b.upgrading || b.level >= maxFortify(b.type)) return false;
    int cost = fortifyCost(b.type, b.level);
    if (ore_[b.owner] < cost) {
        if (isPlayer) message("NOT ENOUGH ORE");
        return false;
    }
    ore_[b.owner] -= cost;
    b.upgrading = true;
    b.research = 0;
    b.trainT = 0;
    b.upgradeTime = fortifyTime(b.type);
    return true;
}

const char *Game::researchBlocked(const Entity &b, int kind) const {
    int line = researchLine(b.type);
    if (line < 0 || !b.complete || kind < UK_WEAPONS || kind > UK_CARGO) return "NOT AVAILABLE";
    if (kind == UK_CARGO && line != U_AIR) return "NOT AVAILABLE";
    int next = upg_[b.owner][line][kind - 1] + 1;
    if (next > kMaxUpgrade) return "MAX LEVEL";
    if (b.upgrading) return "BUSY";
    for (int id: live_) {   // the same research can't run in two buildings at once
        const Entity &o = ents_[id];
        if (o.alive && o.owner == b.owner && o.type == b.type && o.upgrading && o.research == kind) return "IN PROGRESS";
    }
    if (ore_[b.owner] < upgradeOre(next)) return "NOT ENOUGH ORE";
    if (fuel_[b.owner] < upgradeFuel(line, next)) return "NOT ENOUGH FUEL";
    return nullptr;
}

bool Game::tryResearch(Entity &b, int kind) {
    if (const char *why = researchBlocked(b, kind)) {
        if (b.owner == PLAYER) message(why);
        return false;
    }
    int line = researchLine(b.type);
    int next = upg_[b.owner][line][kind - 1] + 1;
    ore_[b.owner] -= upgradeOre(next);
    fuel_[b.owner] -= upgradeFuel(line, next);
    b.upgrading = true;
    b.research = kind;
    b.trainT = 0;
    b.upgradeTime = upgradeTime(next);
    return true;
}

float Game::weaponMult(const Entity &e) const {
    int line = upgradeLineOf(e.type);
    if (line < 0 || e.owner < 0) return 1.f;
    return 1.f + kWeaponBonus * upg_[e.owner][line][0];
}

int Game::upgradeArmor(const Entity &e) const {
    int line = upgradeLineOf(e.type);
    if (line < 0 || e.owner < 0 || isBuilding(e)) return 0;
    return upg_[e.owner][line][1];
}

// The command center blows itself up: every unit within the blast dies (anyone's, including
// soldiers in bunkers and passengers in vehicles), every other building in it is left at 10% HP.
void Game::selfDestruct(Entity &hq) {
    if (!hq.alive || hq.type != T_HQ || !hq.complete) return;
    const Vec2 c = hq.pos;
    std::vector<int> victims;
    for (int id: live_) {
        Entity &e = ents_[id];
        if (!e.alive || e.id == hq.id || e.owner < 0) continue;
        if (!isBuilding(e)) {
            if (dist(e.pos, c) <= kSelfDestructRadius) victims.push_back(id);
            continue;
        }
        float hx, hy;
        halfExtents(e, hx, hy);
        if (pointRectDist(c, e.pos, hx, hy) > kSelfDestructRadius) continue;
        e.hp = std::min(e.hp, maxHp(e) * 0.1f);
        e.flash = 0.4f;
        e.underAttack = 3;
    }
    noDrivers_ = true;
    for (int id: victims) {
        if (hostile(hq.owner, ents_[id].owner)) {
            hq.kills++;
            stats_[hq.owner].kills++;
        }
        kill(ents_[id]);
    }
    noDrivers_ = false;
    sfxAt(SFX_EXPLODE_L, c, 1.f);
    if (hq.owner == PLAYER) battleHeat_ = 60;
    // Fireball and a ring of blasts.
    addFx(FX_FLASH, c, c, 0.5f, kSelfDestructRadius * 0.6f, rgba(1, .9f, .6f));
    addFx(FX_EXPLODE, c, c, 1.3f, kSelfDestructRadius * 0.35f, rgba(1, .6f, .2f));
    for (int k = 0; k < 28; ++k) {
        Vec2 p = c + fromAngle(k * 0.2244f + rng_.range(-0.1f, 0.1f)) * (kSelfDestructRadius * rng_.range(0.25f, 1.f));
        addFx(FX_EXPLODE, p, p, 0.6f + rng_.f() * 0.7f, rng_.range(22, 48), rgba(1, .55f, .2f));
    }
    if (hq.owner == PLAYER) message("COMMAND CENTER SELF-DESTRUCTED");
    kill(hq);
}

// ---------------------------------------------------------------------------------------------
// Orders
// ---------------------------------------------------------------------------------------------

void Game::orderMove(Entity &e, Vec2 p, bool attackMove) {
    e.order = attackMove ? O_ATTACK_MOVE : O_MOVE;
    e.dest = p;
    e.target = -1;
    e.repathCount = 0;
    e.repath = 1.f;
    setPath(e, p);
}

void Game::orderAttack(Entity &e, int target) {
    e.order = O_ATTACK;
    e.target = target;
    e.path.clear();
    e.pathIdx = 0;
    e.repath = 0;
}

void Game::orderGather(Entity &e, int mineral) {
    if (e.type != T_WORKER) return;
    if (mineral < 0) {
        int hq = nearestHQ(e.owner, e.pos);
        mineral = nearestOre(hq >= 0 ? ents_[hq].pos : e.pos, 16 * TILE, e.owner);
    }
    e.order = mineral >= 0 || e.cargo > 0 ? O_GATHER : O_IDLE;
    e.mineral = mineral;
    e.target = -1;
    e.work = 0;
    e.repath = 0;
    e.path.clear();
    e.pathIdx = 0;
}

void Game::orderBuild(Entity &e, EType t, int tx, int ty) {
    e.order = O_BUILD;
    e.buildType = t;
    e.bx = tx;
    e.by = ty;
    e.target = -1;
    e.repath = 0;
    e.path.clear();
    e.pathIdx = 0;
}

void Game::orderConstruct(Entity &e, int building) {
    e.order = O_CONSTRUCT;
    e.target = building;
    e.repath = 0;
    e.path.clear();
    e.pathIdx = 0;
    ents_[building].builder = e.id;
}

void Game::orderBoard(Entity &e, int vehicle) {
    if ((!isInfantry(e.type) && e.type != T_WORKER) || inside(e)) return;
    e.order = O_BOARD;
    e.target = vehicle;
    e.repath = 0;
    e.path.clear();
    e.pathIdx = 0;
}

void Game::orderRepair(Entity &e, int building) {
    if (e.type != T_WORKER) return;
    e.order = O_REPAIR;
    e.target = building;
    e.work = 0;
    e.repath = 0;
    e.path.clear();
    e.pathIdx = 0;
}

void Game::orderStop(Entity &e, bool hold) {
    e.order = hold ? O_HOLD : O_IDLE;
    e.target = -1;
    e.path.clear();
    e.pathIdx = 0;
    e.dest = e.pos;
}

// ---------------------------------------------------------------------------------------------
// Queries
// ---------------------------------------------------------------------------------------------

bool Game::hasComplete(int owner, EType t) const {
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (e.alive && e.owner == owner && e.type == t && e.complete) return true;
    }
    return false;
}

int Game::nearestHQ(int owner, Vec2 p) const {
    int best = -1;
    float bestD = 1e18f;
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (!e.alive || e.owner != owner || e.type != T_HQ || !e.complete) continue;
        float d = distSq(p, e.pos);
        if (d < bestD) {
            bestD = d;
            best = id;
        }
    }
    return best;
}

int Game::nearestOre(Vec2 p, float maxDist, int owner) const {
    int best = -1;
    float bestD = maxDist * maxDist;
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (!isOreSite(e, owner)) continue;
        // Smelter ore pays better, so treat it as a bit closer.
        float d = distSq(p, e.pos) * (e.type == T_SMELTER ? 0.6f : 1.f);
        if (d < bestD) {
            bestD = d;
            best = id;
        }
    }
    return best;
}

// The uncovered deposit of type t nearest to w (within about a tile of its edge), or -1.
int Game::depositAt(EType t, Vec2 w) const {
    int best = -1;
    float bestD = TILE * 1.2f;
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (!e.alive || e.type != t || e.cover >= 0) continue;
        float hx, hy;
        halfExtents(e, hx, hy);
        float d = pointRectDist(w, e.pos, hx, hy);
        if (d < bestD) {
            bestD = d;
            best = id;
        }
    }
    return best;
}

const char *Game::lacking(int owner, EType t) const {
    if (ore_[owner] < kTypes[t].cost) return "NOT ENOUGH ORE";
    if (fuel_[owner] < kTypes[t].fuel) return "NOT ENOUGH FUEL - BUILD AN OIL REFINERY";
    return nullptr;
}

void Game::spend(int owner, EType t, int sign) {
    ore_[owner] -= sign * kTypes[t].cost;
    fuel_[owner] -= sign * kTypes[t].fuel;
}

bool Game::canPlace(EType t, int tx, int ty, int owner) const {
    const TypeDef &td = kTypes[t];
    if (tx < 1 || ty < 1 || tx + td.tilesW > mapW_ - 1 || ty + td.tilesH > mapH_ - 1) return false;
    EType dep = depositFor(t);
    if (dep != T_COUNT) {
        // Must sit exactly on an uncovered deposit of the right kind.
        const Entity *d = ent(occ_[idx(tx, ty)]);
        if (!d || d->type != dep || d->cover >= 0 || d->tx != tx || d->ty != ty) return false;
        return explored(teamOf(owner), tx, ty);
    }
    for (int y = ty; y < ty + td.tilesH; ++y) {
        for (int x = tx; x < tx + td.tilesW; ++x) {
            if (solid(x, y)) return false;
            if (!explored(teamOf(owner), x, y)) return false;
        }
    }
    // Enemy units standing on the site block it; friendly ones get shoved aside.
    Vec2 c = footprintCenter(t, tx, ty);
    float hx = td.tilesW * TILE * 0.5f, hy = td.tilesH * TILE * 0.5f;
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (!e.alive || isBuilding(e) || e.owner == owner || inside(e) || isAir(e.type)) continue;
        if (pointRectDist(e.pos, c, hx, hy) < unitRadius(e)) return false;
    }
    if (t == T_HQ) {
        // Keep command centers a few tiles away from resource deposits.
        for (int y = ty - 3; y < ty + td.tilesH + 3; ++y) {
            for (int x = tx - 3; x < tx + td.tilesW + 3; ++x) {
                if (!inMap(x, y)) continue;
                int o = occ_[idx(x, y)];
                if (o >= 0 && (isDeposit(ents_[o].type) || depositFor(ents_[o].type) != T_COUNT)) return false;
            }
        }
    }
    return true;
}

// ---------------------------------------------------------------------------------------------
// Pathfinding: A* over the tile grid with 8-way moves, then string-pulled.
// ---------------------------------------------------------------------------------------------

bool Game::nearestFree(int &x, int &y, int prefX, int prefY) const {
    if (inMap(x, y) && !blocked(x, y)) return true;
    for (int r = 1; r < 24; ++r) {
        int bx = -1, by = -1;
        float bd = 1e18f;
        for (int yy = y - r; yy <= y + r; ++yy) {
            for (int xx = x - r; xx <= x + r; ++xx) {
                if (std::abs(xx - x) != r && std::abs(yy - y) != r) continue;
                if (blocked(xx, yy)) continue;
                float d = (float) ((xx - prefX) * (xx - prefX) + (yy - prefY) * (yy - prefY));
                if (d < bd) {
                    bd = d;
                    bx = xx;
                    by = yy;
                }
            }
        }
        if (bx >= 0) {
            x = bx;
            y = by;
            return true;
        }
    }
    return false;
}

bool Game::lineClear(Vec2 a, Vec2 b, float r) const {
    Vec2 d = b - a;
    float L = length(d);
    if (L < 1.f) return !blockedAt(b);
    Vec2 n = d / L;
    Vec2 perp{-n.y * r, n.x * r};
    int steps = (int) (L / (TILE * 0.25f)) + 1;
    for (int i = 0; i <= steps; ++i) {
        Vec2 p = a + d * ((float) i / steps);
        if (blockedAt(p)) return false;
        if (r > 0 && (blockedAt(p + perp) || blockedAt(p - perp))) return false;
    }
    return true;
}

bool Game::findPath(Vec2 from, Vec2 to, std::vector<Vec2> &out) {
    PROF(5);
    out.clear();
    to.x = clampf(to.x, 1.f, mapW_ * TILE - 1.f);
    to.y = clampf(to.y, 1.f, mapH_ * TILE - 1.f);
    int sx = (int) clampf(from.x / TILE, 0.f, mapW_ - 1.f);
    int sy = (int) clampf(from.y / TILE, 0.f, mapH_ - 1.f);
    int gx = (int) (to.x / TILE), gy = (int) (to.y / TILE);
    if (blocked(sx, sy) && !nearestFree(sx, sy, sx, sy)) return false;
    bool exact = true;
    if (blocked(gx, gy)) {
        exact = false;
        if (!nearestFree(gx, gy, sx, sy)) return false;
    }
    if (region_[idx(sx, sy)] != region_[idx(gx, gy)]) return false;   // walled off: needs an airship
    Vec2 goalPos = exact ? to : tileCenter(gx, gy);
    if ((sx == gx && sy == gy) || lineClear(from, goalPos, 10.f)) {
        out.push_back(goalPos);
        return true;
    }

    if (++searchGen_ == 0) {
        std::fill(openGen_.begin(), openGen_.end(), 0);
        std::fill(closedGen_.begin(), closedGen_.end(), 0);
        searchGen_ = 1;
    }
    auto heur = [gx, gy](int x, int y) {
        float dx = (float) std::abs(x - gx), dy = (float) std::abs(y - gy);
        return dx + dy - 0.5858f * std::min(dx, dy);
    };
    using Node = std::pair<float, int>;
    std::priority_queue<Node, std::vector<Node>, std::greater<Node>> open;
    int s = idx(sx, sy), g = idx(gx, gy);
    gCost_[s] = 0;
    parent_[s] = -1;
    openGen_[s] = searchGen_;
    open.push({heur(sx, sy), s});
    int best = s;
    float bestH = heur(sx, sy);
    int expanded = 0;
    static const int dx[8] = {1, -1, 0, 0, 1, 1, -1, -1};
    static const int dy[8] = {0, 0, 1, -1, 1, -1, 1, -1};

    while (!open.empty()) {
        int cur = open.top().second;
        open.pop();
        if (closedGen_[cur] == searchGen_) continue;
        closedGen_[cur] = searchGen_;
        if (cur == g) {
            best = cur;
            break;
        }
        int cx = cur % mapW_, cy = cur / mapW_;
        float h = heur(cx, cy);
        if (h < bestH) {
            bestH = h;
            best = cur;
        }
        if (++expanded > 20000) break;
        for (int k = 0; k < 8; ++k) {
            int nx = cx + dx[k], ny = cy + dy[k];
            if (blocked(nx, ny)) continue;
            if (k >= 4 && (blocked(cx + dx[k], cy) || blocked(cx, cy + dy[k]))) continue;
            int n = idx(nx, ny);
            if (closedGen_[n] == searchGen_) continue;
            float ng = gCost_[cur] + (k < 4 ? 1.f : 1.41421f);
            if (openGen_[n] != searchGen_ || ng < gCost_[n]) {
                openGen_[n] = searchGen_;
                gCost_[n] = ng;
                parent_[n] = cur;
                open.push({ng + heur(nx, ny), n});
            }
        }
    }

    std::vector<Vec2> raw;
    for (int c = best; c != -1 && c != s; c = parent_[c]) raw.push_back(tileCenter(c % mapW_, c / mapW_));
    if (raw.empty()) return false;
    std::reverse(raw.begin(), raw.end());
    if (best == g) raw.back() = goalPos;

    // String-pull: skip waypoints that have a clear straight line.
    Vec2 cur = from;
    size_t i = 0;
    while (i < raw.size()) {
        size_t j = std::min(raw.size() - 1, i + 14);
        while (j > i && !lineClear(cur, raw[j], 10.f)) --j;
        out.push_back(raw[j]);
        cur = raw[j];
        i = j + 1;
    }
    return true;
}
