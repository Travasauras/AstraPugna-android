#ifndef ASTRAPUGNA_GAME_H
#define ASTRAPUGNA_GAME_H

#include <deque>
#include <string>
#include <vector>

#include "Audio.h"
#include "Draw2D.h"
#include "GameMath.h"

// ---------------------------------------------------------------------------------------------
// Static game data
// ---------------------------------------------------------------------------------------------

enum EType : uint8_t {
    // Infantry (barracks)
    T_WORKER, T_GRUNT, T_SNIPER, T_OFFICER, T_ROCKET, T_MEDIC, T_FLAMER, T_INFILTRATOR,
    // Ground vehicles (factory)
    T_TANK, T_ROVER, T_HOWITZER, T_FLAK, T_REPAIR_RIG, T_MINELAYER,
    // Airships (airfield); drones are launched by drone tenders
    T_AIR_SCOUT, T_AIR_LIGHT, T_AIR_HEAVY, T_AIR_TRANSPORT, T_INTERCEPTOR, T_DIRIGIBLE, T_TENDER, T_MEDEVAC,
    T_DRONE,
    T_MINE,   // laid by mine layers: hidden, explodes under enemy ground units
    // Buildings
    T_HQ, T_STORAGE, T_BARRACKS, T_FACTORY, T_AIRFIELD, T_ARMORY, T_MACHINE_SHOP, T_SKY_DOCK,
    T_TURRET, T_BUNKER, T_WALL, T_GATE, T_FLAK_CANNON, T_RADAR, T_HOSPITAL, T_REPAIR_BAY, T_SHIELD_GEN, T_UPLINK,
    T_SMELTER, T_REFINERY,
    T_ORE, T_OIL,   // neutral resource deposits
    T_COUNT
};

struct TypeDef {
    const char *name;
    bool building;
    float radius;          // collision radius for units
    int tilesW, tilesH;    // footprint for buildings
    float hp, armor, speed;
    float range, damage, cooldown, splash;
    float sight;
    int cost, fuel, supply, supplyProvided;   // cost is in ore
    float buildTime;
    EType requires;        // T_COUNT = no requirement
    EType producer;        // building that trains this unit, T_COUNT = none
};

constexpr float TILE = 32.f;
// Up to eight players. Owner ids are slot indices; PLAYER is the slot of the person holding this
// device. Which start each slot gets is random every match. The map is square and symmetric
// across both axes and both diagonals: 160 x 160 with 8 starts.
constexpr int MAX_PLAYERS = 8;
constexpr int PLAYER = 0, NEUTRAL = -1;
enum Difficulty { D_EASY, D_NORMAL, D_HARD };

struct SlotSetup {
    enum Kind : uint8_t { CLOSED, HUMAN, CPU } kind = CLOSED;
    int team = 0;
};

// Everything needed to start a match. Built by the skirmish screen now, and later by the
// multiplayer host and sent to every device.
struct MatchSetup {
    SlotSetup slots[MAX_PLAYERS];
    int allyDifficulty = D_NORMAL, enemyDifficulty = D_NORMAL;   // CPUs on / off PLAYER's team
    uint32_t seed = 0;                                           // 0 = pick one at random
    int mapType = -1;                                            // a MapType, or -1 = random
};

// Open: every base can walk to every other. Expansion islands: some expansions are walled off
// and only reachable by air. Island bases: every start is walled in; armies must fly.
enum MapType { MAP_OPEN, MAP_ISLAND_EXPANSIONS, MAP_ISLAND_BASES };

// Skirmish setups. You are always slot 0 on team 0.
// teamSetup: your side of `yours` players (you + CPU allies) against `enemies` CPUs, up to 8 total.
// ffaSetup: everyone for themselves.
MatchSetup teamSetup(int yours, int enemies);
MatchSetup ffaSetup(int players);
constexpr int kCardCols = 3, kCardRows = 3;   // command card: 3 x 3 buttons

extern const TypeDef kTypes[T_COUNT];

// Tanks, rovers, bunkers and air transports carry soldiers (air transports carry workers too);
// a rover's passengers fire from inside it. Air transports start with 6 seats and the sky
// dock's Cargo Bay research adds 2 a level, up to 12.
constexpr int kTransportSlots = 4;
constexpr int kAirSeats = 6, kAirSeatsPerLevel = 2;
// Fortifying: bunkers take 3 levels (+100 HP, +1 armor each; their firepower scales with the
// soldiers inside), command centers 2 levels of reinforcement (+500 HP, +1 armor each).
inline int maxFortify(EType t) { return t == T_BUNKER ? 3 : (t == T_HQ ? 2 : 0); }
inline float fortifyHp(EType t) { return t == T_HQ ? 500.f : 100.f; }
constexpr float kFortifyArmor = 1;
inline float fortifyTime(EType t) { return t == T_HQ ? 40.f : 20.f; }
inline int fortifyCost(EType t, int level) { return t == T_HQ ? 200 + 100 * level : 75 + 25 * level; }

// Upgrades: the armory (ground troops), machine shop (ground vehicles) and sky dock (airships)
// each research Weapons (+15% damage a level) and Armor (+1 a level), three levels of each.
enum UpgradeLine { U_TROOPS, U_VEHICLES, U_AIR, U_LINES };
enum UpgradeKind { UK_WEAPONS = 1, UK_ARMOR = 2, UK_CARGO = 3 };   // cargo: sky dock only
constexpr int kMaxUpgrade = 3;
constexpr float kWeaponBonus = 0.15f;
inline int researchLine(EType building) {
    return building == T_ARMORY ? U_TROOPS : building == T_MACHINE_SHOP ? U_VEHICLES : building == T_SKY_DOCK ? U_AIR : -1;
}
inline int upgradeOre(int level) { return 100 * level; }
inline int upgradeFuel(int line, int level) { return (line == U_TROOPS ? 25 : 75) * level; }
inline float upgradeTime(int level) { return 30.f + 15.f * level; }
// Self-destruct: everything within this distance of the command center is caught in the blast.
constexpr float kSelfDestructRadius = 14 * TILE;
// Officers boost allies within this radius: more damage, faster fire, +1 armor.
constexpr float kAuraRadius = 5 * TILE;
constexpr float kAuraDamage = 1.25f, kAuraCooldown = 0.75f, kAuraArmor = 1.f;

inline bool isInfantry(EType t) { return t >= T_GRUNT && t <= T_INFILTRATOR; }
inline bool isVehicle(EType t) { return t >= T_TANK && t <= T_MINELAYER; }
inline bool isTransport(EType t) {
    return t == T_TANK || t == T_ROVER || t == T_BUNKER || t == T_AIR_TRANSPORT || t == T_MEDEVAC;
}
inline bool isAir(EType t) { return t >= T_AIR_SCOUT && t <= T_DRONE; }
inline bool canBoard(EType rider, EType vehicle) {
    return isTransport(vehicle) && (isInfantry(rider) || (rider == T_WORKER && vehicle == T_AIR_TRANSPORT));
}
// Who can shoot at airships: soldiers (not flamers), rocket troopers, turrets, light gunships,
// drones, and the anti-air specialists. Tanks, bunkers, workers and bombers only hit the ground.
inline bool hitsAir(EType t) {
    return (isInfantry(t) && t != T_FLAMER) || t == T_TURRET || t == T_AIR_LIGHT || t == T_DRONE ||
           t == T_INTERCEPTOR || t == T_FLAK || t == T_FLAK_CANNON;
}
// Anti-air specialists can't hit the ground at all.
inline bool hitsGround(EType t) { return t != T_INTERCEPTOR && t != T_FLAK && t != T_FLAK_CANNON; }
// Siege dirigibles bomb structures and infiltrators sabotage them; neither attacks units.
inline bool buildingsOnly(EType t) { return t == T_DIRIGIBLE || t == T_INFILTRATOR; }
// Bonus damage: rockets vs vehicles and airships, flames vs soldiers and bunkers.
inline float damageBonus(EType attacker, EType target) {
    if (attacker == T_ROCKET && (isVehicle(target) || isAir(target))) return 3.f;
    if (attacker == T_FLAMER) return target == T_BUNKER ? 2.5f : (isInfantry(target) || target == T_WORKER ? 1.5f : 1.f);
    return 1.f;
}
// Howitzers can't hit anything this close, and must stand still (deployed) before firing.
inline float minRange(EType t) { return t == T_HOWITZER ? 4 * TILE : 0.f; }
constexpr float kDeployTime = 1.5f;
// Healing and repair, in hit points per second.
constexpr float kMedicHeal = 6, kRigRepair = 10, kHospitalHeal = 5, kBayRepair = 10, kMedevacHeal = 8;
constexpr float kRigOrePerHp = 0.1f;     // the repair rig spends ore as it works
constexpr float kHospitalRadius = 6 * TILE, kBayRadius = 4 * TILE;
// Shield generators: structures within range take 40% less damage.
constexpr float kShieldRadius = 8 * TILE, kShieldFactor = 0.6f;
// Stealth: infiltrators vanish after standing still a moment; mines are always hidden. Radar
// towers, sky scouts and command centers detect them nearby.
constexpr float kStealthDelay = 1.5f;
inline float detectRadius(EType t) {
    return t == T_RADAR ? 14 * TILE : t == T_AIR_SCOUT ? 5 * TILE : t == T_HQ ? 7 * TILE : 0.f;
}
// Infiltrator charges and mines.
constexpr float kChargeDamage = 300, kChargeFuse = 4, kChargeCooldown = 10;
constexpr int kMineCost = 20;
constexpr float kMineTrigger = TILE, kMineDamage = 90, kMineSplash = 40, kMineLayCooldown = 2;
// Drone tenders keep up to four drones flying, rebuilding one every few seconds.
constexpr int kMaxDrones = 4;
constexpr float kDroneBuild = 6, kDroneLeash = 7 * TILE;
// Orbital uplink: charges for three minutes, then calls a strike anywhere after a warning
// everyone can see.
constexpr float kUplinkCharge = 180, kStrikeDelay = 5, kStrikeRadius = 5 * TILE, kStrikeDamage = 450;
inline bool isDeposit(EType t) { return t == T_ORE || t == T_OIL; }
// Mines and drones act on their own: they can't be selected or given orders.
inline bool commandable(EType t) { return t != T_MINE && t != T_DRONE; }
inline int upgradeLineOf(EType t) {
    if (isInfantry(t) || t == T_BUNKER) return U_TROOPS;   // bunkers fire soldiers' guns
    if (isVehicle(t)) return U_VEHICLES;
    if (isAir(t)) return U_AIR;
    return -1;
}
// Buildings that must be placed on top of a deposit, and the deposit they go on.
inline EType depositFor(EType t) { return t == T_SMELTER ? T_ORE : (t == T_REFINERY ? T_OIL : T_COUNT); }

// Economy: a smelter over an ore deposit mines faster and turns 5 raw ore into 8 refined.
// Fuel comes from an oil refinery built on crude: workers draw it like ore, two at a time per
// refinery, and carry it back to the HQ.
constexpr float kMineTime = 2.0f, kSmelterMineTime = 1.4f, kSmelterYield = 1.6f;
constexpr int kCargo = 5;
constexpr float kOilTime = 2.0f;
constexpr int kOilCargo = 4, kOilWorkers = 2;

enum Order : uint8_t {
    O_IDLE, O_MOVE, O_ATTACK_MOVE, O_ATTACK, O_HOLD,
    O_GATHER, O_RETURN, O_BUILD, O_CONSTRUCT, O_BOARD, O_REPAIR
};

struct Entity {
    int id = -1;
    EType type = T_WORKER;
    int owner = NEUTRAL;
    bool alive = true;
    Vec2 pos;
    float hp = 1, facing = 0, flash = 0, underAttack = 0;

    // Unit orders
    Order order = O_IDLE;
    Vec2 dest;
    int target = -1;
    int mineral = -1;              // ore deposit, smelter or refinery this worker mines
    int cargo = 0;
    bool cargoFuel = false;        // the cargo is fuel rather than ore
    float work = 0, cd = 0, repath = 0, scan = 0;
    std::vector<Vec2> path;
    size_t pathIdx = 0;
    bool moving = false, firing = false;
    float stuckT = 0;
    Vec2 stuckRef;
    int stuckCount = 0, repathCount = 0;
    EType buildType = T_COUNT;
    int bx = 0, by = 0;

    // Transports
    int transport = -1;            // vehicle this unit is riding in, -1 = on foot
    std::vector<int> passengers;   // units riding in this vehicle

    // Buildings
    int tx = 0, ty = 0;
    bool complete = true;
    float progress = 1;
    int builder = -1;
    std::vector<EType> queue;
    float trainT = 0;        // training progress, or fortify / research progress
    int level = 0;           // fortification level (bunker, command center)
    bool upgrading = false;  // fortifying, or researching when `research` is set
    int research = 0;        // UpgradeKind being researched, 0 = none
    float upgradeTime = 0;   // how long the current fortify / research takes
    bool hasRally = false;
    Vec2 rally;
    int rallyTarget = -1;
    bool seen = false;       // enemy building has been spotted by the local player's team
    uint8_t seenBy = 0;      // bit per team: which teams have spotted this building

    // Deposits, and the smelters / refineries built over them
    int amount = 0;
    int miner = -1, miner2 = -1;   // workers mining here (a refinery takes two)
    int cover = -1;          // deposit: building sitting on top of it
    int deposit = -1;        // smelter / refinery: deposit underneath

    int kills = 0;           // enemy units and structures this one has destroyed

    // New-unit state
    float stealthT = 0;      // infiltrator: how long it has stood still (hidden once long enough)
    float deployT = 0;       // howitzer: how long it has been stationary (fires once deployed)
    float healT = 0;         // medics, rigs, hospitals, repair bays, medevacs: heal tick timer
    float charge = 0;        // orbital uplink charge, drone tender build timer
    int parent = -1;         // drone: the tender that launched it
};

// What each player did over a match, for the stats screen.
struct MatchStats {
    int unitsBuilt = 0, unitsLost = 0, kills = 0;
    int buildingsBuilt = 0, buildingsLost = 0, razed = 0;
    int oreMined = 0, fuelMined = 0;
};
constexpr int kSquads = 5;
constexpr float kSpeeds[] = {0.5f, 1.f, 1.5f, 2.f};   // single-player game speeds
constexpr int kSpeedCount = 4;
constexpr float kHistoryStep = 10.f;   // seconds between army-size samples

inline bool isBuilding(const Entity &e) { return kTypes[e.type].building; }
inline float maxHp(const Entity &e) { return kTypes[e.type].hp + e.level * fortifyHp(e.type); }
inline float armorOf(const Entity &e) { return kTypes[e.type].armor + e.level * kFortifyArmor; }
inline bool inside(const Entity &e) { return e.transport >= 0; }
inline float unitRadius(const Entity &e) { return kTypes[e.type].radius; }

inline void halfExtents(const Entity &e, float &hx, float &hy) {
    const TypeDef &t = kTypes[e.type];
    if (t.building) {
        hx = t.tilesW * TILE * 0.5f;
        hy = t.tilesH * TILE * 0.5f;
    } else {
        hx = hy = t.radius;
    }
}

inline float pointRectDist(Vec2 p, Vec2 c, float hx, float hy) {
    float dx = std::max(std::fabs(p.x - c.x) - hx, 0.f);
    float dy = std::max(std::fabs(p.y - c.y) - hy, 0.f);
    return std::sqrt(dx * dx + dy * dy);
}

// Nearest point on an entity's body to `from`.
inline Vec2 closestPoint(const Entity &t, Vec2 from) {
    if (!isBuilding(t)) return t.pos;
    float hx, hy;
    halfExtents(t, hx, hy);
    return {clampf(from.x, t.pos.x - hx, t.pos.x + hx), clampf(from.y, t.pos.y - hy, t.pos.y + hy)};
}

enum FxKind : uint8_t { FX_TRACER, FX_EXPLODE, FX_SPARK, FX_MARK, FX_FLASH, FX_BOLT };

struct Fx {
    FxKind kind;
    Vec2 a, b;
    float t, dur, size;
    Color col;
};

struct Shot {
    Vec2 from, to;
    float t, dur;
    int target, owner, attacker;
    float damage, splash;
    bool air = false;      // flak: the burst only hurts airships
    bool bomb = false;     // an infiltrator's demolition charge, ticking on a building
};

// An orbital strike on its way down.
struct Strike {
    Vec2 p;
    float t;
    int owner, source;
};

// A start or expansion site. `hand` is -1 for mirror-image copies, so things laid out to one
// side (the oil well) land on the matching side.
struct MapSite {
    Vec2 p;
    float hand = 1;
};

// CPU personalities. Each CPU rolls a style per match, then varies it: how aggressive it is,
// how greedy, what army it likes, how much it fortifies, expands and raids.
enum AiStyle { S_RUSHER, S_TURTLE, S_BOOMER, S_AIR_FORCE, S_ARMOR, S_RAIDER, S_BALANCED, S_COUNT };
const char *aiStyleName(int style);

struct AiBrain {
    // Personality (rolled at the start of the match)
    int style = S_BALANCED;
    float aggression = .5f, economy = .5f, defense = .5f, expand = .5f, raid = .5f;
    float wInf = .4f, wArmor = .3f, wAir = .3f;   // preferred army mix
    // What it has seen of its enemies: per type, a slowly fading high-water mark
    float intel[T_COUNT] = {};
    // Current plan, and how the last waves went
    enum Plan { BUILD, DEFEND, PUSH } plan = BUILD;
    float planUntil = 0;
    int waveTarget = -1, waveLaunched = 0, enemyLossesAtWave = 0, failedWaves = 0;
    int buildingsMark = 0;
    float buildingsMarkT = 0;
    // Raiding parties and help sent to allies
    std::vector<int> raiders;
    float raidAt = 0, raidUntil = 0, helpUntil = 0;
};

// ---------------------------------------------------------------------------------------------
// Game
// ---------------------------------------------------------------------------------------------

class Game {
public:
    Game();

    void update(float dt);
    void render(Draw2D &d, int width, int height);

    void touchDown(int id, float x, float y);
    void touchMove(int id, float x, float y);
    void touchUp(int id, float x, float y);
    void touchCancel();
    void scrollZoom(float x, float y, float amount);
    // The app went to the background: save the match and pause it.
    void onPause();
    // Where settings are saved between launches (the app's internal storage directory).
    void setDataPath(const std::string &dir);

private:
    // ----- Simulation (Game.cpp)
    void newGame(const MatchSetup &setup);
    void generateMap(uint32_t seed, int mapType);
    bool reachable(Vec2 a, Vec2 b) const;   // can a ground unit walk from a to b?
    int regionAt(Vec2 p) const;
    void setupBase(int owner, int site);
    void placeOre(float cx, float cy, float angle, int count, float radius, int amount);
    void placeOil(float cx, float cy, int amount);
    void placeResources(const MapSite &s, bool main);
    void eliminate(int owner);
    int spawn(EType t, int owner, Vec2 pos);
    int spawnBuilding(EType t, int owner, int tx, int ty, bool complete);
    void kill(Entity &e);
    void retire(Entity &e);
    void step(float dt);
    void rebuildLive();
    void rebuildGrid();
    void updateUnit(Entity &e, float dt);
    void updateWorker(Entity &e, float dt);
    void updatePassenger(Entity &e, float dt);
    void updateBuilding(Entity &e, float dt);
    void updateShots(float dt);
    void fight(Entity &e, Entity &t, float dt, bool canMove);
    void fire(Entity &e, Entity &t);
    void damage(Entity &t, float amount, int attacker);
    void splashDamage(Vec2 p, float radius, float amount, int owner, int attacker);
    int acquire(const Entity &e, float range) const;
    bool canTarget(const Entity &e, const Entity &t) const;
    bool inRange(const Entity &e, const Entity &t) const;
    float gap(const Entity &a, const Entity &b) const;
    bool buffed(const Entity &e) const;
    void board(Entity &e, Entity &vehicle);
    void unload(Entity &vehicle);
    bool follow(Entity &e, float dt);
    void moveDirect(Entity &e, Vec2 goal, float dt);
    void moveToward(Entity &e, const Entity &t, float dt, float repathInterval);
    bool approach(Entity &e, const Entity &t, float within, float dt);
    void setPath(Entity &e, Vec2 goal);
    void resolveCollisions();
    void pushOutOfTerrain(Entity &e);
    void pushOffGates(Entity &e);
    void updateFog();
    void updateSupply();
    void checkVictory();
    void spawnTrained(Entity &b, EType t);
    bool tryTrain(Entity &b, EType t);
    bool tryFortify(Entity &b);
    bool tryResearch(Entity &b, int kind);
    const char *researchBlocked(const Entity &b, int kind) const;   // why not, or null
    void selfDestruct(Entity &hq);
    // New units and buildings (GameUnits.cpp)
    bool cloaked(const Entity &e) const;
    bool updateSpecialUnit(Entity &e, float dt);   // true = fully handled this step
    void updateSpecialBuilding(Entity &e, float dt);
    void updateDrone(Entity &e, float dt);
    void updateStrikes(float dt);
    void layMine(Entity &layer);
    void callStrike(Entity &uplink, Vec2 p);
    void heal(Entity &t, float hp);
    float shieldFactor(const Entity &t) const;
    void splashAir(Vec2 p, float radius, float amount, int owner, int attacker);
    void placeFoundation(EType t, int tx, int ty);
    float weaponMult(const Entity &e) const;
    int upgradeArmor(const Entity &e) const;
    bool mineralBusy(const Entity &m, int except) const;
    int findFreeOre(Vec2 p, float maxDist, int exclude, int owner) const;
    bool isOreSite(const Entity &m, int owner) const;
    bool isOilSite(const Entity &m, int owner) const;
    bool isGatherSite(const Entity &m, int owner) const { return isOreSite(m, owner) || isOilSite(m, owner); }
    int seatsOf(const Entity &v) const {   // how many passengers this transport holds
        if ((v.type != T_AIR_TRANSPORT && v.type != T_MEDEVAC) || v.owner < 0) return kTransportSlots;
        return kAirSeats + kAirSeatsPerLevel * upg_[v.owner][U_AIR][UK_CARGO - 1];
    }
    const char *lacking(int owner, EType t) const;   // "NOT ENOUGH ORE/FUEL", or null
    void spend(int owner, EType t, int sign = 1);

    // Orders
    void orderMove(Entity &e, Vec2 p, bool attackMove);
    void orderAttack(Entity &e, int target);
    void orderGather(Entity &e, int mineral);
    void orderBuild(Entity &e, EType t, int tx, int ty);
    void orderConstruct(Entity &e, int building);
    void orderStop(Entity &e, bool hold);
    void orderBoard(Entity &e, int vehicle);
    void orderRepair(Entity &e, int building);

    // Map / queries
    bool inMap(int x, int y) const { return x >= 0 && y >= 0 && x < mapW_ && y < mapH_; }
    int idx(int x, int y) const { return y * mapW_ + x; }
    // Movement: rock and buildings block, except gates (hostile units are pushed back off them).
    bool blocked(int x, int y) const {
        if (!inMap(x, y) || terrain_[idx(x, y)] != 0) return true;
        int o = occ_[idx(x, y)];
        return o >= 0 && ents_[o].type != T_GATE;
    }
    // Placement: anything at all on the tile.
    bool solid(int x, int y) const {
        return !inMap(x, y) || terrain_[idx(x, y)] != 0 || occ_[idx(x, y)] >= 0;
    }
    bool blockedAt(Vec2 p) const {
        return blocked((int) std::floor(p.x / TILE), (int) std::floor(p.y / TILE));
    }
    static Vec2 tileCenter(int x, int y) { return {(x + 0.5f) * TILE, (y + 0.5f) * TILE}; }
    bool findPath(Vec2 from, Vec2 to, std::vector<Vec2> &out);
    bool nearestFree(int &x, int &y, int prefX, int prefY) const;
    bool lineClear(Vec2 a, Vec2 b, float r) const;
    bool canPlace(EType t, int tx, int ty, int owner) const;
    static Vec2 footprintCenter(EType t, int tx, int ty);
    bool hasComplete(int owner, EType t) const;
    int nearestHQ(int owner, Vec2 p) const;
    int nearestOre(Vec2 p, float maxDist, int owner) const;
    int depositAt(EType t, Vec2 w) const;
    // Fog of war is per team: every side, CPUs included, knows only what its team can see.
    // Teammates pool their vision and always see each other.
    bool visibleTo(int team, const Entity &e) const;
    bool visibleToPlayer(const Entity &e) const { return visibleTo(pl_[PLAYER].team, e); }
    bool explored(int team, int x, int y) const { return team >= 0 && teamVis_[team][idx(x, y)] != 0; }
    Entity *ent(int id) { return (id >= 0 && id < (int) ents_.size() && ents_[id].alive) ? &ents_[id] : nullptr; }
    const Entity *ent(int id) const { return (id >= 0 && id < (int) ents_.size() && ents_[id].alive) ? &ents_[id] : nullptr; }
    void addFx(FxKind k, Vec2 a, Vec2 b, float dur, float size, Color c);
    void message(const std::string &m, float seconds = 2.5f);
    void underAttackAlert(const Entity &t);

    // Players and teams
    bool active(int o) const { return o >= 0 && o < MAX_PLAYERS && pl_[o].active; }
    bool isAI(int o) const { return active(o) && !pl_[o].human; }
    bool allied(int a, int b) const { return active(a) && active(b) && pl_[a].team == pl_[b].team; }
    bool hostile(int a, int b) const { return active(a) && active(b) && pl_[a].team != pl_[b].team; }
    int teamOf(int o) const { return active(o) ? pl_[o].team : -1; }
    Vec2 startHome(int site) const { return starts_[site].p * TILE; }   // HQ center, world units

    // ----- AI (GameAI.cpp)
    void aiRollBrain(int me, uint32_t seed);
    void aiThink(int me);
    bool aiBuild(int me, EType t, Vec2 home);
    bool aiFindSite(int me, EType t, Vec2 home, int &outX, int &outY);
    bool aiExpand(int me, Vec2 home);
    bool aiRebuildHQ(int me, const std::vector<int> &workers);
    void aiUpgradesAndRepairs(int me, const std::vector<int> &workers, const std::vector<int> &hqs, float wInf,
                              float wArmor, float wAir, bool landlocked);

    // ----- Menus & settings (GameMenu.cpp)
    struct MenuButton {
        Rectf r;
        int id;
        std::string label;
        bool selected = false, enabled = true;
    };
    void menuButtons(std::vector<MenuButton> &out) const;
    void menuTap(Vec2 s);
    void renderMenu(Draw2D &d);
    void renderMenuBackdrop(Draw2D &d);
    void loadSettings();
    void saveSettings() const;

    // ----- Save / resume (GameSave.cpp)
    template<class A> void serialize(A &a);
    bool saveMatch();
    bool loadMatch();
    void deleteSave();
    std::string savePath() const { return dataPath_ + "/match.sav"; }

    // ----- Sound
    void sfxAt(Sfx s, Vec2 p, float vol = 1.f, float pitch = 0.f);   // a battlefield sound, if you can see it (pitch 0 = auto)
    void sfxUi(Sfx s, float vol = 1.f);
    void updateMusic(float dt);

    // ----- Input & commands (GameInput.cpp)
    enum Action {
        A_TRAIN, A_BUILD, A_STOP, A_HOLD, A_ATTACK, A_CANCEL, A_DEQUEUE, A_IDLE, A_ARMY, A_BOARD, A_UNLOAD,
        A_CATEGORY, A_BACK, A_FORTIFY, A_RESEARCH, A_SELF_DESTRUCT, A_SQUAD, A_SPEED, A_PAUSE,
        A_LAY_MINE, A_ORBITAL
    };
    // Worker build menu groups.
    enum BuildCat { CAT_FIGHTERS, CAT_SUPPLIES, CAT_UPGRADES, CAT_DEFENSE, CAT_COUNT };
    struct Button {
        Rectf r;
        Action action;
        EType param;
        std::string label, sub;
        bool enabled;
        bool warn;     // draw cost in red (can't afford right now)
        int arg = 0;   // A_CATEGORY: which BuildCat
    };
    void layout();
    void buildButtons();
    void squadTap(int k, bool hold);
    bool singlePlayer() const;
    void pauseButtons(std::vector<MenuButton> &out) const;
    void pauseTap(Vec2 s);
    int buttonAt(Vec2 s) const;
    void doButton(const Button &b);
    void onTap(Vec2 s);
    void onBoxSelect(Vec2 a, Vec2 b);
    int pickEntity(Vec2 w, float tol) const;
    void commandSmart(Vec2 w, int hit);
    void commandAttack(Vec2 w, int hit);
    void commandBoard(int hit);
    void warnUnreachable(const std::vector<int> &units, Vec2 w);
    void formationMove(const std::vector<int> &units, Vec2 p, bool attack);
    void tryPlaceBuilding(Vec2 w);
    void placementTile(Vec2 w, int &tx, int &ty) const;
    void cleanSelection();
    std::vector<int> selectedUnits() const;
    bool selectionHasWorkers() const;
    void clampCamera();
    void centerCamera(Vec2 p);
    void minimapJump(Vec2 s);
    Vec2 toWorld(Vec2 s) const { return cam_ + s / scale_; }
    Vec2 toScreen(Vec2 w) const { return (w - cam_) * scale_; }
    bool onScreen(Vec2 w) const;
    bool inHud(Vec2 s) const;

    // ----- Rendering (GameRender.cpp)
    Color relationColor(int owner) const;   // selection rings: you, ally, enemy, neutral
    void renderWorld(Draw2D &d);
    void renderFog(Draw2D &d, int x0, int y0, int x1, int y1);
    void renderHud(Draw2D &d);
    void renderMinimap(Draw2D &d);
    void renderSelectionInfo(Draw2D &d);
    void renderEnd(Draw2D &d);
    void renderPause(Draw2D &d);
    void drawUnitShape(Draw2D &d, EType t, int owner, Vec2 p, float s, float facing, bool cargo,
                       float flash, int riders = 0) const;
    void drawBuildingShape(Draw2D &d, EType t, int owner, const Rectf &r, float facing,
                           float flash) const;
    void drawIcon(Draw2D &d, EType t, int owner, Vec2 c, float size) const;
    void drawHealthBar(Draw2D &d, Vec2 center, float width, float frac, float thick) const;

    // ----- State
    enum Screen { SCR_TITLE, SCR_SKIRMISH, SCR_MULTI, SCR_SETTINGS, SCR_PLAY, SCR_END } screen_ = SCR_TITLE;
    bool victory_ = false;
    float realTime_ = 0, gameTime_ = 0, endTimer_ = 0, simAccum_ = 0;
    Rng rng_;

    // Settings (saved) and the match being set up on the skirmish screen
    int allyDifficulty_ = D_NORMAL, enemyDifficulty_ = D_NORMAL;
    std::string dataPath_;
    int yourSide_ = 1, enemySide_ = 1, ffaPlayers_ = 0;   // the mode picked; ffaPlayers_ > 0 = FFA
    bool customSetup_ = false;                            // slots edited by hand since
    MatchSetup setup_;

    std::deque<Entity> ents_;   // deque: references stay valid while spawning
    std::vector<int> live_;
    std::vector<uint8_t> terrain_, vis_, shade_;   // vis_: the local player's team's fog (0/1/2)
    std::vector<uint8_t> teamVis_[MAX_PLAYERS];     // fog per team: 0 unexplored, 1 explored, 2 in sight
    std::vector<uint8_t> teamDet_[MAX_PLAYERS];     // per team: tiles where hidden units are detected
    std::vector<Strike> strikes_;                   // orbital strikes counting down
    std::vector<int> occ_;
    int mapW_ = 160, mapH_ = 160;
    std::vector<MapSite> starts_, expansions_;   // every start and expansion site, in tiles
    int mapType_ = MAP_OPEN;
    std::vector<int> region_;   // per tile: which walkable area it belongs to (-1 = rock)
    int ore_[MAX_PLAYERS] = {}, fuel_[MAX_PLAYERS] = {};
    int supplyUsed_[MAX_PLAYERS] = {}, supplyCap_[MAX_PLAYERS] = {};
    int lost_[MAX_PLAYERS] = {};
    int upg_[MAX_PLAYERS][U_LINES][3] = {};   // researched levels: [player][line][weapons, armor, cargo]
    bool noDrivers_ = false;                  // set during a self-destruct: wrecked tanks leave no crew
    int selfDestructArm_ = -1;                // HQ whose self-destruct is waiting for a second tap
    float selfDestructT_ = 0;
    MatchStats stats_[MAX_PLAYERS];
    std::vector<uint16_t> armyHist_[MAX_PLAYERS];   // army supply every kHistoryStep seconds
    std::vector<int> squads_[kSquads];
    int lastSquad_ = -1;
    float lastSquadT_ = -10, surrenderT_ = -10;

    // Pace, pause, sound (speed and volumes are saved settings)
    int speed_ = 1;                  // index into kSpeeds
    bool paused_ = false, hasSave_ = false;
    int musicVol_ = 2, sfxVol_ = 2;  // 0 off .. 3 high
    float battleHeat_ = 0;           // recent fighting involving your team: drives the music
    float battleHold_ = 0;           // keeps the battle theme going through short lulls
    float alertCd_[MAX_PLAYERS] = {}, anyAlertCd_ = 0;   // under-attack alarm cooldowns
    int pingOwner_ = PLAYER;         // whose forces the current alert is about
    bool msgIsAlert_ = false;        // the banner is an attack alert: tap it to jump there
    Rectf msgRect_;
    int sfxThisFrame_[SFX_COUNT] = {};

    struct PlayerState {
        bool active = false, human = false, alive = false;
        int team = 0, corner = 0, difficulty = D_NORMAL;
        // CPU brain
        float aiTimer = 0, aiIncome = 1, aiBank = 0, aiFuelBank = 0, aiFirstAttack = 240, aiWaveStart = 0;
        int aiWaveSize = 8, aiWave = 0;
        bool aiAttacking = false;
        AiBrain brain;
    };
    // Per team: the structure the team's CPUs are converging on, and when it was picked.
    int teamTarget_[MAX_PLAYERS] = {};
    float teamTargetT_[MAX_PLAYERS] = {};
    PlayerState pl_[MAX_PLAYERS];
    std::vector<Fx> fx_;
    std::vector<Shot> shots_;
    float fogTimer_ = 0;

    // Pathfinding scratch
    std::vector<float> gCost_;
    std::vector<int> parent_;
    std::vector<uint32_t> openGen_, closedGen_;
    uint32_t searchGen_ = 0;
    std::vector<int> collHead_, collNext_;   // collision buckets, reused every step
    static constexpr int kGridCell = 4;      // target-search grid cell, in tiles
    int gridW_ = 0, gridH_ = 0;
    std::vector<int> gridHead_, gridNext_;   // entities by cell (gridNext_ is indexed by entity id)
    std::vector<int> officers_;
    std::vector<int> shields_;   // complete shield generators, refreshed with the grid

    // Alerts / messages
    float alertCooldown_ = 0, pingT_ = 0, msgT_ = 0;
    Vec2 pingPos_;
    std::string msg_;

    // Camera & input
    float screenW_ = 0, screenH_ = 0, ui_ = 1;
    float topH_ = 0, panelH_ = 0, panelY_ = 0;
    Rectf minimap_, info_;
    bool needCenter_ = true, scaleInit_ = false;
    Vec2 cam_;
    float scale_ = 1.3f;
    std::vector<int> sel_;
    enum Mode { MODE_NORMAL, MODE_PLACE, MODE_ATTACK, MODE_BOARD, MODE_STRIKE } mode_ = MODE_NORMAL;
    EType placeType_ = T_COUNT;
    Vec2 placePos_;
    bool placeVisible_ = false;

    struct Touch {
        int id = -1;
        Vec2 start, cur, prev;
        float t0 = 0;
    };
    Touch touches_[5];
    int numTouches_ = 0;
    enum Gesture { G_NONE, G_TAP, G_PAN, G_BOX, G_PINCH, G_HUD, G_MINIMAP, G_PLACE } gesture_ = G_NONE;
    float pinchDist_ = 0;
    Vec2 pinchMid_;
    int pressedBtn_ = -1;
    float lastTapTime_ = -10;
    int lastTapEnt_ = -1;
    int idleCycle_ = 0;
    std::vector<Button> buttons_;
    int buildCat_ = -1, buildCatKey_ = -1;   // open build group, and the selection it belongs to
};

#endif //ASTRAPUGNA_GAME_H
