#include "Game.h"

// Behavior for the support, stealth and special units and buildings: medics and repair rigs,
// hospitals and repair bays, infiltrators and mines, drone tenders and their drones, shield
// generators, flak, wall foundations and the orbital uplink.

// ---------------------------------------------------------------------------------------------
// Shared helpers
// ---------------------------------------------------------------------------------------------

bool Game::cloaked(const Entity &e) const {
    if (e.type == T_MINE) return true;
    return e.type == T_INFILTRATOR && e.stealthT >= kStealthDelay;
}

void Game::heal(Entity &t, float hp) {
    if (!t.alive || hp <= 0) return;
    float before = t.hp;
    t.hp = std::min(maxHp(t), t.hp + hp);
    if (t.hp > before && rng_.f() < 0.25f) {
        Vec2 p = t.pos + Vec2(rng_.range(-6, 6), rng_.range(-10, 0));
        addFx(FX_SPARK, p, p, 0.35f, 5, rgba(.4f, 1, .5f));
    }
}

// Structures near a friendly shield generator take less damage.
float Game::shieldFactor(const Entity &t) const {
    if (!isBuilding(t)) return 1.f;
    for (int id: shields_) {
        const Entity &s = ents_[id];
        if (s.alive && s.complete && allied(s.owner, t.owner) && distSq(s.pos, t.pos) <= kShieldRadius * kShieldRadius) {
            return kShieldFactor;
        }
    }
    return 1.f;
}

// Flak bursts: only airships are hurt.
void Game::splashAir(Vec2 p, float radius, float amount, int owner, int attacker) {
    for (int id: live_) {
        Entity &e = ents_[id];
        if (!e.alive || !isAir(e.type) || !hostile(owner, e.owner) || inside(e)) continue;
        float d = std::max(0.f, dist(p, e.pos) - unitRadius(e));
        if (d <= radius) damage(e, d <= radius * 0.4f ? amount : amount * 0.5f, attacker);
    }
}

// Walls and gates go down as foundations right away, so several can be laid in a row; the
// selected workers (and any others nearby) build them one after another.
void Game::placeFoundation(EType t, int tx, int ty) {
    if (const char *why = lacking(PLAYER, t)) {
        message(why);
        return;
    }
    spend(PLAYER, t);
    int b = spawnBuilding(t, PLAYER, tx, ty, false);
    ents_[b].builder = -1;
    Vec2 site = ents_[b].pos;
    int best = -1;
    float bestD = 1e18f;
    for (int id: sel_) {
        const Entity *w = ent(id);
        if (!w || w->owner != PLAYER || w->type != T_WORKER || w->order == O_CONSTRUCT || w->order == O_BUILD) continue;
        float d = distSq(w->pos, site);
        if (d < bestD) {
            bestD = d;
            best = id;
        }
    }
    if (best >= 0) orderConstruct(ents_[best], b);
}

// ---------------------------------------------------------------------------------------------
// Units
// ---------------------------------------------------------------------------------------------

// Runs before the normal order logic. Returns true when it has fully handled the unit.
bool Game::updateSpecialUnit(Entity &e, float dt) {
    const TypeDef &td = kTypes[e.type];
    switch (e.type) {
        case T_MINE: {
            // Wait, hidden, for an enemy ground unit to roll over it.
            if (e.scan > 0) return true;
            e.scan = 0.15f;
            float reach = kMineTrigger + 2 * TILE, cell = TILE * kGridCell;
            int x0 = std::max(0, (int) ((e.pos.x - reach) / cell)), x1 = std::min(gridW_ - 1, (int) ((e.pos.x + reach) / cell));
            int y0 = std::max(0, (int) ((e.pos.y - reach) / cell)), y1 = std::min(gridH_ - 1, (int) ((e.pos.y + reach) / cell));
            for (int gy = y0; gy <= y1; ++gy) {
                for (int gx = x0; gx <= x1; ++gx) {
                    for (int id = gridHead_[gy * gridW_ + gx]; id >= 0; id = gridNext_[id]) {
                        const Entity &t = ents_[id];
                        if (!t.alive || isBuilding(t) || isAir(t.type) || inside(t) || t.type == T_MINE ||
                            !hostile(e.owner, t.owner) || dist(t.pos, e.pos) > kMineTrigger + unitRadius(t)) {
                            continue;
                        }
                        addFx(FX_EXPLODE, e.pos, e.pos, 0.45f, kMineSplash, rgba(1, .6f, .2f));
                        sfxAt(SFX_EXPLODE_S, e.pos, 0.8f);
                        Vec2 p = e.pos;
                        int owner = e.owner, id0 = e.id;
                        e.alive = false;   // gone before the blast, so it doesn't count as a loss
                        splashDamage(p, kMineSplash, kMineDamage, owner, id0);
                        return true;
                    }
                }
            }
            return true;
        }
        case T_DRONE:
            updateDrone(e, dt);
            return true;
        case T_MEDIC:
        case T_REPAIR_RIG: {
            // Patch up the most hurt friend in reach; when idle, walk over to someone nearby.
            // On other orders (marching with the army) they still treat anyone in reach.
            const bool medic = e.type == T_MEDIC;
            if (e.order == O_BOARD) return false;
            e.healT -= dt;
            auto fits = [&](const Entity &t) {
                return medic ? (isInfantry(t.type) || t.type == T_WORKER)
                             : (isVehicle(t.type) || (isBuilding(t) && t.complete && !isDeposit(t.type)));
            };
            Entity *cur = ent(e.target);
            if (cur && (!allied(cur->owner, e.owner) || !fits(*cur) || cur->hp >= maxHp(*cur) - 0.5f)) cur = nullptr;
            if (e.healT <= 0 || !cur) {
                // Pick the most hurt patient in reach (or, when idle, in sight).
                int best = -1;
                float bestNeed = 0;
                const float look = e.order == O_IDLE ? td.sight : td.range;
                for (int id: live_) {
                    const Entity &t = ents_[id];
                    if (!t.alive || t.id == e.id || !allied(t.owner, e.owner) || inside(t) || !fits(t)) continue;
                    if (t.hp >= maxHp(t) - 0.5f) continue;
                    float g = gap(e, t);
                    if (g > look) continue;
                    float need = (maxHp(t) - t.hp) / maxHp(t) - g / 4000.f;
                    if (need > bestNeed) {
                        bestNeed = need;
                        best = id;
                    }
                }
                e.target = best;
                cur = ent(best);
            }
            if (!cur) return false;
            Entity &t = *cur;
            if (gap(e, t) > td.range) {
                if (e.order == O_IDLE) approach(e, t, td.range * 0.8f, dt);
                return e.order == O_IDLE;
            }
            if (e.healT > 0) return e.order == O_IDLE;
            e.healT = 0.5f;
            Vec2 d = t.pos - e.pos;
            e.facing = std::atan2(d.y, d.x);
            float amount = (medic ? kMedicHeal : kRigRepair) * 0.5f;
            if (!medic) {
                // The rig spends ore as it welds.
                e.charge += amount * kRigOrePerHp;
                int whole = (int) e.charge;
                if (whole > 0) {
                    if (ore_[e.owner] < whole) return e.order == O_IDLE;
                    ore_[e.owner] -= whole;
                    e.charge -= whole;
                }
            }
            heal(t, amount);
            return e.order == O_IDLE;
        }
        case T_INFILTRATOR: {
            if (e.order != O_ATTACK) return false;
            Entity *t = ent(e.target);
            if (!t || !isBuilding(*t) || !hostile(e.owner, t->owner) || isDeposit(t->type)) {
                orderStop(e, false);
                return true;
            }
            if (!approach(e, *t, 4.f, dt)) return true;
            if (e.cd > 0) return true;
            // Plant a demolition charge that goes off a few seconds later.
            Vec2 p = closestPoint(*t, e.pos);
            Shot s{p, p, 0, kChargeFuse, t->id, e.owner, e.id, kChargeDamage, 0};
            s.bomb = true;
            shots_.push_back(s);
            e.cd = kChargeCooldown;
            e.stealthT = 0;
            orderStop(e, false);
            if (e.owner == PLAYER) message("CHARGE PLANTED");
            return true;
        }
        case T_TENDER: {
            // Keep the drone wing topped up.
            e.charge += dt;
            if (e.charge < kDroneBuild) return false;
            e.charge = 0;
            int drones = 0;
            for (int id: live_) {
                const Entity &d = ents_[id];
                drones += d.alive && d.type == T_DRONE && d.parent == e.id;
            }
            if (drones < kMaxDrones) {
                int d = spawn(T_DRONE, e.owner, e.pos + fromAngle(rng_.range(0, 2 * kPi)) * 20.f);
                ents_[d].parent = e.id;
            }
            return false;
        }
        case T_MEDEVAC: {
            e.healT -= dt;
            if (e.healT > 0) return false;
            e.healT = 0.5f;
            for (int id: e.passengers) {
                if (Entity *p = ent(id)) heal(*p, kMedevacHeal * 0.5f);
            }
            for (int id: live_) {
                Entity &t = ents_[id];
                if (t.alive && t.owner == e.owner && isInfantry(t.type) && !inside(t) &&
                    distSq(t.pos, e.pos) < (3 * TILE) * (3 * TILE)) {
                    heal(t, kMedevacHeal * 0.25f);
                }
            }
            return false;
        }
        default:
            return false;
    }
}

// Drones orbit their tender and dive at enemies near it; they fall when it does.
void Game::updateDrone(Entity &e, float dt) {
    Entity *home = ent(e.parent);
    if (!home) {
        kill(e);
        return;
    }
    const TypeDef &td = kTypes[e.type];
    Entity *t = ent(e.target);
    if (t && (!canTarget(e, *t) || dist(t->pos, home->pos) > kDroneLeash)) t = nullptr;
    if (!t && e.scan <= 0) {
        e.scan = 0.3f;
        int found = acquire(e, td.sight);
        t = ent(found);
        if (t && dist(t->pos, home->pos) > kDroneLeash) t = nullptr;
    }
    e.target = t ? t->id : -1;
    if (t) {
        fight(e, *t, dt, true);
        return;
    }
    float a = gameTime_ * 1.6f + e.id * 1.7f;
    Vec2 slot = home->pos + fromAngle(a) * (home->type == T_TENDER ? 40.f : 30.f);
    if (dist(e.pos, slot) > 4) moveDirect(e, slot, dt);
}

void Game::layMine(Entity &layer) {
    if (layer.type != T_MINELAYER || layer.cd > 0) return;
    for (int id: live_) {
        const Entity &m = ents_[id];
        if (m.alive && m.type == T_MINE && distSq(m.pos, layer.pos) < TILE * TILE) {
            if (layer.owner == PLAYER) message("A MINE IS ALREADY HERE");
            return;
        }
    }
    if (ore_[layer.owner] < kMineCost) {
        if (layer.owner == PLAYER) message("NOT ENOUGH ORE");
        return;
    }
    ore_[layer.owner] -= kMineCost;
    spawn(T_MINE, layer.owner, layer.pos);
    layer.cd = kMineLayCooldown;
    addFx(FX_MARK, layer.pos, layer.pos, 0.4f, 10, rgba(1, .8f, .3f));
}

// ---------------------------------------------------------------------------------------------
// Buildings
// ---------------------------------------------------------------------------------------------

void Game::updateSpecialBuilding(Entity &e, float dt) {
    switch (e.type) {
        case T_HOSPITAL:
        case T_REPAIR_BAY: {
            e.healT -= dt;
            if (e.healT > 0) return;
            e.healT = 1.f;
            const bool hospital = e.type == T_HOSPITAL;
            const float r = hospital ? kHospitalRadius : kBayRadius;
            for (int id: live_) {
                Entity &t = ents_[id];
                if (!t.alive || t.owner != e.owner || inside(t) || isBuilding(t)) continue;
                bool fits = hospital ? (isInfantry(t.type) || t.type == T_WORKER) : (isVehicle(t.type) || isAir(t.type));
                if (fits && gap(e, t) <= r) heal(t, hospital ? kHospitalHeal : kBayRepair);
            }
            return;
        }
        case T_UPLINK:
            e.charge = std::min(kUplinkCharge, e.charge + dt);
            return;
        default:
            return;
    }
}

// ---------------------------------------------------------------------------------------------
// Orbital strikes
// ---------------------------------------------------------------------------------------------

void Game::callStrike(Entity &uplink, Vec2 p) {
    if (uplink.type != T_UPLINK || !uplink.complete || uplink.charge < kUplinkCharge) return;
    uplink.charge = 0;
    strikes_.push_back({p, 0, uplink.owner, uplink.id});
    // Everyone gets the warning: it's a big, visible event.
    message(uplink.owner == PLAYER ? "ORBITAL STRIKE LAUNCHED" : "WARNING: ORBITAL STRIKE INCOMING", 4.f);
    sfxUi(SFX_ALERT, 0.9f);
    pingPos_ = p;
    pingT_ = kStrikeDelay + 1;
    pingOwner_ = uplink.owner == PLAYER ? PLAYER : -1;
}

void Game::updateStrikes(float dt) {
    for (size_t i = 0; i < strikes_.size();) {
        Strike &s = strikes_[i];
        s.t += dt;
        if (s.t < kStrikeDelay) {
            ++i;
            continue;
        }
        Strike hit = s;
        strikes_.erase(strikes_.begin() + (long) i);
        // The beam: hurts everything inside the circle, air and ground, friend and foe.
        for (int id: live_) {
            Entity &e = ents_[id];
            if (!e.alive || e.owner < 0 || inside(e)) continue;
            float d;
            if (isBuilding(e)) {
                float hx, hy;
                halfExtents(e, hx, hy);
                d = pointRectDist(hit.p, e.pos, hx, hy);
            } else {
                d = std::max(0.f, dist(hit.p, e.pos) - unitRadius(e));
            }
            if (d <= kStrikeRadius) damage(e, kStrikeDamage * (d <= kStrikeRadius * 0.5f ? 1.f : 0.6f), hit.source);
        }
        addFx(FX_FLASH, hit.p, hit.p, 0.6f, kStrikeRadius * 1.1f, rgba(.7f, .9f, 1));
        addFx(FX_EXPLODE, hit.p, hit.p, 1.2f, kStrikeRadius * 0.6f, rgba(1, .7f, .3f));
        for (int k = 0; k < 16; ++k) {
            Vec2 p = hit.p + fromAngle(k * 0.39f + rng_.range(-0.1f, 0.1f)) * (kStrikeRadius * rng_.range(0.3f, 1.f));
            addFx(FX_EXPLODE, p, p, 0.5f + rng_.f() * 0.6f, rng_.range(18, 40), rgba(1, .6f, .2f));
        }
        sfxAt(SFX_ORBITAL, hit.p, 1.f);
        if (hit.owner == PLAYER || hostile(hit.owner, PLAYER)) battleHeat_ = std::min(60.f, battleHeat_ + 15);
    }
}
