#include "Sprites.h"

#include "Game.h"

// clang-format off
static const char *const kWorker[] = {
    ".....KKKKK.......",
    "....KYYYYYK......",
    "...KYYWYYYYK.....",
    "....KVVVSSK......",
    "....KvvSSSK......",
    ".....KSSSK.......",
    "...KKOOAOOKK.....",
    "..KOOOOAOOOOK....",
    "..KOoKOAOKoOKKK..",
    "..KOK.KOOOKMMLLK.",
    "..KSK.KoooKKKKMK.",
    "...K..KOKOK...K..",
    ".....KOK.KOK.....",
    ".....KOK.KOK.....",
    "....KGGK.KGGK....",
    "....KKKK.KKKK....",
};

static const char *const kMarine[] = {
    ".....KKKKK.......",
    "....KAHHAAK......",
    "....KAAAVVVK.....",
    ".KK.KaAAVvvK.....",
    "KgGKKKaaaaKK.....",
    "KGKHHAAKaaKK.....",
    "KKHAAAAAKKKKKKK..",
    ".KAAAAAaKgggggggK",
    ".KaAAAaKAAGGGGKK.",
    "..KaaaKaAaKGK....",
    "...KKKaAaaK.K....",
    "....KaaKKaaK.....",
    "....KAAK.KAAK....",
    "...KAAAK.KAAAK...",
    "...KKKKK.KKKKK...",
};

static const char *const kSniper[] = {
    ".....KKKK..............",
    "....KaAAAK.............",
    "....KAAVVK.............",
    "....KaAvvK.............",
    ".....KKKK...KKKKKK.....",
    "...KKaAAaK.KKVVVVKK....",
    "..KaAAAAAaKKGGGGGGKKKKK",
    "..KAAAAAAKKgggggggggggK",
    "..KaAAAAKAAGKKKKKKKKKK.",
    "...KaAAAKaaK...........",
    "...KaaaaaKK............",
    "...KaK.KaK.............",
    "...KaK.KaK.............",
    "...KAK.KAAK............",
    "..KAAK.KAAAK...........",
    "..KKKK.KKKKK...........",
};

static const char *const kOfficer[] = {
    "..KK..............",
    "..KAAAAK..........",
    "..KAHAAAK.........",
    "..KAAAAK..........",
    "..K.KKKKKK........",
    "..K.KaaaaaaK......",
    "..K.KYaaaaaaK.....",
    "..K.KSSSSSK.......",
    "..K.KSSKSSK.......",
    "..K..KsSSK........",
    "..KKKaAYAAKK......",
    "..KaAAAAAAaAKKKK..",
    "...KaAAAAAKSGGGK..",
    "...KaaAAAaKKKKK...",
    "....KaKKKaK.......",
    "....KaK.KaK.......",
    "...KGGK.KGGK......",
    "...KKKK.KKKK......",
};

static const char *const kTank[] = {
    "...........KKKKKKK..........",
    "..........KaAAAAHAK.........",
    "..........KAAAAAAAKKKKKKKKKK",
    ".........KKAAAAAAAKggggggggK",
    ".........KaaAAAAAaKKKKKKKKKK",
    "....KKKKKKKKKKKKKKKKKKKK....",
    "...KMLLLLLLLLLLLLLLLLLLMK...",
    "..KMAAAAAAAAAAAAAAAAAAAAMK..",
    "..KMaaaaaaaaaaaaaaaaaaaaMMK.",
    ".KTTTTTTTTTTTTTTTTTTTTTTTTK.",
    ".KTtKTtKTtKTtKTtKTtKTtKTtTK.",
    ".KTttTTttTTttTTttTTttTTttTK.",
    "..KTTTTTTTTTTTTTTTTTTTTTTK..",
    "...KKKKKKKKKKKKKKKKKKKKKK...",
};

static const char *const kRover[] = {
    ".................K........",
    "................KVK.......",
    "...KK...........KVK.......",
    "...KMK..........KVVK......",
    "...KMK.........KKKKKKKK...",
    "KKKKMKKKKKKKKKKKAAAAAAAKK.",
    "KLLLLLLLLLLLLLLLAHHAAAAAAK",
    "KAAAAAAAAAAAAAAAAAAAAAAAYK",
    "KaaaaaaaaaaaaaaaaaaaaaaaaK",
    "KKKKGGGGKKKKKKKKKKKGGGGKKK",
    "...KGggtGK.......KGggtGK..",
    "...KGtggGK.......KGtggGK..",
    "....KGGGK.........KGGGK...",
    ".....KKK...........KKK....",
};
// Airships: team-colored gasbags with a metal gondola slung underneath, facing right.
static const char *const kSkyScout[] = {
    ".....KKKKKKKK.....",
    "...KKHHHHAAAAKK.KK",
    "..KHHAAAAAAAAAaKAK",
    ".KAAAAAAAAAAAAAaKK",
    ".KaAAAAAAAAAAAaaKK",
    "..KaaaaaaaaaaaaKAK",
    "...KKKKKKKKKKKK.KK",
    ".......KMVVK......",
    "........KKK.......",
};

static const char *const kLightGunship[] = {
    "......KKKKKKKKKKK.......",
    "....KKHHHHHAAAAAAKK..KKK",
    "...KHHAAAAAAAAAAAAaK.KAK",
    "..KHAAAAAAAAAAAAAAAaKKAK",
    ".KAAAAAAAAAAAAAAAAAAaKAK",
    ".KaAAAAAAAAAAAAAAAAaaKAK",
    "..KaaAAAAAAAAAAAAaaaKKAK",
    "...KKaaaaaaaaaaaaaKK.KKK",
    ".....KKKKKKKKKKKKKK.....",
    ".......KMMLLLVVMK.......",
    "......KGKMMMMMMKGKKKKK..",
    "......KGggggggggggggggK.",
    ".......KKKKKKKKKKKKKKK..",
};

static const char *const kHeavyGunship[] = {
    ".........KKKKKKKKKKKKKK.........",
    "......KKKHHHHHHAAAAAAAAKKK...KKK",
    "....KKHHHAAAAAAAAAAAAAAAAaKK.KAK",
    "...KHHAAAAAAAAAAAAAAAAAAAAaaKKAK",
    "..KHAAAAAAYAAAAAAAAAYAAAAAAaKKAK",
    ".KAAAAAAAAYAAAAAAAAAYAAAAAAAaKAK",
    ".KAAAAAAAAYAAAAAAAAAYAAAAAAaaKAK",
    ".KaAAAAAAAYAAAAAAAAAYAAAAAaaaKAK",
    "..KaaAAAAAAAAAAAAAAAAAAAaaaaKKAK",
    "...KKaaaaaaaaaaaaaaaaaaaaaKK.KKK",
    ".....KKKKKKKKKKKKKKKKKKKKKK.....",
    "......KMMMMMLLLLLLLLLVVVMMK.....",
    "....KKKMmmmmmmmmmmmmmmmmmMKKKK..",
    "...KGGKMmKGKmmKGKmmKGKmmmMKggggK",
    "....KKKKKKGKKKKGKKKKGKKKKKKKKKK.",
    "..........K....K....K...........",
};

static const char *const kAirTransport[] = {
    "........KKKKKKKKKKKKKK........",
    ".....KKKHHHHHHAAAAAAAAKKK..KKK",
    "...KKHHAAAAAAAAAAAAAAAAAaKK.KK",
    "..KHAAAAAAAAAAAAAAAAAAAAAAaKKK",
    ".KAAAAAAAAAAAAAAAAAAAAAAAAAaKK",
    ".KaAAAAAAAAAAAAAAAAAAAAAAAaaKK",
    "..KaaAAAAAAAAAAAAAAAAAAAaaaKKK",
    "...KKaaaaaaaaaaaaaaaaaaaaKK.KK",
    ".....KKKKKKKKKKKKKKKKKKKKK..KK",
    "....KMLLLLLLLLLLLLLLLLLLLLMK..",
    "....KMMVVMMVVMMVVMMVVMMMVVMK..",
    "....KMmmmmmmmmmmmmmmmmmmmmMK..",
    ".....KKKKKKKKKKKKKKKKKKKKKK...",
};
static const char *const kRocket[] = {
    "......KKKKK......",
    ".....KAHHAAK.....",
    ".....KAAAVVVK....",
    "KKKKKKKKKKKKKKKKK",
    "KgggggggggggggGGK",
    "KKKKKKKKKKKKKKKKK",
    "....KHAAAAKaK....",
    "...KAAAAAAaK.....",
    "...KaAAAAaK......",
    "....KaaaaK.......",
    "....KaAaaK.......",
    "....KaaKKaaK.....",
    "....KAAK.KAAK....",
    "...KAAAK.KAAAK...",
    "...KKKKK.KKKKK...",
};

static const char *const kMedic[] = {
    ".....KKKKK.......",
    "....KWWWWWK......",
    "....KWRWWVVK.....",
    "....KWWWWvvK.....",
    ".....KKKKKK......",
    "....KWWAAWWK.....",
    "...KWWWRWWWWK....",
    "...KWWRRRWWWK....",
    "...KWWWRWWWWK....",
    "....KAAAAAAK.....",
    "....KaaKKaaK.....",
    "....KAAK.KAAK....",
    "...KAAAK.KAAAK...",
    "...KKKKK.KKKKK...",
};

static const char *const kFlamer[] = {
    "......KKKKK........",
    ".....KAHHAAK.......",
    ".....KAAAVVVK......",
    "..KK.KaAAVvvK......",
    ".KYYKKKaaaaKK......",
    ".KYYKHAAAAaKKKKKKK.",
    ".KYYKAAAAAaKGGGGGKF",
    ".KYYKaAAAAKKKKKKKKF",
    ".KKKKaAAAaK........",
    "....KaaaaaK........",
    "....KaaKKaaK.......",
    "....KAAK.KAAK......",
    "...KAAAK.KAAAK.....",
    "...KKKKK.KKKKK.....",
};

static const char *const kInfiltrator[] = {
    ".....KKKKK.......",
    "....KGGGGGK......",
    "....KGGVVVK......",
    "....KGGGGGK......",
    ".....KKKKK.......",
    "....KGGAGGK......",
    "...KGGGAGGGK.....",
    "...KGGGAGGGKK....",
    "...KGKGAGKGYK....",
    "....KGGGGGK......",
    "....KGGKKGGK.....",
    "....KGGK.KGGK....",
    "...KGGGK.KGGGK...",
    "...KKKKK.KKKKK...",
};

static const char *const kHowitzer[] = {
    "..........KKKKKKK...............",
    ".........KaAAAAHAKKKKKKKKKKKKKKK",
    ".........KAAAAAAAKgggggggggggggK",
    ".........KaaAAAAAKKKKKKKKKKKKKKK",
    "....KKKKKKKKKKKKKKKKKKKK........",
    "...KMLLLLLLLLLLLLLLLLLLMK.......",
    "..KMAAAAAAAAAAAAAAAAAAAAMK......",
    "..KMaaaaaaaaaaaaaaaaaaaaMMK.....",
    ".KTTTTTTTTTTTTTTTTTTTTTTTTK.....",
    ".KTtKTtKTtKTtKTtKTtKTtKTtTK.....",
    ".KTttTTttTTttTTttTTttTTttTK.....",
    "..KTTTTTTTTTTTTTTTTTTTTTTK......",
    "...KKKKKKKKKKKKKKKKKKKKKK.......",
};

static const char *const kFlak[] = {
    "...................KK.KK....",
    "..................KgKKgK....",
    ".................KgK.KgK....",
    "................KgKKgK......",
    "...........KKKKKgKKgK.......",
    "..........KaAAAAHAAK........",
    "..........KaaAAAAAaK........",
    "....KKKKKKKKKKKKKKKKKKKK....",
    "...KMLLLLLLLLLLLLLLLLLLMK...",
    "..KMAAAAAAAAAAAAAAAAAAAAMK..",
    ".KTTTTTTTTTTTTTTTTTTTTTTTTK.",
    ".KTtKTtKTtKTtKTtKTtKTtKTtTK.",
    "..KTTTTTTTTTTTTTTTTTTTTTTK..",
    "...KKKKKKKKKKKKKKKKKKKKKK...",
};

static const char *const kRepairRig[] = {
    "..KKKKKKKKK...............",
    "..KYYYYYYYYK..............",
    "..KYKKKKKKYK..............",
    "..KYK....KYK..............",
    "..KGK....KKK.....KKKKKK...",
    "..KGK...........KAAAVVKK..",
    "KKKGKKKKKKKKKKKKKAAAAVVAK.",
    "KLLLLLLLLLLLLLLLLAHHAAAAAK",
    "KAAAYAAAYAAAYAAAAAAAAAAAYK",
    "KaaaaaaaaaaaaaaaaaaaaaaaaK",
    "KKKKGGGGKKKKKKKKKKKGGGGKKK",
    "...KGggtGK.......KGggtGK..",
    "....KGGGK.........KGGGK...",
    ".....KKK...........KKK....",
};

static const char *const kMinelayer[] = {
    ".................KKKKKK...",
    "..KKKKKKKKKKKK..KAAAVVKK..",
    "..KYKYKYKYKYKK..KAAAAVVAK.",
    "..KKYKYKYKYKYK..KAAAAAAAK.",
    "KKKKKKKKKKKKKKKKKAAAAAAAKK",
    "KLLLLLLLLLLLLLLLLAHHAAAAAK",
    "KAAAAAAAAAAAAAAAAAAAAAAAYK",
    "KaaaaaaaaaaaaaaaaaaaaaaaaK",
    "KKKKGGGGKKKKKKKKKKKGGGGKKK",
    "...KGggtGK.......KGggtGK..",
    "...KGtggGK.......KGtggGK..",
    "....KGGGK.........KGGGK...",
    ".....KKK...........KKK....",
};

static const char *const kInterceptor[] = {
    "..KK................",
    "..KAK...KKKKKKKK....",
    "..KAAKKKHHHHAAAAKK..",
    "KKAAAAAAAAAAAAAAAAKK",
    "KaAAAAAAAAAAAAAAAVVK",
    "KKaaaaaaaaaaaaaaaaKK",
    "..KaaKKKKKKKKKKKKK..",
    "..KaK....KGGGK......",
    "..KK.....KKKKK......",
};

static const char *const kDirigible[] = {
    "............KKKKKKKKKKKKKKKKK...........",
    "........KKKKHHHHHHHHAAAAAAAAAKKKK....KKK",
    ".....KKKHHHHAAAAAAAAAAAAAAAAAAAAAKKK.KAK",
    "...KKHHAAAAAAAAAAAAAAAAAAAAAAAAAAAaKKKAK",
    "..KHAAAAAAYAAAAAAAAYAAAAAAAAYAAAAAAaKKAK",
    ".KAAAAAAAAYAAAAAAAAYAAAAAAAAYAAAAAAAaKAK",
    ".KAAAAAAAAYAAAAAAAAYAAAAAAAAYAAAAAAAaKAK",
    ".KaAAAAAAAYAAAAAAAAYAAAAAAAAYAAAAAAaaKAK",
    "..KaaAAAAAAAAAAAAAAAAAAAAAAAAAAAAaaaKKAK",
    "...KKaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaKKKAK",
    ".....KKKaaaaaaaaaaaaaaaaaaaaaaaaaKKK.KKK",
    "........KKKKKKKKKKKKKKKKKKKKKKKKKK......",
    "...........KMMMMLLLLLLLLLLVVVVMK........",
    "..........KMmmmmmmmmmmmmmmmmmmmMK.......",
    "..........KMmKYKmKYKmKYKmKYKmmmMK.......",
    "...........KKKKKKKKKKKKKKKKKKKKK........",
};

static const char *const kTender[] = {
    "......KKYYK....KYYK.....KKK.....",
    ".......KKKKKKKKKKKKKKKKKK....KKK",
    "....KKKHHHHHHAAAAAAAAAAAAKK..KAK",
    "...KHHAAAAAAAAAAAAAAAAAAAAaKKKAK",
    "..KHAAAAAAAAAAAAAAAAAAAAAAAaKKAK",
    ".KAAAAAAAAAAAAAAAAAAAAAAAAAAaKAK",
    ".KaAAAAAAAAAAAAAAAAAAAAAAAAaaKAK",
    "..KaaAAAAAAAAAAAAAAAAAAAAaaaKKAK",
    "...KKaaaaaaaaaaaaaaaaaaaaaaKKKKK",
    ".....KKKKKKKKKKKKKKKKKKKKKK.....",
    "......KMMLLLLLLLLLLLLLVVMK......",
    "......KMmGmmmGmmmGmmmGmmMK......",
    ".......KKKKKKKKKKKKKKKKKK.......",
};

static const char *const kMedevac[] = {
    "........KKKKKKKKKKKKKK........",
    ".....KKKWWWWWWWWWWWWWWKKK..KKK",
    "...KKWWWWWWWWWWRWWWWWWWWWKK.KK",
    "..KWWWWWWWWWWWRRRWWWWWWWWWWKKK",
    ".KWWWWWWWWWWWRRRRRWWWWWWWWWWKK",
    ".KWWWWWWWWWWWWRRRWWWWWWWWWWLKK",
    "..KLLWWWWWWWWWWRWWWWWWWWWLLKKK",
    "...KKLLLLLLLLLLLLLLLLLLLLKK.KK",
    ".....KKKKKKKKKKKKKKKKKKKKK..KK",
    "....KMAAAAAAAAAAAAAAAAAAAAMK..",
    "....KMMVVMMVVMMVVMMVVMMMVVMK..",
    "....KMmmmmmmmmmmmmmmmmmmmmMK..",
    ".....KKKKKKKKKKKKKKKKKKKKKK...",
};

static const char *const kDrone[] = {
    "KK.....KK",
    "KgK...KgK",
    ".KKKKKKK.",
    "..KAAAK..",
    ".KKAVAKK.",
    "KgK.K.KgK",
    "KK.....KK",
};

static const char *const kMine[] = {
    "..KKKKK..",
    ".KGGYGGK.",
    "KGGYAYGGK",
    ".KGGYGGK.",
    "..KKKKK..",
};

// clang-format on

template<int H>
static Sprite make(const char *const (&rows)[H], float px) {
    int w = 0;
    while (rows[0][w]) ++w;
    return {w, H, rows, px};
}

const Sprite *unitSprite(int type) {
    static const Sprite worker = make(kWorker, 1.25f);
    static const Sprite marine = make(kMarine, 1.3f);
    static const Sprite sniper = make(kSniper, 1.3f);
    static const Sprite officer = make(kOfficer, 1.2f);
    static const Sprite tank = make(kTank, 1.35f);
    static const Sprite rover = make(kRover, 1.35f);
    static const Sprite skyScout = make(kSkyScout, 1.2f);
    static const Sprite lightGunship = make(kLightGunship, 1.3f);
    static const Sprite heavyGunship = make(kHeavyGunship, 1.4f);
    static const Sprite airTransport = make(kAirTransport, 1.35f);
    static const Sprite rocket = make(kRocket, 1.3f);
    static const Sprite medic = make(kMedic, 1.3f);
    static const Sprite flamer = make(kFlamer, 1.3f);
    static const Sprite infiltrator = make(kInfiltrator, 1.3f);
    static const Sprite howitzer = make(kHowitzer, 1.35f);
    static const Sprite flak = make(kFlak, 1.35f);
    static const Sprite repairRig = make(kRepairRig, 1.35f);
    static const Sprite minelayer = make(kMinelayer, 1.35f);
    static const Sprite interceptor = make(kInterceptor, 1.25f);
    static const Sprite dirigible = make(kDirigible, 1.6f);
    static const Sprite tender = make(kTender, 1.45f);
    static const Sprite medevac = make(kMedevac, 1.35f);
    static const Sprite drone = make(kDrone, 1.1f);
    static const Sprite mine = make(kMine, 1.2f);
    switch (type) {
        case T_WORKER: return &worker;
        case T_GRUNT: return &marine;
        case T_SNIPER: return &sniper;
        case T_OFFICER: return &officer;
        case T_TANK: return &tank;
        case T_ROVER: return &rover;
        case T_AIR_SCOUT: return &skyScout;
        case T_AIR_LIGHT: return &lightGunship;
        case T_AIR_HEAVY: return &heavyGunship;
        case T_AIR_TRANSPORT: return &airTransport;
        case T_ROCKET: return &rocket;
        case T_MEDIC: return &medic;
        case T_FLAMER: return &flamer;
        case T_INFILTRATOR: return &infiltrator;
        case T_HOWITZER: return &howitzer;
        case T_FLAK: return &flak;
        case T_REPAIR_RIG: return &repairRig;
        case T_MINELAYER: return &minelayer;
        case T_INTERCEPTOR: return &interceptor;
        case T_DIRIGIBLE: return &dirigible;
        case T_TENDER: return &tender;
        case T_MEDEVAC: return &medevac;
        case T_DRONE: return &drone;
        case T_MINE: return &mine;
        default: return nullptr;
    }
}
