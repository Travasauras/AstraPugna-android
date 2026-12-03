#include "Game.h"

// CPU players. Each one has three layers:
//   1. A personality rolled per match (a named style with random variation) that sets how
//      aggressive, greedy, defensive and expansive it is and what army it prefers.
//   2. Counters: it remembers enemy units its team has seen and shifts production to beat them.
//   3. Plans: it builds up, digs in after failed attacks, or pushes when clearly ahead; it joins
//      its allies' attacks and helps defend their bases.
// It plays by the fog of war: it only reacts to what its team can see and only attacks
// structures its team has spotted, scouting when it knows of none. Walled in on an island, it
// attacks with gunships only and keeps its ground army home.

const char *aiStyleName(int style) {
    static const char *kNames[S_COUNT] = {"RUSHER", "TURTLE", "BOOMER", "AIR FORCE", "ARMOR", "RAIDER", "BALANCED"};
    return style >= 0 && style < S_COUNT ? kNames[style] : "BALANCED";
}

void Game::aiRollBrain(int me, uint32_t seed) {
    Rng r(seed ^ (0x9E3779B9u * (uint32_t) (me + 1)));
    AiBrain &B = pl_[me].brain;
    B = AiBrain();
    B.style = r.irange(0, S_COUNT - 1);
    //                         aggr  econ  def   expand raid  inf   armor air
    static const float kBase[S_COUNT][8] = {
        /* RUSHER    */ {0.9f, 0.2f, 0.1f, 0.1f, 0.4f, 0.75f, 0.2f, 0.05f},
        /* TURTLE    */ {0.2f, 0.5f, 0.9f, 0.2f, 0.1f, 0.4f, 0.4f, 0.2f},
        /* BOOMER    */ {0.3f, 0.9f, 0.4f, 0.9f, 0.2f, 0.3f, 0.4f, 0.3f},
        /* AIR FORCE */ {0.5f, 0.5f, 0.4f, 0.4f, 0.5f, 0.2f, 0.05f, 0.75f},
        /* ARMOR     */ {0.6f, 0.5f, 0.3f, 0.4f, 0.2f, 0.25f, 0.65f, 0.1f},
        /* RAIDER    */ {0.7f, 0.4f, 0.2f, 0.3f, 0.9f, 0.5f, 0.15f, 0.35f},
        /* BALANCED  */ {0.5f, 0.5f, 0.5f, 0.5f, 0.4f, 0.4f, 0.3f, 0.3f},
    };
    const float *k = kBase[B.style];
    auto vary = [&](float v) { return clampf(v + r.range(-0.15f, 0.15f), 0.f, 1.f); };
    B.aggression = vary(k[0]);
    B.economy = vary(k[1]);
    B.defense = vary(k[2]);
    B.expand = vary(k[3]);
    B.raid = vary(k[4]);
    B.wInf = vary(k[5]) + 0.05f;
    B.wArmor = vary(k[6]);
    B.wAir = vary(k[7]);

    // Aggression moves the first attack and the size of the waves around the difficulty's base.
    PlayerState &P = pl_[me];
    P.aiFirstAttack *= lerpf(1.45f, 0.55f, B.aggression);
    P.aiWaveSize = std::max(4, (int) std::lround(P.aiWaveSize * lerpf(1.4f, 0.7f, B.aggression)));
    B.raidAt = P.aiFirstAttack * 0.7f + r.range(0, 40);
}

void Game::aiThink(int me) {
    PlayerState &P = pl_[me];
    AiBrain &B = P.brain;
    const int difficulty = P.difficulty;
    const int myTeam = P.team;

    // ----- Census
    Vec2 home = startHome(P.corner);
    std::vector<int> hqs, workers, army, incomplete, producers, refineries, bunkers, uplinks;
    int mines = 0;
    int count[T_COUNT] = {}, pending[T_COUNT] = {};
    int buildings = 0;
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (!e.alive || e.owner != me) continue;
        if (e.type == T_WORKER) {
            workers.push_back(id);
            if (e.order == O_BUILD) pending[e.buildType]++;
        } else if (!isBuilding(e)) {
            count[e.type]++;
            mines += e.type == T_MINE;
            if (!inside(e) && commandable(e.type)) army.push_back(id);
        } else {
            buildings++;
            count[e.type]++;
            for (EType q: e.queue) count[q]++;
            if (!e.complete) incomplete.push_back(id);
            else if (e.type == T_HQ) hqs.push_back(id);
            else if (isOilSite(e, me)) refineries.push_back(id);
            else if (e.type == T_BARRACKS || e.type == T_FACTORY || e.type == T_AIRFIELD) producers.push_back(id);
            else if (e.type == T_BUNKER) bunkers.push_back(id);
            else if (e.type == T_UPLINK) uplinks.push_back(id);
        }
    }
    int hq = nearestHQ(me, home);
    if (hq >= 0) {
        home = ents_[hq].pos;
    } else {
        for (int id: live_) {
            const Entity &e = ents_[id];
            if (e.alive && e.owner == me && isBuilding(e)) {
                home = e.pos;
                break;
            }
        }
    }
    // Can our ground units walk to any other base? (The terrain's shape is the same for everyone.)
    bool landlocked = true;
    int myRegion = regionAt(home);
    for (size_t i = 0; i < starts_.size(); ++i) {
        if ((int) i != P.corner && regionAt(starts_[i].p * TILE) == myRegion) landlocked = false;
    }
    const bool rich = ore_[me] > 600 && fuel_[me] > 300;

    // ----- Layer 2: intel and counters
    int seenNow[T_COUNT] = {};
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (!e.alive || !hostile(me, e.owner) || inside(e)) continue;
        if (isBuilding(e) ? (e.seenBy & (1 << myTeam)) != 0 : visibleTo(myTeam, e)) seenNow[e.type]++;
    }
    for (int t = 0; t < T_COUNT; ++t) B.intel[t] = std::max(B.intel[t] * 0.995f, (float) seenNow[t]);
    const float eInf = B.intel[T_GRUNT] + B.intel[T_SNIPER] + B.intel[T_OFFICER] + B.intel[T_ROCKET] +
                       B.intel[T_FLAMER] + 0.5f * (B.intel[T_MEDIC] + B.intel[T_INFILTRATOR]);
    const float eArmor = B.intel[T_TANK] + B.intel[T_ROVER] + B.intel[T_HOWITZER] + 0.7f * B.intel[T_FLAK] +
                         0.5f * (B.intel[T_REPAIR_RIG] + B.intel[T_MINELAYER]);
    const float eAir = B.intel[T_AIR_LIGHT] + B.intel[T_AIR_HEAVY] + 0.5f * B.intel[T_AIR_TRANSPORT] +
                       B.intel[T_INTERCEPTOR] + 2 * B.intel[T_DIRIGIBLE] + B.intel[T_TENDER] + 0.5f * B.intel[T_MEDEVAC];
    const float eDef = B.intel[T_TURRET] + B.intel[T_BUNKER] + B.intel[T_FLAK_CANNON] + 0.5f * B.intel[T_WALL] / 4 +
                       B.intel[T_SHIELD_GEN];
    const float eSneaky = B.intel[T_INFILTRATOR];
    const float eTotal = eInf + eArmor + eAir + eDef + 1;
    // Soldiers shoot airships down; tanks shred infantry and defenses; gunships beat tanks (which
    // can't aim up) and fly over walls.
    float cInf = (eAir + 0.3f * eArmor) / eTotal;
    float cArmor = (eInf + 0.5f * eDef) / eTotal;
    float cAir = (eArmor + 0.8f * eDef + 0.2f * eInf) / eTotal;
    float know = std::min(1.f, eTotal / 12.f);   // trust counters more the more we've seen
    float wInf = B.wInf * (1 - 0.5f * know) + cInf * 0.5f * know;
    float wArmor = B.wArmor * (1 - 0.5f * know) + cArmor * 0.5f * know;
    float wAir = B.wAir * (1 - 0.5f * know) + cAir * 0.5f * know;
    if (landlocked) {
        wAir = std::max(wAir, 0.65f);   // only airships can reach anyone
        wArmor = 0;
    }
    float wSum = wInf + wArmor + wAir + 1e-3f;
    wInf /= wSum;
    wArmor /= wSum;
    wAir /= wSum;
    const float lightShare = clampf(0.35f + 0.6f * eAir / eTotal, 0.2f, 0.85f);   // light gunships hit air

    // ----- Layer 3: plan
    float myPower = 0, enemyPower = 0;
    for (int id: army) myPower += kTypes[ents_[id].type].cost;
    for (int t = 0; t < T_COUNT; ++t) {
        if (!kTypes[t].building && t != T_WORKER) enemyPower += B.intel[t] * kTypes[t].cost;
    }
    if (gameTime_ - B.buildingsMarkT > 60) {
        B.buildingsMarkT = gameTime_;
        B.buildingsMark = buildings;
    }
    bool losingBase = buildings + 2 <= B.buildingsMark;
    if (gameTime_ >= B.planUntil) {
        if (B.failedWaves >= 2 || losingBase) {
            B.plan = AiBrain::DEFEND;   // dig in, tech up, come back with a bigger wave
            B.planUntil = gameTime_ + 120;
            B.failedWaves = 0;
            P.aiWaveSize = std::min(40, P.aiWaveSize + 4);
        } else if (myPower > 1500 && myPower > 1.8f * enemyPower && gameTime_ > P.aiFirstAttack) {
            B.plan = AiBrain::PUSH;     // clearly ahead: keep the pressure on
            B.planUntil = gameTime_ + 90;
        } else {
            B.plan = AiBrain::BUILD;
        }
    }

    // ----- Workers
    for (int id: workers) {
        Entity &w = ents_[id];
        if (w.order != O_IDLE) continue;
        int h = nearestHQ(me, w.pos);
        orderGather(w, nearestOre(h >= 0 ? ents_[h].pos : home, 16 * TILE, me));
    }
    // Two workers drawing fuel at every refinery, taken from the ore line.
    for (int r: refineries) {
        int crew = 0;
        for (int id: workers) {
            const Entity &w = ents_[id];
            crew += (w.order == O_GATHER || w.order == O_RETURN) && w.mineral == r;
        }
        for (; crew < kOilWorkers; ++crew) {
            int best = -1;
            float bestD = 1e18f;
            for (int id: workers) {
                const Entity &w = ents_[id];
                const Entity *m = ent(w.mineral);
                bool onOre = w.order == O_GATHER && w.cargo == 0 && (!m || m->type != T_REFINERY);
                float d = distSq(w.pos, ents_[r].pos);
                if (onOre && d < bestD && reachable(w.pos, ents_[r].pos)) {
                    bestD = d;
                    best = id;
                }
            }
            if (best < 0) break;
            orderGather(ents_[best], r);
        }
    }
    // Resume construction that lost its builder.
    for (int id: incomplete) {
        Entity &b = ents_[id];
        const Entity *bl = ent(b.builder);
        if (bl && bl->order == O_CONSTRUCT && bl->target == b.id) continue;
        int best = -1;
        float bestD = 1e18f;
        for (int w: workers) {
            const Entity &we = ents_[w];
            if (we.order == O_BUILD || we.order == O_CONSTRUCT || !reachable(we.pos, b.pos)) continue;
            float d = distSq(we.pos, b.pos);
            if (d < bestD) {
                bestD = d;
                best = w;
            }
        }
        if (best >= 0) orderConstruct(ents_[best], b.id);
    }
    // Train workers at every base until the economy target is met.
    int queuedWorkers = 0;
    for (int h: hqs) {
        for (EType q: ents_[h].queue) queuedWorkers += q == T_WORKER;
    }
    int nWorkers = (int) workers.size() + queuedWorkers;
    int wantWorkers = (int) lerpf(12, 20, B.economy) + kOilWorkers * std::max(2, (int) refineries.size()) +
                      8 * std::max(0, (int) hqs.size() - 1);
    wantWorkers = std::min(wantWorkers, 44);
    for (int h: hqs) {
        if (nWorkers >= wantWorkers) break;
        if (ents_[h].queue.empty() && tryTrain(ents_[h], T_WORKER)) nWorkers++;
    }

    // ----- Buildings: the first thing wanted gets built this think
    int prodCount = count[T_BARRACKS] + count[T_FACTORY] + count[T_AIRFIELD] + (int) hqs.size();
    bool depotBusy = pending[T_STORAGE] > 0;
    for (int id: incomplete) depotBusy |= ents_[id].type == T_STORAGE;
    const bool hasBarracks = hasComplete(me, T_BARRACKS), hasFactory = hasComplete(me, T_FACTORY);
    const float techNeed = std::max(wArmor, wAir);
    auto want = [&](EType t) { return count[t] + pending[t]; };

    int wantBarracks = nWorkers >= lerpf(13, 7, B.aggression) ? 1 : 0;
    if (nWorkers >= 14) wantBarracks = 1 + (int) std::lround(wInf * 3 + (difficulty == D_HARD));
    if (rich) wantBarracks++;
    wantBarracks = std::min(wantBarracks, 5);
    int wantFactory = techNeed > 0.12f && nWorkers >= lerpf(18, 10, techNeed) ? 1 : 0;
    if (wantFactory && rich && wArmor > 0.45f) wantFactory = 2;
    int wantAirfield = hasFactory && (landlocked || wAir > 0.2f) ? 1 : 0;
    if (wantAirfield && rich) wantAirfield = (landlocked || wAir > 0.5f) ? 3 : 2;
    bool airFirst = landlocked || wAir > 0.45f;   // air styles skip ahead of defenses
    int wantTurrets = (int) std::lround(B.defense * 4) + (eAir > 3) + (B.plan == AiBrain::DEFEND ? 2 : 0);
    wantTurrets = std::min(wantTurrets, 8);
    int wantBunkers = (int) std::lround(B.defense * 2) + (B.plan == AiBrain::DEFEND);
    int wantSmelters = 2 + (int) std::lround(B.economy * 3) + difficulty;
    bool wantExpand = B.expand > 0.3f && B.plan != AiBrain::DEFEND && nWorkers >= wantWorkers - 3 &&
                      ore_[me] >= 400 && gameTime_ > lerpf(520, 200, B.expand) &&
                      want(T_HQ) < 1 + (int) std::lround(B.expand * 2);

    // Lost every HQ but still have workers: rebuild one before anything else, saving up for it.
    const bool needHQ = want(T_HQ) == 0 && !workers.empty();
    bool wantBuilding = true;
    if (needHQ) {
        if (ore_[me] >= kTypes[T_HQ].cost) aiRebuildHQ(me, workers);
    } else if (supplyUsed_[me] + 2 + prodCount * 2 >= supplyCap_[me] && !depotBusy) {
        aiBuild(me, T_STORAGE, home);
    } else if (want(T_BARRACKS) < wantBarracks && hasComplete(me, T_STORAGE)) {
        aiBuild(me, T_BARRACKS, home);
    } else if (hasBarracks && want(T_REFINERY) < 2 * std::max(1, (int) hqs.size()) &&
               [&] {
                   for (int h: hqs) {
                       if (aiBuild(me, T_REFINERY, ents_[h].pos)) return true;
                   }
                   return false;
               }()) {
        // fuel at every base
    } else if (hasBarracks && want(T_FACTORY) < wantFactory) {
        aiBuild(me, T_FACTORY, home);
    } else if (airFirst && want(T_AIRFIELD) < wantAirfield) {
        aiBuild(me, T_AIRFIELD, home);
    } else if (hasBarracks && want(T_TURRET) < wantTurrets) {
        aiBuild(me, T_TURRET, home);
    } else if (hasBarracks && want(T_BUNKER) < wantBunkers) {
        aiBuild(me, T_BUNKER, home);
    } else if (want(T_AIRFIELD) < wantAirfield) {
        aiBuild(me, T_AIRFIELD, home);
    } else if (wantExpand && aiExpand(me, home)) {
        // a new base
    } else if (hasBarracks && want(T_SMELTER) < wantSmelters &&
               [&] {
                   for (int h: hqs) {
                       if (aiBuild(me, T_SMELTER, ents_[h].pos)) return true;
                   }
                   return false;
               }()) {
    } else if (hasBarracks && eAir > 2.5f && want(T_FLAK_CANNON) < std::min(4, 1 + (int) (eAir / 4))) {
        aiBuild(me, T_FLAK_CANNON, home);
    } else if (hasFactory && want(T_RADAR) < 1 && (eSneaky > 0.5f || gameTime_ > 480)) {
        aiBuild(me, T_RADAR, home);
    } else if (hasBarracks && want(T_HOSPITAL) < 1 && wInf > 0.35f && gameTime_ > 420 && fuel_[me] > 150) {
        aiBuild(me, T_HOSPITAL, home);
    } else if (hasFactory && want(T_REPAIR_BAY) < 1 && (wArmor + wAir) > 0.5f && gameTime_ > 480 && fuel_[me] > 150) {
        aiBuild(me, T_REPAIR_BAY, home);
    } else if (hasComplete(me, T_MACHINE_SHOP) && want(T_SHIELD_GEN) < (B.defense > 0.6f ? 2 : 1) &&
               (B.defense > 0.55f || fuel_[me] > 500) && gameTime_ > 540) {
        aiBuild(me, T_SHIELD_GEN, home);
    } else if (hasComplete(me, T_SKY_DOCK) && want(T_UPLINK) < 1 && fuel_[me] > 600 && gameTime_ > 840 && difficulty >= D_NORMAL) {
        aiBuild(me, T_UPLINK, home);
    } else {
        wantBuilding = false;
    }

    // ----- Production: the preferred kinds of producer spend first
    int reserve = needHQ ? kTypes[T_HQ].cost : (wantBuilding ? 150 : 0);
    auto weightOf = [&](EType b) { return b == T_BARRACKS ? wInf : b == T_FACTORY ? wArmor : wAir; };
    std::sort(producers.begin(), producers.end(),
              [&](int a, int b) { return weightOf(ents_[a].type) > weightOf(ents_[b].type); });
    for (int id: producers) {
        Entity &b = ents_[id];
        if (b.queue.size() >= 2 || weightOf(b.type) < 0.05f) continue;
        EType u = T_TANK;
        if (b.type == T_FACTORY && landlocked) continue;   // tanks can't leave the island
        const int nInf = count[T_GRUNT] + count[T_SNIPER] + count[T_OFFICER] + count[T_ROCKET] + count[T_FLAMER];
        const int nVeh = count[T_TANK] + count[T_ROVER] + count[T_HOWITZER] + count[T_FLAK];
        const int nAir = count[T_AIR_LIGHT] + count[T_AIR_HEAVY] + count[T_INTERCEPTOR] + count[T_DIRIGIBLE] + count[T_TENDER];
        const float airShare = eAir / eTotal, armorShare = eArmor / eTotal, infShare = eInf / eTotal, defShare = eDef / eTotal;
        auto ok = [&](EType t) { return kTypes[t].requires == T_COUNT || hasComplete(me, kTypes[t].requires); };
        if (b.type == T_AIRFIELD) {
            u = count[T_AIR_SCOUT] < 1 ? T_AIR_SCOUT : (rng_.f() < lightShare ? T_AIR_LIGHT : T_AIR_HEAVY);
            float roll = rng_.f();
            if (count[T_AIR_SCOUT] >= 1) {
                if (airShare > 0.2f && roll < airShare * 0.8f) u = T_INTERCEPTOR;   // hunt their airships
                else if (ok(T_DIRIGIBLE) && fuel_[me] > 450 && defShare > 0.1f && count[T_DIRIGIBLE] < 2 && roll < 0.35f) u = T_DIRIGIBLE;
                else if (ok(T_TENDER) && count[T_TENDER] < 1 + (B.style == S_AIR_FORCE) && roll > 0.8f) u = T_TENDER;
                else if (landlocked && count[T_MEDEVAC] < 1 && nInf > 4 && roll > 0.7f) u = T_MEDEVAC;
            }
        } else if (b.type == T_BARRACKS) {
            int wantOfficers = 1 + difficulty / 2;
            u = T_GRUNT;
            float roll = rng_.f();
            if (hasFactory && count[T_OFFICER] < wantOfficers) u = T_OFFICER;
            else if (count[T_MEDIC] < nInf / 8) u = T_MEDIC;
            else if (roll < 0.15f + 0.6f * (armorShare + airShare) * 0.5f) u = T_ROCKET;   // anti-armor / anti-air
            else if (roll < 0.35f + 0.4f * (infShare + defShare) * 0.5f && roll > 0.2f) u = T_FLAMER;
            else if (ok(T_INFILTRATOR) && B.style == S_RAIDER && count[T_INFILTRATOR] < 2 && roll > 0.85f) u = T_INFILTRATOR;
            else if (roll < 0.25f + 0.2f * armorShare) u = T_SNIPER;
        } else if (b.type == T_FACTORY) {
            float roll = rng_.f();
            if (airShare > 0.2f && count[T_FLAK] < 1 + nVeh / 3 && roll < 0.5f) u = T_FLAK;
            else if (ok(T_HOWITZER) && defShare > 0.08f && count[T_HOWITZER] < 1 + nVeh / 4 && roll < 0.6f) u = T_HOWITZER;
            else if (nVeh >= 5 && count[T_REPAIR_RIG] < 1 + nVeh / 8) u = T_REPAIR_RIG;
            else if (ok(T_MINELAYER) && count[T_MINELAYER] < 1 && B.defense > 0.45f && roll > 0.75f) u = T_MINELAYER;
        }
        (void) nAir;
        if (b.type == T_BARRACKS && fuel_[me] < kTypes[u].fuel) u = T_GRUNT;   // grunts need no fuel
        if (!ok(u)) u = b.type == T_BARRACKS ? T_GRUNT : b.type == T_FACTORY ? T_TANK : T_AIR_LIGHT;
        if (ore_[me] - reserve >= kTypes[u].cost && fuel_[me] >= kTypes[u].fuel) tryTrain(b, u);
    }

    aiUpgradesAndRepairs(me, workers, hqs, wInf, wArmor, wAir, landlocked);

    for (int up: uplinks) {
        Entity &ul = ents_[up];
        if (ul.charge < kUplinkCharge) continue;
        int best = -1, bestScore = 2;
        for (int id: live_) {
            const Entity &t = ents_[id];
            if (!t.alive || !isBuilding(t) || !hostile(me, t.owner) || !(t.seenBy & (1 << myTeam))) continue;
            int score = 0;
            for (int j: live_) {
                const Entity &o = ents_[j];
                if (!o.alive || o.owner < 0 || distSq(o.pos, t.pos) > kStrikeRadius * kStrikeRadius) continue;
                if (hostile(me, o.owner) && (isBuilding(o) ? (o.seenBy & (1 << myTeam)) != 0 : visibleTo(myTeam, o))) {
                    score += isBuilding(o) ? 2 : 1;
                } else if (allied(me, o.owner)) {
                    score -= 3;   // don't hit our own side
                }
            }
            if (score > bestScore) {
                bestScore = score;
                best = id;
            }
        }
        if (best >= 0) callStrike(ul, ents_[best].pos);
    }

    // ----- Military
    Vec2 center{mapW_ * TILE * 0.5f, mapH_ * TILE * 0.5f};
    Vec2 rally = home + normalize(center - home) * (7 * TILE);
    auto canReach = [&](const Entity &u, Vec2 p) { return isAir(u.type) || reachable(u.pos, p); };

    auto nearestHostileBuilding = [&](Vec2 from, bool needFuelTarget) {
        int best = -1;
        float bestD = 1e18f;
        for (int id: live_) {
            const Entity &e = ents_[id];
            if (!e.alive || !hostile(me, e.owner) || !isBuilding(e) || !(e.seenBy & (1 << myTeam))) continue;
            if (needFuelTarget && e.type != T_REFINERY && e.type != T_HQ) continue;
            float d = distSq(from, e.pos);
            if (d < bestD) {
                bestD = d;
                best = id;
            }
        }
        return best;
    };
    // Where to look for enemy bases: the start and expansion sites, nearest first, skipping
    // ones in sight right now and preferring ground the team has never explored.
    auto scoutTarget = [&](Vec2 from) {
        Vec2 best = center;
        float bestScore = 1e18f;
        auto consider = [&](Vec2 s) {
            int tx = std::min((int) (s.x / TILE), mapW_ - 1), ty = std::min((int) (s.y / TILE), mapH_ - 1);
            uint8_t v = teamVis_[myTeam][idx(tx, ty)];
            if (v == 2 || dist(s, home) < 20 * TILE) return;
            float score = dist(from, s) + (v == 1 ? 60 * TILE : 0.f);
            if (score < bestScore) {
                bestScore = score;
                best = s;
            }
        };
        for (const MapSite &s: starts_) consider(s.p * TILE);
        for (const MapSite &s: expansions_) consider(s.p * TILE);
        return best;
    };

    // Raiders on a mission are left alone until it's over.
    if (gameTime_ > B.raidUntil) B.raiders.clear();
    B.raiders.erase(std::remove_if(B.raiders.begin(), B.raiders.end(), [this](int id) { return !ent(id); }),
                    B.raiders.end());
    auto raiding = [&](int id) { return std::find(B.raiders.begin(), B.raiders.end(), id) != B.raiders.end(); };

    // Scouts roam; the rest splits into the strike force and the home guard.
    std::vector<int> strike, guard;
    for (int id: army) {
        Entity &u = ents_[id];
        if (u.type == T_AIR_SCOUT) {
            if (u.order == O_IDLE) orderMove(u, scoutTarget(u.pos), false);
        } else if (u.type == T_AIR_TRANSPORT || raiding(id)) {
            continue;
        } else if (u.type == T_MINELAYER) {
            // Seed mines on the approaches to the base, a few at a time.
            if (u.order == O_IDLE) {
                if (mines < 10 && u.cd <= 0 && ore_[me] > 150 && dist(u.pos, rally) < 9 * TILE) {
                    layMine(u);
                    ++mines;
                }
                if (u.cd > 0 || mines >= 10 || dist(u.pos, rally) > 9 * TILE) {
                    Vec2 spot = rally + fromAngle(rng_.range(0, 2 * kPi)) * (rng_.range(2, 8) * TILE);
                    if (reachable(u.pos, spot)) orderMove(u, spot, false);
                }
            }
            continue;
        } else if (u.type == T_INFILTRATOR) {
            // Slip into an enemy base and plant charges on whatever is there.
            if (u.order == O_IDLE && u.cd <= 0) {
                int target = nearestHostileBuilding(u.pos, false);
                if (target >= 0 && reachable(u.pos, ents_[target].pos)) orderAttack(u, target);
            }
            continue;
        } else if (!landlocked || isAir(u.type)) {
            strike.push_back(id);
        } else {
            guard.push_back(id);
        }
    }
    std::vector<int> defenders = strike;
    defenders.insert(defenders.end(), guard.begin(), guard.end());

    // Man the bunkers with nearby soldiers.
    for (int bk: bunkers) {
        const Entity &b = ents_[bk];
        int seats = kTransportSlots - (int) b.passengers.size();
        for (int id: live_) {
            if (seats <= 0) break;
            Entity &s = ents_[id];
            if (!s.alive || s.owner != me || !isInfantry(s.type) || inside(s) || s.order == O_BOARD) continue;
            if (dist(s.pos, b.pos) > 16 * TILE || raiding(id)) continue;
            orderBoard(s, bk);
            seats--;
        }
    }

    // Defend home: hostile units seen near our bases pull everyone back.
    int threat = -1;
    float threatD = 22 * TILE;
    std::vector<Vec2> bases = {home};
    for (int h: hqs) bases.push_back(ents_[h].pos);
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (!e.alive || !hostile(me, e.owner) || isBuilding(e) || inside(e) || !visibleTo(myTeam, e)) continue;
        for (Vec2 b: bases) {
            float d = dist(e.pos, b);
            if (d < threatD) {
                threatD = d;
                threat = id;
            }
        }
    }
    if (threat >= 0) {
        Vec2 p = ents_[threat].pos;
        for (int id: defenders) {
            Entity &u = ents_[id];
            bool busy = u.order == O_ATTACK_MOVE && u.target >= 0;
            if (!busy && dist(u.dest, p) > 4 * TILE && canReach(u, p)) orderMove(u, p, true);
        }
        return;
    }

    // Help an ally whose base is under attack.
    if (gameTime_ > B.helpUntil && B.plan != AiBrain::DEFEND && strike.size() >= 4) {
        int hurt = -1;
        float hurtD = 1e18f;
        for (int id: live_) {
            const Entity &e = ents_[id];
            if (!e.alive || !isBuilding(e) || e.owner == me || !allied(me, e.owner) || e.underAttack <= 0) continue;
            float d = distSq(e.pos, home);
            if (d < hurtD) {
                hurtD = d;
                hurt = id;
            }
        }
        if (hurt >= 0) {
            Vec2 p = ents_[hurt].pos;
            int sent = 0;
            for (int id: strike) {
                if (sent * 2 >= (int) strike.size()) break;   // send half
                Entity &u = ents_[id];
                if (!canReach(u, p)) continue;
                orderMove(u, p, true);
                sent++;
            }
            if (sent > 0) B.helpUntil = gameTime_ + 40;
        }
    }

    // Raids: a few fast units hit enemy refineries (or bases) while the main army waits.
    if (B.raid > 0.35f && gameTime_ > B.raidAt && B.raiders.empty() && B.plan != AiBrain::DEFEND) {
        int target = nearestHostileBuilding(home, true);
        if (target >= 0) {
            int size = 2 + (int) std::lround(B.raid * 4);
            std::vector<int> picks;
            for (EType pref: {T_AIR_LIGHT, T_TANK, T_GRUNT, T_SNIPER}) {
                for (int id: strike) {
                    if ((int) picks.size() >= size) break;
                    const Entity &u = ents_[id];
                    if (u.type == pref && canReach(u, ents_[target].pos)) picks.push_back(id);
                }
            }
            if ((int) picks.size() >= 2) {
                for (int id: picks) orderMove(ents_[id], ents_[target].pos, true);
                B.raiders = picks;
                B.raidUntil = gameTime_ + 60;
                strike.erase(std::remove_if(strike.begin(), strike.end(), [&](int id) { return raiding(id); }),
                             strike.end());
            }
        }
        B.raidAt = gameTime_ + lerpf(160, 55, B.raid);
    }

    // Main waves. Gunships are pricey, so an air-only wave can be smaller; a CPU that's ahead
    // attacks with less, and one that's digging in doesn't attack at all.
    int enemyLosses = 0;
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        if (hostile(me, i)) enemyLosses += lost_[i];
    }
    int waveNeed = landlocked ? std::max(4, P.aiWaveSize / 2) : P.aiWaveSize;
    if (B.plan == AiBrain::PUSH) waveNeed = std::max(4, waveNeed * 6 / 10);
    const Entity *teamT = ent(teamTarget_[myTeam]);
    bool joinTeam = teamT && hostile(me, teamT->owner) && gameTime_ - teamTargetT_[myTeam] < 60 &&
                    (int) strike.size() >= waveNeed * 6 / 10;

    if (!P.aiAttacking) {
        bool ready = gameTime_ >= P.aiFirstAttack && (int) strike.size() >= waveNeed;
        if (B.plan != AiBrain::DEFEND && (ready || joinTeam)) {
            int target = joinTeam ? teamT->id : nearestHostileBuilding(home, false);
            Vec2 dest = target >= 0 ? ents_[target].pos : scoutTarget(home);
            if (target >= 0 && !joinTeam) {
                teamTarget_[myTeam] = target;   // allies converge on the same structure
                teamTargetT_[myTeam] = gameTime_;
            }
            P.aiAttacking = true;
            P.aiWaveStart = gameTime_;
            P.aiWave++;
            P.aiWaveSize = std::min(40, P.aiWaveSize + 3 + difficulty);
            B.waveLaunched = (int) strike.size();
            B.enemyLossesAtWave = enemyLosses;
            for (int id: strike) {
                if (canReach(ents_[id], dest)) orderMove(ents_[id], dest, true);
            }
            return;
        }
        for (int id: defenders) {
            Entity &u = ents_[id];
            if (u.order == O_IDLE && dist(u.pos, rally) > 4 * TILE) orderMove(u, rally, true);
        }
        return;
    }

    // Attacking: keep pushing to the next structure. Pushing CPUs feed reinforcements straight in.
    int awayCount = 0;
    for (int id: strike) {
        Entity &u = ents_[id];
        bool away = dist(u.pos, home) > 25 * TILE;
        awayCount += away;
        if (u.order != O_IDLE) continue;
        if (away || B.plan == AiBrain::PUSH) {
            int target = nearestHostileBuilding(u.pos, false);
            Vec2 dest = target >= 0 ? ents_[target].pos : scoutTarget(u.pos);
            if (canReach(u, dest)) orderMove(u, dest, true);
        } else if (dist(u.pos, rally) > 4 * TILE) {
            orderMove(u, rally, true);
        }
    }
    for (int id: guard) {
        Entity &u = ents_[id];
        if (u.order == O_IDLE && dist(u.pos, rally) > 4 * TILE) orderMove(u, rally, true);
    }
    // The wave is over when nobody is out there any more. It failed if it cost the enemy little.
    if (awayCount == 0 && gameTime_ - P.aiWaveStart > 25.f) {
        P.aiAttacking = false;
        bool failed = enemyLosses - B.enemyLossesAtWave < std::max(3, B.waveLaunched / 2);
        B.failedWaves = failed ? B.failedWaves + 1 : 0;
    }
}

// Upgrade centers and research for the branches it fields, command center reinforcement,
// repairs, and the last-ditch self-destruct.
void Game::aiUpgradesAndRepairs(int me, const std::vector<int> &workers, const std::vector<int> &hqs, float wInf,
                                float wArmor, float wAir, bool landlocked) {
    PlayerState &P = pl_[me];
    AiBrain &B = P.brain;
    const int myTeam = P.team;
    Vec2 home = hqs.empty() ? startHome(P.corner) : ents_[hqs[0]].pos;

    // Which branches matter, best first. Vehicles are useless on an island.
    struct Line {
        int line;
        float w;
        EType center, needs;
    };
    std::vector<Line> lines = {{U_TROOPS, wInf, T_ARMORY, T_BARRACKS},
                               {U_VEHICLES, landlocked ? 0.f : wArmor, T_MACHINE_SHOP, T_FACTORY},
                               {U_AIR, wAir, T_SKY_DOCK, T_AIRFIELD}};
    std::sort(lines.begin(), lines.end(), [](const Line &a, const Line &b) { return a.w > b.w; });
    const bool rich = ore_[me] > 600;
    // Upgrade centers: the main branch once the economy is going, a second one when rich.
    int centersWanted = gameTime_ > lerpf(420, 240, B.economy) && ore_[me] > 350 ? (rich ? 2 : 1) : 0;
    for (int k = 0; k < centersWanted; ++k) {
        const Line &L = lines[k];
        if (L.w < 0.15f || !hasComplete(me, L.needs)) continue;
        bool have = false;
        for (int id: live_) {
            const Entity &e = ents_[id];
            have |= e.alive && e.owner == me && e.type == L.center;
            have |= e.alive && e.owner == me && e.order == O_BUILD && e.buildType == L.center;
        }
        if (!have) {
            aiBuild(me, L.center, home);
            break;
        }
    }
    // Research: keep every idle upgrade center busy, lower of weapons/armor first, keeping a
    // little ore back for the army.
    for (int id: live_) {
        Entity &b = ents_[id];
        if (!b.alive || b.owner != me || researchLine(b.type) < 0 || !b.complete || b.upgrading) continue;
        if (ore_[me] < 250) break;
        int line = researchLine(b.type);
        int first = upg_[me][line][0] <= upg_[me][line][1] ? UK_WEAPONS : UK_ARMOR;
        // Weapons and armor first; the sky dock then enlarges transports (islands need them most).
        int order[3] = {first, first == UK_WEAPONS ? UK_ARMOR : UK_WEAPONS, UK_CARGO};
        if (line == U_AIR && landlocked && upg_[me][line][UK_CARGO - 1] == 0) std::swap(order[1], order[2]);
        for (int kind: order) {
            if (!researchBlocked(b, kind)) {
                tryResearch(b, kind);
                break;
            }
        }
    }
    // Reinforce command centers: defensive CPUs early, everyone when digging in or rich.
    for (int h: hqs) {
        Entity &hq = ents_[h];
        bool wantIt = B.defense > 0.6f || B.plan == AiBrain::DEFEND || ore_[me] > 900;
        if (wantIt && !hq.upgrading && hq.level < maxFortify(T_HQ) && ore_[me] >= fortifyCost(T_HQ, hq.level) + 150) {
            tryFortify(hq);
        }
    }

    // Count what's near each command center.
    for (int h: hqs) {
        Entity &hq = ents_[h];
        int foes = 0, friends = 0;
        for (int id: live_) {
            const Entity &e = ents_[id];
            if (!e.alive || isBuilding(e) || dist(e.pos, hq.pos) > kSelfDestructRadius) continue;
            if (hostile(me, e.owner) && visibleTo(myTeam, e)) foes++;
            else if (allied(me, e.owner) && e.type != T_WORKER) friends++;
        }
        // Self-destruct: the HQ is about to fall to a big force we can't stop.
        if (hq.hp < maxHp(hq) * 0.2f && foes >= 8 && friends * 3 < foes) {
            selfDestruct(hq);
            return;
        }
    }

    // Repairs, when nothing hostile is close: one worker on each of the two worst-hurt buildings.
    bool quiet = true;
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (e.alive && !isBuilding(e) && hostile(me, e.owner) && visibleTo(myTeam, e) && dist(e.pos, home) < 20 * TILE) {
            quiet = false;
            break;
        }
    }
    if (!quiet || ore_[me] < 100) return;
    std::vector<int> hurt;
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (e.alive && e.owner == me && isBuilding(e) && e.complete && !isDeposit(e.type) && e.hp < maxHp(e) * 0.6f) {
            hurt.push_back(id);
        }
    }
    std::sort(hurt.begin(), hurt.end(), [this](int a, int b) { return ents_[a].hp / maxHp(ents_[a]) < ents_[b].hp / maxHp(ents_[b]); });
    if (hurt.size() > 2) hurt.resize(2);
    for (int b: hurt) {
        bool covered = false;
        for (int id: workers) covered |= ents_[id].order == O_REPAIR && ents_[id].target == b;
        if (covered) continue;
        int best = -1;
        float bestD = 1e18f;
        for (int id: workers) {
            const Entity &w = ents_[id];
            if (w.order != O_GATHER || w.cargo > 0 || !reachable(w.pos, ents_[b].pos)) continue;
            float d = distSq(w.pos, ents_[b].pos);
            if (d < bestD) {
                bestD = d;
                best = id;
            }
        }
        if (best >= 0) orderRepair(ents_[best], b);
    }
}

// Puts a new HQ back where the old one stood if that spot is free, otherwise at the nearest free
// spot around it (or around another start or expansion the workers can reach).
bool Game::aiRebuildHQ(int me, const std::vector<int> &workers) {
    Vec2 from = ents_[workers[0]].pos;
    std::vector<Vec2> sites = {startHome(pl_[me].corner)};
    for (const MapSite &s: expansions_) sites.push_back(s.p * TILE);
    for (const MapSite &s: starts_) sites.push_back(s.p * TILE);
    std::sort(sites.begin() + 1, sites.end(), [&](Vec2 a, Vec2 b) { return distSq(a, from) < distSq(b, from); });
    for (Vec2 p: sites) {
        if (!reachable(from, p)) continue;
        int cx = (int) (p.x / TILE), cy = (int) (p.y / TILE), bx = -1, by = -1;
        float bd = 1e18f;
        for (int y = cy - 7; y <= cy + 7; ++y) {
            for (int x = cx - 7; x <= cx + 7; ++x) {
                if (!canPlace(T_HQ, x - 2, y - 2, me)) continue;
                float d = (float) ((x - cx) * (x - cx) + (y - cy) * (y - cy));
                if (d < bd) {
                    bd = d;
                    bx = x - 2;
                    by = y - 2;
                }
            }
        }
        if (bx < 0) continue;
        Vec2 site = footprintCenter(T_HQ, bx, by);
        int best = -1;
        float bestD = 1e18f;
        for (int id: workers) {
            const Entity &w = ents_[id];
            if (w.order == O_BUILD || w.order == O_CONSTRUCT || !reachable(w.pos, site)) continue;
            float d = distSq(w.pos, site);
            if (d < bestD) {
                bestD = d;
                best = id;
            }
        }
        if (best < 0) continue;
        orderBuild(ents_[best], T_HQ, bx, by);
        return true;
    }
    return false;
}

// Starts a new base at the nearest open expansion our workers can walk to.
bool Game::aiExpand(int me, Vec2 home) {
    if (lacking(me, T_HQ)) return false;
    const MapSite *best = nullptr;
    float bestD = 1e18f;
    auto consider = [&](const MapSite &s) {
        Vec2 p = s.p * TILE;
        if (!reachable(home, p)) return;
        for (int id: live_) {   // taken already (by anyone's buildings)?
            const Entity &e = ents_[id];
            if (e.alive && isBuilding(e) && e.owner >= 0 && dist(e.pos, p) < 9 * TILE) return;
        }
        for (int id: live_) {   // someone's already on the way to build here
            const Entity &w = ents_[id];
            if (w.alive && w.order == O_BUILD && w.buildType == T_HQ && dist(footprintCenter(T_HQ, w.bx, w.by), p) < 9 * TILE) return;
        }
        float d = dist(home, p);
        if (d < bestD) {
            bestD = d;
            best = &s;
        }
    };
    for (const MapSite &s: expansions_) consider(s);
    for (const MapSite &s: starts_) consider(s);
    if (!best) return false;
    // The HQ goes on the free spot nearest the site's center.
    int cx = (int) best->p.x, cy = (int) best->p.y, bx = -1, by = -1;
    float bd = 1e18f;
    for (int y = cy - 7; y <= cy + 7; ++y) {
        for (int x = cx - 7; x <= cx + 7; ++x) {
            if (!canPlace(T_HQ, x - 2, y - 2, me)) continue;
            float d = (float) ((x - cx) * (x - cx) + (y - cy) * (y - cy));
            if (d < bd) {
                bd = d;
                bx = x - 2;
                by = y - 2;
            }
        }
    }
    if (bx < 0) return false;
    Vec2 site = footprintCenter(T_HQ, bx, by);
    int worker = -1;
    float wd = 1e18f;
    for (int id: live_) {
        const Entity &w = ents_[id];
        if (!w.alive || w.owner != me || w.type != T_WORKER || w.order == O_BUILD || w.order == O_CONSTRUCT) continue;
        float d = distSq(w.pos, site) + (w.cargo > 0 ? 1e5f : 0.f);
        if (d < wd && reachable(w.pos, site)) {
            wd = d;
            worker = id;
        }
    }
    if (worker < 0) return false;
    orderBuild(ents_[worker], T_HQ, bx, by);
    return true;
}

bool Game::aiBuild(int me, EType t, Vec2 home) {
    if (lacking(me, t)) return false;
    int tx, ty;
    if (!aiFindSite(me, t, home, tx, ty)) return false;
    Vec2 site = footprintCenter(t, tx, ty);
    int best = -1;
    float bestD = 1e18f;
    for (int id: live_) {
        const Entity &w = ents_[id];
        if (!w.alive || w.owner != me || w.type != T_WORKER) continue;
        if (w.order == O_BUILD || w.order == O_CONSTRUCT) continue;
        float d = distSq(w.pos, site) + (w.cargo > 0 ? 1e5f : 0.f);
        if (d < bestD && reachable(w.pos, site)) {
            bestD = d;
            best = id;
        }
    }
    if (best < 0) return false;
    orderBuild(ents_[best], t, tx, ty);
    return true;
}

bool Game::aiFindSite(int me, EType t, Vec2 home, int &outX, int &outY) {
    const TypeDef &td = kTypes[t];
    int hx = (int) (home.x / TILE), hy = (int) (home.y / TILE);

    // Smelters and refineries go on the nearest free deposit of the right kind.
    if (EType dep = depositFor(t); dep != T_COUNT) {
        float bestD = 18 * TILE;
        bool found = false;
        for (int id: live_) {
            const Entity &d = ents_[id];
            if (!d.alive || d.type != dep || d.cover >= 0 || !canPlace(t, d.tx, d.ty, me)) continue;
            bool claimed = false;   // a worker (any side) is already on its way to build here
            for (int w: live_) {
                const Entity &we = ents_[w];
                claimed |= we.alive && we.order == O_BUILD && we.bx == d.tx && we.by == d.ty;
            }
            float dd = dist(d.pos, home);
            if (claimed || dd >= bestD) continue;
            bestD = dd;
            outX = d.tx;
            outY = d.ty;
            found = true;
        }
        return found;
    }

    // Average ore position near home, so we keep the mining line clear.
    Vec2 mineralDir{0, 0};
    for (int id: live_) {
        const Entity &m = ents_[id];
        if (m.alive && (m.type == T_ORE || m.type == T_SMELTER) && dist(m.pos, home) < 10 * TILE) mineralDir += m.pos - home;
    }
    mineralDir = normalize(mineralDir);
    Vec2 center{mapW_ * TILE * 0.5f, mapH_ * TILE * 0.5f};
    bool defensive = t == T_TURRET || t == T_BUNKER;
    Vec2 prefer = defensive ? home + normalize(center - home) * (6 * TILE) : home;
    int homeRegion = regionAt(home);

    float bestScore = 1e18f;
    bool found = false;
    for (int y = hy - 14; y <= hy + 14; ++y) {
        for (int x = hx - 14; x <= hx + 14; ++x) {
            if (!canPlace(t, x, y, me)) continue;
            // Leave a one-tile corridor around every structure.
            bool crowded = false;
            for (int yy = y - 1; yy <= y + td.tilesH && !crowded; ++yy) {
                for (int xx = x - 1; xx <= x + td.tilesW; ++xx) {
                    if (inMap(xx, yy) && occ_[idx(xx, yy)] >= 0) {
                        crowded = true;
                        break;
                    }
                }
            }
            if (crowded) continue;
            Vec2 c = footprintCenter(t, x, y);
            if (region_[idx(x, y)] != homeRegion) continue;   // same side of any walls as the base
            Vec2 off = c - home;
            float d = length(off);
            if (d < 4 * TILE) continue;
            if (length(mineralDir) > 0 && dot(normalize(off), mineralDir) > 0.2f) continue;
            float score = dist(c, prefer) + rng_.range(0, 2 * TILE);
            if (score < bestScore) {
                bestScore = score;
                outX = x;
                outY = y;
                found = true;
            }
        }
    }
    return found;
}
