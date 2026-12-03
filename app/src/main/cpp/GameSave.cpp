#include "Game.h"

#include <cstdio>
#include <cstring>
#include <type_traits>

#include "AndroidOut.h"

// Saving and resuming a match. The whole simulation state is written to one binary file in
// the app's storage: when you choose SAVE & QUIT, and whenever the app goes to the background
// mid-match (Android may close it while it's out of sight). The title screen offers to resume
// it. Finishing or starting a match deletes it.

namespace {

constexpr uint32_t kMagic = 0x56535041;   // "APSV"
constexpr uint32_t kVersion = 3;

struct Writer {
    std::vector<uint8_t> buf;
    static constexpr bool reading = false;

    void raw(const void *p, size_t n) {
        const auto *b = static_cast<const uint8_t *>(p);
        buf.insert(buf.end(), b, b + n);
    }
    template<class T> void operator()(T &v);
    template<class T> void operator()(std::vector<T> &v) {
        uint32_t n = (uint32_t) v.size();
        raw(&n, sizeof n);
        for (T &x: v) (*this)(x);
    }
    template<class T> void operator()(std::deque<T> &v) {
        uint32_t n = (uint32_t) v.size();
        raw(&n, sizeof n);
        for (T &x: v) (*this)(x);
    }
};

struct Reader {
    const uint8_t *p, *end;
    bool ok = true;
    static constexpr bool reading = true;

    void raw(void *dst, size_t n) {
        if (!ok || (size_t) (end - p) < n) {
            ok = false;
            std::memset(dst, 0, n);
            return;
        }
        std::memcpy(dst, p, n);
        p += n;
    }
    uint32_t count() {
        uint32_t n = 0;
        raw(&n, sizeof n);
        if (n > (uint32_t) (end - p)) ok = false;   // every element takes at least a byte
        return ok ? n : 0;
    }
    template<class T> void operator()(T &v);
    template<class T> void operator()(std::vector<T> &v) {
        v.resize(count());
        for (T &x: v) (*this)(x);
    }
    template<class T> void operator()(std::deque<T> &v) {
        v.resize(count());
        for (T &x: v) (*this)(x);
    }
};

template<class A>
void io(A &a, Entity &e) {
    a(e.id), a(e.type), a(e.owner), a(e.alive), a(e.pos), a(e.hp), a(e.facing), a(e.flash), a(e.underAttack);
    a(e.order), a(e.dest), a(e.target), a(e.mineral), a(e.cargo), a(e.cargoFuel);
    a(e.work), a(e.cd), a(e.repath), a(e.scan), a(e.path), a(e.pathIdx), a(e.moving), a(e.firing);
    a(e.stuckT), a(e.stuckRef), a(e.stuckCount), a(e.repathCount), a(e.buildType), a(e.bx), a(e.by);
    a(e.transport), a(e.passengers);
    a(e.tx), a(e.ty), a(e.complete), a(e.progress), a(e.builder), a(e.queue), a(e.trainT), a(e.level);
    a(e.upgrading), a(e.research), a(e.upgradeTime), a(e.hasRally), a(e.rally), a(e.rallyTarget);
    a(e.seen), a(e.seenBy), a(e.amount), a(e.miner), a(e.miner2), a(e.cover), a(e.deposit), a(e.kills);
    a(e.stealthT), a(e.deployT), a(e.healT), a(e.charge), a(e.parent);
}

template<class A>
void io(A &a, AiBrain &b) {
    a(b.style), a(b.aggression), a(b.economy), a(b.defense), a(b.expand), a(b.raid);
    a(b.wInf), a(b.wArmor), a(b.wAir), a(b.intel), a(b.plan), a(b.planUntil);
    a(b.waveTarget), a(b.waveLaunched), a(b.enemyLossesAtWave), a(b.failedWaves);
    a(b.buildingsMark), a(b.buildingsMarkT), a(b.raiders), a(b.raidAt), a(b.raidUntil), a(b.helpUntil);
}

template<class T>
void Writer::operator()(T &v) {
    if constexpr (std::is_trivially_copyable_v<T>) raw(&v, sizeof v);
    else io(*this, v);
}

template<class T>
void Reader::operator()(T &v) {
    if constexpr (std::is_trivially_copyable_v<T>) raw(&v, sizeof v);
    else io(*this, v);
}

}  // namespace

template<class A>
void Game::serialize(A &a) {
    a(setup_), a(victory_), a(gameTime_), a(rng_), a(mapW_), a(mapH_), a(mapType_);
    a(terrain_), a(shade_), a(occ_), a(region_), a(vis_);
    for (auto &v: teamVis_) a(v);
    a(starts_), a(expansions_);
    a(ents_);
    a(ore_), a(fuel_), a(lost_), a(upg_), a(teamTarget_), a(teamTargetT_);
    for (PlayerState &p: pl_) {
        a(p.active), a(p.human), a(p.alive), a(p.team), a(p.corner), a(p.difficulty);
        a(p.aiTimer), a(p.aiIncome), a(p.aiBank), a(p.aiFuelBank), a(p.aiFirstAttack), a(p.aiWaveStart);
        a(p.aiWaveSize), a(p.aiWave), a(p.aiAttacking), a(p.brain);
    }
    a(shots_), a(fogTimer_), a(strikes_);
    a(stats_);
    for (auto &h: armyHist_) a(h);
    for (auto &s: squads_) a(s);
    a(cam_), a(scale_), a(sel_);
}

bool Game::saveMatch() {
    if (dataPath_.empty() || screen_ != SCR_PLAY) return false;
    Writer w;
    uint32_t head[2] = {kMagic, kVersion};
    w.raw(head, sizeof head);
    serialize(w);
    // Write to a temporary file first so a crash mid-write can't leave a broken save.
    std::string tmp = savePath() + ".tmp";
    FILE *f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(w.buf.data(), 1, w.buf.size(), f) == w.buf.size();
    ok = fclose(f) == 0 && ok;
    if (ok) ok = std::rename(tmp.c_str(), savePath().c_str()) == 0;
    hasSave_ = ok;
    aout << "saved match: " << w.buf.size() << " bytes, ok=" << ok << std::endl;
    return ok;
}

bool Game::loadMatch() {
    if (dataPath_.empty()) return false;
    FILE *f = fopen(savePath().c_str(), "rb");
    if (!f) {
        hasSave_ = false;
        return false;
    }
    std::vector<uint8_t> data;
    uint8_t chunk[65536];
    size_t n;
    while ((n = fread(chunk, 1, sizeof chunk, f)) > 0) data.insert(data.end(), chunk, chunk + n);
    fclose(f);

    Reader r{data.data(), data.data() + data.size()};
    uint32_t head[2] = {};
    r.raw(head, sizeof head);
    if (!r.ok || head[0] != kMagic || head[1] != kVersion) {
        deleteSave();
        return false;
    }
    serialize(r);
    const int N = mapW_ * mapH_;
    bool sane = r.ok && r.p == r.end && mapW_ > 0 && mapH_ > 0 && (int) terrain_.size() == N &&
                (int) occ_.size() == N && (int) vis_.size() == N && (int) region_.size() == N;
    for (auto &v: teamVis_) sane = sane && (int) v.size() == N;
    for (auto &v: teamDet_) v.assign(N, 0);   // rebuilt by the fog pass below
    if (!sane) {
        // Corrupt: drop it and leave the half-loaded state behind on the title screen.
        deleteSave();
        ents_.clear();
        live_.clear();
        screen_ = SCR_TITLE;
        message("SAVED MATCH COULD NOT BE LOADED");
        return false;
    }

    // Scratch state that isn't saved.
    gCost_.assign(N, 0);
    parent_.assign(N, -1);
    openGen_.assign(N, 0);
    closedGen_.assign(N, 0);
    searchGen_ = 0;
    fx_.clear();
    simAccum_ = 0;
    battleHeat_ = battleHold_ = anyAlertCd_ = 0;
    for (float &c: alertCd_) c = 0;
    selfDestructArm_ = -1;
    alertCooldown_ = pingT_ = msgT_ = 0;
    mode_ = MODE_NORMAL;
    gesture_ = G_NONE;
    numTouches_ = 0;
    lastSquad_ = -1;
    needCenter_ = false;
    rebuildLive();
    rebuildGrid();
    updateSupply();
    updateFog();
    screen_ = SCR_PLAY;
    paused_ = true;   // pick up where you left off, on the pause menu
    return true;
}

void Game::deleteSave() {
    hasSave_ = false;
    if (dataPath_.empty()) return;
    std::remove(savePath().c_str());
}

void Game::onPause() {
    if (screen_ == SCR_PLAY) {
        saveMatch();
        paused_ = true;
    }
}
