#include "Game.h"
#include "Sprites.h"

#include <GLES3/gl3.h>
#include <cstdio>

// One color per slot: blue, red, green, gold, purple, orange, teal, pink.
static Color teamColor(int owner) {
    static const Color kSlot[MAX_PLAYERS] = {rgba(.25f, .62f, 1.f), rgba(1.f, .32f, .24f), rgba(.3f, .85f, .35f),
                                             rgba(1.f, .8f, .2f),   rgba(.68f, .42f, 1.f), rgba(1.f, .55f, .12f),
                                             rgba(.2f, .9f, .85f),  rgba(1.f, .45f, .75f)};
    if (owner >= 0 && owner < MAX_PLAYERS) return kSlot[owner];
    return rgba(.4f, .85f, 1.f);
}

static const Color kWhite = {255, 255, 255, 255};
static const Color kBlack = {0, 0, 0, 255};

static std::string clockText(float seconds) {
    char buf[16];
    int s = (int) seconds;
    snprintf(buf, sizeof(buf), "%d:%02d", s / 60, s % 60);
    return buf;
}

// ---------------------------------------------------------------------------------------------
// Shapes
// ---------------------------------------------------------------------------------------------

static Color spriteColor(char ch, Color tc) {
    switch (ch) {
        case 'K': return {18, 20, 28, 255};
        case 'A': return tc;
        case 'a': return shade(tc, 0.6f);
        case 'H': return mix(tc, kWhite, 0.5f);
        case 'V': return {120, 240, 255, 255};
        case 'v': return {40, 150, 190, 255};
        case 'G': return {52, 54, 62, 255};
        case 'g': return {110, 114, 126, 255};
        case 'M': return {107, 112, 122, 255};
        case 'm': return {70, 74, 82, 255};
        case 'L': return {160, 165, 175, 255};
        case 'T': return {34, 35, 40, 255};
        case 't': return {84, 86, 94, 255};
        case 'O': return {214, 150, 58, 255};
        case 'o': return {150, 100, 40, 255};
        case 'S': return {226, 178, 138, 255};
        case 's': return {170, 120, 90, 255};
        case 'Y': return {255, 200, 60, 255};
        case 'W': return {235, 238, 245, 255};
        case 'R': return {214, 40, 40, 255};
        case 'F': return {255, 140, 40, 255};
        default: return {255, 0, 255, 255};
    }
}

// Opacity for the next sprites drawn (your own hidden infiltrators are drawn see-through).
static float gSpriteAlpha = 1.f;

// Draws a sprite centered on p. Runs of same-colored pixels in a row become one rect.
static void drawSprite(Draw2D &d, const Sprite &sp, Vec2 p, float px, bool flip, Color tc, float flash) {
    float x0 = p.x - sp.w * px * 0.5f, y0 = p.y - sp.h * px * 0.5f;
    for (int y = 0; y < sp.h; ++y) {
        const char *row = sp.rows[y];
        int x = 0;
        while (x < sp.w) {
            char ch = row[x];
            int x2 = x + 1;
            while (x2 < sp.w && row[x2] == ch) ++x2;
            if (ch != '.') {
                Color c = spriteColor(ch, tc);
                if (flash > 0) c = mix(c, kWhite, 0.55f);
                if (gSpriteAlpha < 1) c = fade(c, gSpriteAlpha);
                float left = flip ? sp.w - x2 : x;
                d.rect(x0 + left * px, y0 + y * px, (x2 - x) * px, px, c);
            }
            x = x2;
        }
    }
}

void Game::drawUnitShape(Draw2D &d, EType t, int owner, Vec2 p, float s, float facing, bool cargo,
                         float flash, int riders) const {
    const Sprite *sp = unitSprite(t);
    if (!sp) return;
    Color tc = teamColor(owner);
    float px = sp->px * s;
    bool flip = std::cos(facing) < -0.05f;
    float r = kTypes[t].radius * s;
    if (isAir(t) && s == 1.f) {
        // In the world, airships float above their shadow and bob gently.
        d.circle(p + Vec2(6, 16), r * 0.85f, rgba(0, 0, 0, .22f), 16);
        p.y -= 8 + 2 * std::sin(realTime_ * 2.f + p.x * 0.05f);
    } else {
        d.circle(p + Vec2(0, sp->h * px * 0.42f), r * 0.9f, rgba(0, 0, 0, .28f), 14);
    }
    drawSprite(d, *sp, p, px, flip, tc, flash);

    // Extra pixels drawn on top of the sprite, mirrored the same way it is.
    Vec2 origin = p - Vec2(sp->w, sp->h) * (px * 0.5f);
    auto pixels = [&](int x, int y, int w, int h, Color c) {
        float left = flip ? sp->w - (x + w) : x;
        d.rect(origin.x + left * px, origin.y + y * px, w * px, h * px, c);
    };
    if (t == T_WORKER && cargo) {
        pixels(1, 8, 3, 3, spriteColor('K', tc));
        pixels(2, 9, 1, 1, spriteColor('V', tc));
    }
    if (t == T_AIR_TRANSPORT) {
        // Lit windows for each seat taken.
        for (int i = 0; i < riders && i < kTransportSlots; ++i) pixels(7 + i * 4, 10, 2, 1, spriteColor('Y', tc));
    }
    if (t == T_ROVER) {
        // Helmets of the soldiers riding in the open bed.
        for (int i = 0; i < riders && i < kTransportSlots; ++i) {
            int x = 1 + i * 4;
            pixels(x - 1, 2, 4, 3, spriteColor('K', tc));
            pixels(x, 3, 2, 2, spriteColor('A', tc));
            pixels(x + 1, 3, 1, 1, spriteColor('V', tc));
        }
    }
}

void Game::drawBuildingShape(Draw2D &d, EType t, int owner, const Rectf &r, float facing,
                             float flash) const {
    Color tc = teamColor(owner);
    Color metal = rgba(.42f, .44f, .48f), dark = rgba(.2f, .21f, .24f), edge = rgba(.13f, .14f, .16f);
    if (flash > 0) {
        metal = mix(metal, kWhite, 0.5f);
        tc = mix(tc, kWhite, 0.5f);
    }
    float u = std::min(r.w, r.h);
    Vec2 c = r.center();
    if (t == T_ORE) {
        // A cluster of rusty rock chunks flecked with metal.
        Color rock = rgba(.55f, .36f, .24f), lit = rgba(.74f, .5f, .32f), dark = rgba(.3f, .19f, .13f);
        Color fleck = rgba(1, .74f, .32f);
        const Vec2 offs[3] = {{-0.27f, 0.08f}, {0.03f, -0.06f}, {0.3f, 0.12f}};
        const float rs[3] = {0.36f, 0.46f, 0.32f};
        d.rect(r.x + u * 0.1f, r.y + r.h * 0.55f, r.w - u * 0.2f, r.h * 0.35f, rgba(0, 0, 0, .25f));
        for (int i = 0; i < 3; ++i) {
            Vec2 k = c + Vec2(offs[i].x * r.w, offs[i].y * r.h);
            float rad = r.h * rs[i];
            d.polygon(k + Vec2(0, rad * 0.15f), rad, 6, 0.3f + i, dark);
            d.polygon(k, rad, 6, 0.3f + i, rock);
            d.polygon(k + Vec2(-rad * 0.2f, -rad * 0.25f), rad * 0.5f, 5, (float) i, lit);
            d.rect(k.x + rad * 0.15f, k.y + rad * 0.05f, rad * 0.24f, rad * 0.24f, fleck);
            d.rect(k.x - rad * 0.45f, k.y + rad * 0.3f, rad * 0.16f, rad * 0.16f, fleck);
        }
        return;
    }
    if (t == T_OIL) {
        // A tar-black seep with an oily sheen and a slow bubble.
        Color stain = rgba(.17f, .14f, .12f), tar = rgba(.05f, .045f, .05f);
        d.circle(c + Vec2(u * 0.08f, u * 0.06f), u * 0.48f, stain, 20);
        d.circle(c + Vec2(-u * 0.26f, u * 0.24f), u * 0.2f, stain, 12);
        d.circle(c, u * 0.38f, tar, 20);
        d.circle(c + Vec2(u * 0.2f, -u * 0.18f), u * 0.2f, tar, 14);
        d.circle(c + Vec2(-u * 0.12f, -u * 0.1f), u * 0.12f, rgba(.42f, .3f, .6f, .55f), 12);
        d.circle(c + Vec2(-u * 0.05f, -u * 0.14f), u * 0.07f, rgba(.25f, .55f, .6f, .45f), 10);
        float ph = std::fmod(realTime_ * 0.7f + c.x * 0.01f, 1.f);
        d.ring(c + Vec2(u * 0.1f, u * 0.08f), u * (0.03f + 0.1f * ph), u * 0.02f, rgba(.35f, .32f, .36f, 1 - ph), 12);
        return;
    }
    if (t == T_BUNKER) {
        // Low concrete pillbox with firing slits.
        Color concrete = flash > 0 ? mix(rgba(.52f, .5f, .44f), kWhite, 0.5f) : rgba(.52f, .5f, .44f);
        d.polygon(c + Vec2(u * 0.05f, u * 0.07f), u * 0.5f, 8, kPi / 8, rgba(0, 0, 0, .35f));
        d.polygon(c, u * 0.5f, 8, kPi / 8, shade(concrete, 0.75f));
        d.polygon(c, u * 0.42f, 8, kPi / 8, concrete);
        d.rect(c.x - u * 0.3f, c.y - u * 0.2f, u * 0.6f, u * 0.08f, rgba(.08f, .08f, .09f));
        d.rect(c.x - u * 0.3f, c.y + u * 0.12f, u * 0.6f, u * 0.08f, rgba(.08f, .08f, .09f));
        d.rect(c.x - u * 0.12f, c.y - u * 0.06f, u * 0.24f, u * 0.12f, tc);
        return;
    }
    if (t == T_WALL || t == T_GATE) {
        // Concrete blocks; gates get a team-colored barrier bar across the middle.
        Color concrete = flash > 0 ? mix(rgba(.5f, .49f, .45f), kWhite, 0.5f) : rgba(.5f, .49f, .45f);
        d.rect(r.x + u * 0.08f, r.y + u * 0.1f, r.w, r.h, rgba(0, 0, 0, .35f));
        d.rect(r, shade(concrete, 0.7f));
        d.rect(r.x + u * 0.08f, r.y + u * 0.08f, r.w - u * 0.16f, r.h - u * 0.22f, concrete);
        if (t == T_GATE) {
            d.rect(r.x, c.y - u * 0.1f, r.w, u * 0.2f, tc);
            for (int k = 0; k < 3; ++k) d.rect(r.x + r.w * (0.12f + 0.3f * k), c.y - u * 0.1f, r.w * 0.12f, u * 0.2f, rgba(.95f, .95f, .9f));
        } else {
            d.rect(r.x + u * 0.08f, c.y - u * 0.03f, r.w - u * 0.16f, u * 0.06f, shade(concrete, 0.8f));
            d.rect(c.x - u * 0.12f, r.y + u * 0.15f, u * 0.24f, u * 0.08f, tc);
        }
        return;
    }
    if (t == T_FLAK_CANNON) {
        // A turret with twin barrels angled up at the sky.
        d.polygon(c + Vec2(u * 0.05f, u * 0.07f), u * 0.46f, 8, kPi / 8, rgba(0, 0, 0, .35f));
        d.polygon(c, u * 0.46f, 8, kPi / 8, metal);
        d.polygon(c, u * 0.34f, 8, kPi / 8, dark);
        Vec2 f = fromAngle(facing), side{-f.y, f.x};
        for (int k = -1; k <= 1; k += 2) {
            Vec2 b = c + side * (u * 0.1f * k);
            d.line(b, b + f * (u * 0.46f) + Vec2(0, -u * 0.12f), u * 0.07f, rgba(.25f, .25f, .28f));
        }
        d.circle(c, u * 0.2f, tc, 16);
        d.circle(c + Vec2(0, -u * 0.04f), u * 0.08f, rgba(1, .85f, .3f), 10);
        return;
    }
    if (t == T_TURRET) {
        d.polygon(c + Vec2(u * 0.05f, u * 0.07f), u * 0.46f, 8, kPi / 8, rgba(0, 0, 0, .35f));
        d.polygon(c, u * 0.46f, 8, kPi / 8, metal);
        d.polygon(c, u * 0.34f, 8, kPi / 8, dark);
        Vec2 f = fromAngle(facing);
        d.line(c, c + f * (u * 0.5f), u * 0.11f, rgba(.25f, .25f, .28f));
        d.circle(c, u * 0.22f, tc, 16);
        d.circle(c, u * 0.1f, shade(tc, 0.6f), 10);
        return;
    }
    d.rect(r.x + u * 0.06f, r.y + u * 0.08f, r.w, r.h, rgba(0, 0, 0, .35f));
    d.rect(r, metal);
    switch (t) {
        case T_HQ: {
            float in = u * 0.1f;
            d.rect(r.x + in, r.y + in, r.w - 2 * in, r.h - 2 * in, dark);
            d.circle(c, u * 0.33f, metal, 24);
            d.circle(c, u * 0.27f, shade(tc, 0.55f), 24);
            d.circle(c, u * 0.19f, tc, 20);
            d.ring(c, u * 0.33f, u * 0.025f, edge, 24);
            float k = u * 0.17f;
            const Vec2 corners[4] = {{r.x + k, r.y + k}, {r.x + r.w - k, r.y + k},
                                     {r.x + k, r.y + r.h - k}, {r.x + r.w - k, r.y + r.h - k}};
            for (auto p: corners) d.circle(p, u * 0.045f, tc, 8);
            break;
        }
        case T_STORAGE: {
            float in = u * 0.16f;
            d.rect(r.x + in, r.y + in, r.w - 2 * in, r.h - 2 * in, dark);
            d.line({r.x + in, r.y + r.h - in}, {r.x + r.w - in, r.y + in}, u * 0.12f, tc);
            d.rect(r.x + in, r.y + r.h * 0.46f, r.w - 2 * in, u * 0.08f, metal);
            break;
        }
        case T_BARRACKS: {
            d.rect(r.x, r.y, r.w, r.h * 0.36f, shade(tc, 0.75f));
            d.rect(r.x, r.y + r.h * 0.36f, r.w, u * 0.04f, edge);
            d.rect(c.x - u * 0.16f, r.y + r.h * 0.62f, u * 0.32f, r.h * 0.38f, dark);
            d.rect(r.x + u * 0.1f, r.y + r.h * 0.5f, u * 0.14f, u * 0.1f, rgba(.9f, .85f, .5f));
            d.rect(r.x + r.w - u * 0.24f, r.y + r.h * 0.5f, u * 0.14f, u * 0.1f, rgba(.9f, .85f, .5f));
            break;
        }
        case T_FACTORY: {
            d.rect(r.x + r.w * 0.66f, r.y, r.w * 0.34f, r.h, shade(tc, 0.75f));
            float doorY = r.y + r.h * 0.5f;
            d.rect(r.x + u * 0.08f, doorY, r.w * 0.5f, r.h * 0.5f - u * 0.04f, dark);
            for (int i = 1; i < 4; ++i) {
                d.rect(r.x + u * 0.08f, doorY + i * r.h * 0.11f, r.w * 0.5f, u * 0.025f, edge);
            }
            d.circle({r.x + u * 0.2f, r.y + u * 0.2f}, u * 0.11f, edge, 12);
            d.circle({r.x + u * 0.2f, r.y + u * 0.2f}, u * 0.07f, rgba(.35f, .33f, .3f), 10);
            d.circle({r.x + u * 0.46f, r.y + u * 0.2f}, u * 0.11f, edge, 12);
            d.circle({r.x + u * 0.46f, r.y + u * 0.2f}, u * 0.07f, rgba(.35f, .33f, .3f), 10);
            break;
        }
        case T_AIRFIELD: {
            // Tarmac with a marked landing pad, edge lights and a mooring mast.
            float in = u * 0.07f;
            d.rect(r.x + in, r.y + in, r.w - 2 * in, r.h - 2 * in, rgba(.16f, .17f, .19f));
            d.circle(c, u * 0.3f, shade(tc, 0.5f), 24);
            d.ring(c, u * 0.3f, u * 0.03f, rgba(1, .85f, .3f), 24);
            Color mark = rgba(.92f, .93f, .96f);
            d.rect(c.x - u * 0.13f, c.y - u * 0.15f, u * 0.06f, u * 0.3f, mark);
            d.rect(c.x + u * 0.07f, c.y - u * 0.15f, u * 0.06f, u * 0.3f, mark);
            d.rect(c.x - u * 0.13f, c.y - u * 0.03f, u * 0.26f, u * 0.06f, mark);
            bool blink = std::fmod(realTime_ + c.x * 0.01f, 1.f) < 0.5f;
            for (int i = 0; i < 4; ++i) {
                float f = 0.2f + i * 0.2f;
                Color lc = blink ? rgba(.4f, 1, .5f) : rgba(.15f, .4f, .2f);
                d.rect(r.x + r.w * f - u * 0.02f, r.y + in * 0.5f, u * 0.04f, u * 0.04f, lc);
                d.rect(r.x + r.w * f - u * 0.02f, r.y + r.h - in * 1.5f, u * 0.04f, u * 0.04f, lc);
            }
            Vec2 mast{r.x + r.w * 0.85f, r.y + r.h * 0.17f};
            d.circle(mast, u * 0.08f, edge, 10);
            d.circle(mast, u * 0.05f, tc, 10);
            break;
        }
        case T_ARMORY: {
            // Weapon racks under a team-colored roof, with a shield emblem.
            d.rect(r.x, r.y, r.w, r.h * 0.3f, shade(tc, 0.75f));
            for (int k = 0; k < 5; ++k) {
                float x = r.x + r.w * (0.1f + 0.1f * k);
                d.rect(x, r.y + r.h * 0.42f, u * 0.05f, r.h * 0.45f, dark);
            }
            Vec2 s{r.x + r.w * 0.78f, r.y + r.h * 0.62f};
            d.polygon(s, u * 0.22f, 6, kPi / 6, edge);
            d.polygon(s, u * 0.16f, 6, kPi / 6, tc);
            break;
        }
        case T_MACHINE_SHOP: {
            // A big gear beside a roll-up door.
            d.rect(r.x + u * 0.08f, r.y + r.h * 0.35f, r.w * 0.45f, r.h * 0.65f - u * 0.06f, dark);
            for (int k = 1; k < 4; ++k) d.rect(r.x + u * 0.08f, r.y + r.h * (0.35f + 0.15f * k), r.w * 0.45f, u * 0.025f, edge);
            Vec2 gc{r.x + r.w * 0.76f, c.y};
            float spin = realTime_ * 0.6f;
            for (int k = 0; k < 8; ++k) {
                Vec2 dir = fromAngle(spin + k * kPi / 4);
                d.orientedRect(gc + dir * (u * 0.26f), dir, u * 0.06f, u * 0.05f, rgba(.6f, .62f, .66f));
            }
            d.circle(gc, u * 0.24f, rgba(.6f, .62f, .66f), 16);
            d.circle(gc, u * 0.1f, tc, 12);
            break;
        }
        case T_SKY_DOCK: {
            // An open gantry with a team-colored wing emblem.
            d.rect(r.x + u * 0.06f, r.y + u * 0.06f, r.w - u * 0.12f, r.h - u * 0.12f, rgba(.16f, .17f, .19f));
            for (int k = 0; k < 4; ++k) {
                float x = r.x + r.w * (0.15f + 0.23f * k);
                d.rect(x, r.y + u * 0.06f, u * 0.05f, r.h - u * 0.12f, dark);
            }
            d.tri({c.x - r.w * 0.3f, c.y + u * 0.1f}, {c.x, c.y - u * 0.18f}, {c.x, c.y + u * 0.05f}, tc);
            d.tri({c.x + r.w * 0.3f, c.y + u * 0.1f}, {c.x, c.y - u * 0.18f}, {c.x, c.y + u * 0.05f}, tc);
            d.circle({c.x, c.y - u * 0.04f}, u * 0.07f, rgba(1, .85f, .3f), 10);
            break;
        }
        case T_RADAR: {
            // A dish on a mast, sweeping round.
            d.rect(r.x + u * 0.08f, r.y + u * 0.08f, r.w - u * 0.16f, r.h - u * 0.16f, dark);
            d.circle(c, u * 0.34f, edge, 20);
            d.circle(c, u * 0.3f, rgba(.1f, .25f, .15f), 20);
            Vec2 sweep = fromAngle(realTime_ * 2.f + c.x);
            d.line(c, c + sweep * (u * 0.3f), u * 0.04f, rgba(.4f, 1, .5f));
            d.ring(c, u * 0.18f, u * 0.015f, rgba(.3f, .8f, .4f, .6f), 16);
            d.circle(c, u * 0.07f, tc, 10);
            break;
        }
        case T_HOSPITAL: {
            // White tent with a red cross.
            d.rect(r.x + u * 0.06f, r.y + u * 0.06f, r.w - u * 0.12f, r.h - u * 0.12f, rgba(.9f, .9f, .88f));
            d.rect(r.x + u * 0.06f, r.y + u * 0.06f, r.w - u * 0.12f, u * 0.12f, tc);
            d.rect(c.x - u * 0.24f, c.y - u * 0.07f, u * 0.48f, u * 0.16f, rgba(.85f, .15f, .15f));
            d.rect(c.x - u * 0.08f, c.y - u * 0.23f, u * 0.16f, u * 0.48f, rgba(.85f, .15f, .15f));
            break;
        }
        case T_REPAIR_BAY: {
            // An open bay with a gantry crane and hazard stripes.
            d.rect(r.x + u * 0.06f, r.y + u * 0.06f, r.w - u * 0.12f, r.h - u * 0.12f, rgba(.16f, .17f, .19f));
            for (int k = 0; k < 6; ++k) {
                d.rect(r.x + u * 0.06f + k * (r.w - u * 0.12f) / 6, r.y + r.h - u * 0.2f, (r.w - u * 0.12f) / 12, u * 0.14f,
                       rgba(1, .8f, .2f));
            }
            d.rect(r.x + u * 0.1f, r.y + u * 0.18f, r.w - u * 0.2f, u * 0.08f, dark);
            float slide = 0.5f + 0.35f * std::sin(realTime_ * 0.8f + c.x);
            d.rect(r.x + r.w * slide - u * 0.08f, r.y + u * 0.14f, u * 0.16f, u * 0.3f, tc);
            d.line({r.x + r.w * slide, r.y + u * 0.44f}, {r.x + r.w * slide, c.y + u * 0.15f}, u * 0.03f, edge);
            break;
        }
        case T_SHIELD_GEN: {
            // A glowing emitter that pulses.
            float pulse = 0.7f + 0.3f * std::sin(realTime_ * 3 + c.x);
            d.rect(r.x + u * 0.1f, r.y + u * 0.1f, r.w - u * 0.2f, r.h - u * 0.2f, dark);
            d.circle(c, u * 0.3f, edge, 20);
            d.circle(c, u * 0.25f, fade(rgba(.4f, .8f, 1), .5f + .3f * pulse), 20);
            d.circle(c, u * 0.12f, mix(tc, kWhite, 0.4f * pulse), 14);
            break;
        }
        case T_UPLINK: {
            // A big satellite dish pointing at the sky.
            d.rect(r.x + u * 0.06f, r.y + u * 0.06f, r.w - u * 0.12f, r.h - u * 0.12f, dark);
            d.circle(c + Vec2(u * 0.03f, u * 0.05f), u * 0.4f, rgba(0, 0, 0, .3f), 24);
            d.circle(c, u * 0.4f, rgba(.75f, .77f, .8f), 24);
            d.circle(c, u * 0.33f, rgba(.55f, .57f, .62f), 24);
            d.ring(c, u * 0.22f, u * 0.02f, edge, 20);
            d.line(c, c + Vec2(u * 0.18f, -u * 0.18f), u * 0.04f, edge);
            d.circle(c + Vec2(u * 0.18f, -u * 0.18f), u * 0.06f, tc, 10);
            break;
        }
        case T_SMELTER: {
            // Furnace with a glowing mouth on the left, smokestack on the right.
            float glow = 0.75f + 0.25f * std::sin(realTime_ * 4 + c.x);
            d.rect(r.x + u * 0.12f, r.y + u * 0.12f, r.w * 0.5f, r.h - u * 0.24f, dark);
            d.rect(r.x + u * 0.22f, r.y + r.h * 0.45f, r.w * 0.5f - u * 0.2f, r.h * 0.35f,
                   rgba(1, .1f + .45f * glow, .1f));
            d.rect(r.x + r.w * 0.62f, r.y + u * 0.12f, r.w * 0.3f, u * 0.14f, tc);
            Vec2 stack{r.x + r.w * 0.78f, c.y + u * 0.08f};
            d.circle(stack, u * 0.24f, edge, 12);
            d.circle(stack, u * 0.16f, rgba(.15f, .15f, .17f), 12);
            break;
        }
        case T_REFINERY: {
            // Two storage tanks and a pumpjack nodding over the well.
            const Vec2 tanks[2] = {{r.x + r.w * 0.28f, r.y + r.h * 0.3f}, {r.x + r.w * 0.72f, r.y + r.h * 0.3f}};
            for (Vec2 tk: tanks) {
                d.circle(tk, u * 0.19f, edge, 16);
                d.circle(tk, u * 0.16f, rgba(.55f, .57f, .6f), 16);
                d.circle(tk, u * 0.08f, tc, 12);
            }
            Vec2 piv{c.x, r.y + r.h * 0.7f};
            d.rect(piv.x - u * 0.04f, piv.y, u * 0.08f, r.h * 0.22f, dark);
            Vec2 dir = fromAngle(std::sin(realTime_ * 2.2f + c.x) * 0.35f);
            d.line(piv - dir * (u * 0.32f), piv + dir * (u * 0.32f), u * 0.07f, rgba(.95f, .75f, .2f));
            Vec2 head = piv + dir * (u * 0.32f);
            d.rect(head.x - u * 0.06f, head.y - u * 0.02f, u * 0.12f, u * 0.12f, dark);
            d.circle(piv, u * 0.05f, edge, 8);
            break;
        }
        default:
            break;
    }
    d.rectOutline(r, std::max(1.f, u * 0.03f), edge);
}

void Game::drawIcon(Draw2D &d, EType t, int owner, Vec2 c, float size) const {
    const TypeDef &td = kTypes[t];
    if (!td.building) {
        const Sprite *sp = unitSprite(t);
        if (!sp) return;
        float s = size / (std::max(sp->w, sp->h) * sp->px);
        drawUnitShape(d, t, owner, c, s, 0, false, 0);
        return;
    }
    float w = size, h = size;
    if (td.tilesW > td.tilesH) h = size * td.tilesH / td.tilesW;
    drawBuildingShape(d, t, owner, {c.x - w * 0.5f, c.y - h * 0.5f, w, h}, -kPi / 4, 0);
}

void Game::drawHealthBar(Draw2D &d, Vec2 center, float width, float frac, float thick) const {
    frac = clampf(frac, 0, 1);
    Color col = frac > 0.6f ? rgba(.3f, .9f, .35f) : (frac > 0.3f ? rgba(1, .8f, .2f) : rgba(1, .25f, .2f));
    float x = center.x - width * 0.5f;
    d.rect(x - 1, center.y - 1, width + 2, thick + 2, rgba(0, 0, 0, .8f));
    d.rect(x, center.y, width * frac, thick, col);
}

// ---------------------------------------------------------------------------------------------
// World
// ---------------------------------------------------------------------------------------------

void Game::renderWorld(Draw2D &d) {
    float vw = screenW_ / scale_, vh = screenH_ / scale_;
    int x0 = std::max(0, (int) std::floor(cam_.x / TILE));
    int y0 = std::max(0, (int) std::floor(cam_.y / TILE));
    int x1 = std::min(mapW_ - 1, (int) std::floor((cam_.x + vw) / TILE));
    int y1 = std::min(mapH_ - 1, (int) std::floor((cam_.y + vh) / TILE));

    // Terrain
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            int i = idx(x, y);
            float sh = (shade_[i] / 255.f - 0.5f) * 0.05f;
            float px = x * TILE, py = y * TILE;
            if (terrain_[i] == 0) {
                d.rect(px, py, TILE, TILE, rgba(.30f + sh, .26f + sh, .20f + sh));
                if (shade_[i] > 232) {
                    Vec2 c{px + 6 + (shade_[i] & 7) * 2.5f, py + 8 + ((shade_[i] >> 2) & 7) * 2.f};
                    d.circle(c, 3.5f, rgba(.23f, .2f, .16f), 8);
                    d.circle(c + Vec2(-1, -1), 2.f, rgba(.36f, .32f, .26f), 6);
                } else if (shade_[i] < 10) {
                    d.line({px + 4, py + 10}, {px + 26, py + 20}, 1.5f, rgba(.22f, .19f, .15f));
                }
            } else {
                d.rect(px, py, TILE, TILE, rgba(.15f + sh, .135f + sh, .125f + sh));
                d.circle({px + TILE * 0.5f, py + TILE * 0.45f}, TILE * 0.46f, rgba(.21f + sh, .19f + sh, .17f + sh), 10);
                d.circle({px + TILE * 0.42f, py + TILE * 0.36f}, TILE * 0.22f, rgba(.26f + sh, .235f + sh, .21f + sh), 8);
                if (y + 1 < mapH_ && terrain_[idx(x, y + 1)] == 0) {
                    d.rect(px, py + TILE, TILE, 5, rgba(0, 0, 0, .3f));
                }
            }
        }
    }

    if (mode_ == MODE_PLACE) {
        Color gl = rgba(1, 1, 1, .06f);
        for (int x = x0; x <= x1 + 1; ++x) d.rect(x * TILE, y0 * TILE, 1, (y1 - y0 + 1) * TILE, gl);
        for (int y = y0; y <= y1 + 1; ++y) d.rect(x0 * TILE, y * TILE, (x1 - x0 + 1) * TILE, 1, gl);
    }

    auto inView = [&](Vec2 p, float pad) {
        return p.x > cam_.x - pad && p.y > cam_.y - pad && p.x < cam_.x + vw + pad && p.y < cam_.y + vh + pad;
    };
    std::vector<bool> selected(ents_.size(), false);
    for (int id: sel_) selected[id] = true;

    // Deposits and buildings
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (!e.alive || !isBuilding(e) || !inView(e.pos, 4 * TILE)) continue;
        if (isDeposit(e.type) && (e.cover >= 0 || vis_[idx(e.tx, e.ty)] == 0)) continue;
        if (hostile(e.owner, PLAYER) && !e.seen) continue;
        const TypeDef &td = kTypes[e.type];
        Rectf r{e.tx * TILE + 2, e.ty * TILE + 2, td.tilesW * TILE - 4, td.tilesH * TILE - 4};
        if (selected[id]) {
            Color sc = relationColor(e.owner);
            d.rectOutline(r.x - 5, r.y - 5, r.w + 10, r.h + 10, 2.5f, sc);
        }
        if (e.type == T_ORE) {
            float frac = 0.55f + 0.45f * std::min(1.f, e.amount / 1500.f);
            Rectf rr{r.x + r.w * (1 - frac) * 0.5f, r.y + r.h * (1 - frac), r.w * frac, r.h * frac};
            drawBuildingShape(d, T_ORE, NEUTRAL, rr, 0, 0);
        } else if (e.type == T_OIL) {
            drawBuildingShape(d, T_OIL, NEUTRAL, r, 0, 0);
        } else if (!e.complete) {
            Color tc = teamColor(e.owner);
            d.rect(r, rgba(.12f, .13f, .15f, .85f));
            float fh = r.h * e.progress;
            d.rect(r.x, r.y + r.h - fh, r.w, fh, rgba(.38f, .4f, .44f));
            for (float x = r.x + 12; x < r.x + r.w; x += 16) d.rect(x, r.y, 2, r.h, rgba(.6f, .55f, .3f, .5f));
            d.rectOutline(r, 2, tc);
        } else {
            drawBuildingShape(d, e.type, e.owner, r, e.facing, e.flash);
            if (e.type == T_BUNKER && (e.owner == PLAYER || !e.passengers.empty())) {
                float pw = 6, gap = 2, w = kTransportSlots * pw + (kTransportSlots - 1) * gap;
                float x = e.pos.x - w * 0.5f, y = r.y + r.h - 4;
                for (int i = 0; i < kTransportSlots; ++i) {
                    float px = x + i * (pw + gap);
                    d.rect(px - 1, y - 1, pw + 2, pw + 2, rgba(0, 0, 0, .7f));
                    if (i < (int) e.passengers.size()) d.rect(px, y, pw, pw, teamColor(e.owner));
                }
            }
            if (e.type == T_BUNKER) {
                // Fortification chevrons in the corner.
                for (int i = 0; i < e.level; ++i) {
                    Vec2 p{r.x + 8 + i * 9.f, r.y + 6};
                    d.tri(p, p + Vec2(4, 5), p + Vec2(-4, 5), rgba(1, .85f, .3f));
                }
            }
        }
    }

    // Rally points
    for (int id: sel_) {
        const Entity *e = ent(id);
        if (!e || e->owner != PLAYER || !e->hasRally) continue;
        d.line(e->pos, e->rally, 1.5f, rgba(.3f, 1, .4f, .5f));
        d.line(e->rally, e->rally + Vec2(0, -18), 2, rgba(.8f, .8f, .8f));
        d.tri(e->rally + Vec2(0, -18), e->rally + Vec2(12, -13), e->rally + Vec2(0, -8), rgba(.3f, 1, .4f));
    }

    // Officer auras, under the units
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (!e.alive || e.type != T_OFFICER || !inView(e.pos, kAuraRadius)) continue;
        if (e.owner != PLAYER && !visibleToPlayer(e)) continue;
        Color tc = teamColor(e.owner);
        d.circle(e.pos, kAuraRadius, fade(tc, selected[id] ? .1f : .05f), 40);
        d.ring(e.pos, kAuraRadius, 1.5f, fade(tc, selected[id] ? .5f : .22f), 40);
    }

    // Shield domes, and the orbital uplink's charge
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (!e.alive || !e.complete || (e.type != T_SHIELD_GEN && e.type != T_UPLINK)) continue;
        if (e.owner != PLAYER && !visibleToPlayer(e)) continue;
        if (e.type == T_SHIELD_GEN && inView(e.pos, kShieldRadius)) {
            float pulse = 0.5f + 0.5f * std::sin(realTime_ * 1.5f + e.pos.x);
            d.circle(e.pos, kShieldRadius, rgba(.4f, .8f, 1, .05f + .03f * pulse), 48);
            d.ring(e.pos, kShieldRadius, 2, rgba(.5f, .85f, 1, .25f + .15f * pulse), 48);
        }
        if (e.type == T_UPLINK && e.owner == PLAYER && inView(e.pos, 80)) {
            float k = e.charge / kUplinkCharge, w = 3 * TILE;
            Vec2 b{e.pos.x - w * 0.5f, e.pos.y + 1.5f * TILE + 6};
            d.rect(b.x - 1, b.y - 1, w + 2, 7, rgba(0, 0, 0, .8f));
            d.rect(b.x, b.y, w * k, 5, k >= 1 ? rgba(1, .35f, .25f) : rgba(.4f, .8f, 1));
        }
    }

    // Units: ground first, then airships over everything
    for (int pass = 0; pass < 2; ++pass)
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (isAir(e.type) != (pass == 1)) continue;
        if (!e.alive || isBuilding(e) || inside(e) || !inView(e.pos, 40)) continue;
        if (e.owner != PLAYER && !visibleToPlayer(e)) continue;
        if (selected[id]) {
            Color sc = relationColor(e.owner);
            d.ring(e.pos, unitRadius(e) + 4, 2, sc, 20);
        }
        if (cloaked(e)) gSpriteAlpha = 0.4f;
        if (e.type == T_HOWITZER && e.deployT >= kDeployTime) {
            // Stabilizer legs dug into the ground.
            for (int k = -1; k <= 1; k += 2) {
                d.line(e.pos + Vec2(k * 10.f, 4), e.pos + Vec2(k * 20.f, 14), 3, rgba(.15f, .15f, .17f));
            }
        }
        drawUnitShape(d, e.type, e.owner, e.pos, 1.f, e.facing, e.cargo > 0, e.flash,
                      (int) e.passengers.size());
        gSpriteAlpha = 1.f;
        if ((e.type == T_TANK || e.type == T_AIR_TRANSPORT || e.type == T_MEDEVAC) && !e.passengers.empty()) {
            // Seat pips: how many soldiers are inside, in rows of up to six.
            const int seats = seatsOf(e), cols = std::min(seats, 6);
            float pw = 5, gap = 2, w = cols * pw + (cols - 1) * gap;
            float x0 = e.pos.x - w * 0.5f, y0 = e.pos.y + unitRadius(e) + 4;
            for (int i = 0; i < seats; ++i) {
                float px = x0 + (i % cols) * (pw + gap), y = y0 + (i / cols) * (pw + gap);
                d.rect(px - 1, y - 1, pw + 2, pw + 2, rgba(0, 0, 0, .7f));
                if (i < (int) e.passengers.size()) d.rect(px, y, pw, pw, teamColor(e.owner));
            }
        }
    }

    // Projectiles
    for (const Shot &s: shots_) {
        const Entity *tgt = ent(s.target);
        Vec2 to = tgt && !isBuilding(*tgt) ? tgt->pos : s.to;
        Vec2 p = lerp(s.from, to, s.t / s.dur);
        if (s.bomb) {
            // A planted charge: only its owner's team sees it blinking.
            if (teamOf(s.owner) == pl_[PLAYER].team && std::fmod(s.t, 0.5f) < 0.25f) d.circle(s.to, 4, rgba(1, .2f, .15f), 8);
        } else if (s.air) {
            d.circle(p, 3, rgba(.95f, .9f, .75f), 6);
        } else if (s.splash > 0) {
            d.circle(p, 4, rgba(1, .85f, .5f), 8);
        } else if (ent(s.attacker) && ents_[s.attacker].type == T_ROCKET) {
            Vec2 dir = normalize(to - s.from);
            d.line(p - dir * 14, p - dir * 4, 3, rgba(.8f, .8f, .8f, .5f));
            d.line(p - dir * 5, p, 3, rgba(1, .6f, .2f));
        } else {
            Vec2 dir = normalize(to - s.from);
            d.line(p - dir * 10, p, 3, rgba(.6f, .9f, 1));
        }
    }

    for (const Strike &s: strikes_) {
        float left = kStrikeDelay - s.t, pulse = 0.5f + 0.5f * std::sin(realTime_ * 12);
        d.circle(s.p, kStrikeRadius, rgba(1, .2f, .15f, .08f + .06f * pulse), 40);
        d.ring(s.p, kStrikeRadius, 3, rgba(1, .3f, .2f, .6f + .4f * pulse), 40);
        d.ring(s.p, kStrikeRadius * (left / kStrikeDelay), 2, rgba(1, .6f, .3f, .8f), 40);
        d.line(s.p + Vec2(-14, 0), s.p + Vec2(14, 0), 2, rgba(1, .3f, .2f));
        d.line(s.p + Vec2(0, -14), s.p + Vec2(0, 14), 2, rgba(1, .3f, .2f));
    }

    // Effects
    for (const Fx &f: fx_) {
        float k = f.t / f.dur;
        switch (f.kind) {
            case FX_TRACER:
                d.line(f.a, f.b, f.size, fade(f.col, 1 - k));
                break;
            case FX_FLASH:
                d.circle(f.a, f.size * (1 - k * 0.5f), fade(f.col, 1 - k), 8);
                break;
            case FX_EXPLODE: {
                float r = f.size * (0.4f + 0.8f * k);
                d.circle(f.a, r, fade(rgba(.25f, .2f, .18f), (1 - k) * 0.6f), 16);
                d.circle(f.a, r * 0.75f, fade(f.col, 1 - k), 16);
                d.circle(f.a, r * 0.4f * (1 - k), fade(rgba(1, 1, .8f), 1 - k), 12);
                break;
            }
            case FX_SPARK: {
                for (int i = 0; i < 3; ++i) {
                    Vec2 o = fromAngle(i * 2.1f + f.a.x) * (f.size * k * 1.5f);
                    d.rect(f.a.x + o.x - 1.5f, f.a.y + o.y - 1.5f, 3, 3, fade(f.col, 1 - k));
                }
                break;
            }
            case FX_MARK:
                d.ring(f.a, f.size * (1 - k * 0.6f), 2.5f, fade(f.col, 1 - k), 20);
                break;
            default:
                break;
        }
    }

    // Placement ghost
    if (mode_ == MODE_PLACE && placeVisible_) {
        const TypeDef &td = kTypes[placeType_];
        int tx, ty;
        placementTile(placePos_, tx, ty);
        bool ok = canPlace(placeType_, tx, ty, PLAYER);
        bool onDeposit = depositFor(placeType_) != T_COUNT;
        for (int y = ty; y < ty + td.tilesH; ++y) {
            for (int x = tx; x < tx + td.tilesW; ++x) {
                bool free = onDeposit || (inMap(x, y) && !blocked(x, y) && vis_[idx(x, y)] != 0);
                d.rect(x * TILE + 1, y * TILE + 1, TILE - 2, TILE - 2,
                       free && ok ? rgba(.2f, 1, .3f, .35f) : rgba(1, .2f, .2f, .4f));
            }
        }
        Rectf r{tx * TILE + 2, ty * TILE + 2, td.tilesW * TILE - 4, td.tilesH * TILE - 4};
        drawBuildingShape(d, placeType_, PLAYER, r, -kPi / 4, 0);
        d.rect(r, ok ? rgba(.2f, 1, .3f, .25f) : rgba(1, .2f, .2f, .35f));
    }

    // Health bars & progress
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (!e.alive || isDeposit(e.type) || inside(e) || !inView(e.pos, 4 * TILE)) continue;
        bool vis = e.owner == PLAYER || visibleToPlayer(e);
        if (!vis) continue;
        const TypeDef &td = kTypes[e.type];
        bool show = selected[id] || e.hp < maxHp(e) - 0.01f || !e.complete;
        if (!show) continue;
        float hx, hy;
        halfExtents(e, hx, hy);
        float w = isBuilding(e) ? hx * 1.6f : std::max(20.f, hx * 2.4f);
        Vec2 top{e.pos.x, e.pos.y - hy - 8};
        drawHealthBar(d, top, w, e.hp / maxHp(e), isBuilding(e) ? 5 : 3.5f);
        if (isBuilding(e) && (!e.complete || !e.queue.empty() || e.upgrading) && e.owner == PLAYER) {
            float prog = !e.complete ? e.progress
                                     : (e.upgrading ? e.trainT / std::max(1.f, e.upgradeTime)
                                                    : e.trainT / kTypes[e.queue.front()].buildTime);
            d.rect(top.x - w * 0.5f, top.y + 8, w, 4, rgba(0, 0, 0, .8f));
            d.rect(top.x - w * 0.5f, top.y + 8, w * clampf(prog, 0, 1), 4, rgba(.4f, .8f, 1));
        }
    }

    renderFog(d, x0, y0, x1, y1);
}

void Game::renderFog(Draw2D &d, int x0, int y0, int x1, int y1) {
    auto fogA = [&](int x, int y) {
        x = std::min(std::max(x, 0), mapW_ - 1);
        y = std::min(std::max(y, 0), mapH_ - 1);
        uint8_t v = vis_[idx(x, y)];
        return v == 0 ? 1.f : (v == 1 ? 0.5f : 0.f);
    };
    int cw = x1 - x0 + 2, ch = y1 - y0 + 2;
    if (cw <= 0 || ch <= 0) return;
    std::vector<float> corner((size_t) (cw * ch));
    for (int y = 0; y < ch; ++y) {
        for (int x = 0; x < cw; ++x) {
            int cx = x0 + x, cy = y0 + y;
            corner[y * cw + x] = (fogA(cx - 1, cy - 1) + fogA(cx, cy - 1) + fogA(cx - 1, cy) + fogA(cx, cy)) * 0.25f;
        }
    }
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            int lx = x - x0, ly = y - y0;
            float a = corner[ly * cw + lx], b = corner[ly * cw + lx + 1];
            float c = corner[(ly + 1) * cw + lx + 1], e = corner[(ly + 1) * cw + lx];
            if (a + b + c + e <= 0) continue;
            Vec2 p{x * TILE, y * TILE};
            d.quad(p, p + Vec2(TILE, 0), p + Vec2(TILE, TILE), p + Vec2(0, TILE),
                   rgba(0, 0, 0, a), rgba(0, 0, 0, b), rgba(0, 0, 0, c), rgba(0, 0, 0, e));
        }
    }
}

// ---------------------------------------------------------------------------------------------
// HUD
// ---------------------------------------------------------------------------------------------

void Game::renderHud(Draw2D &d) {
    buildButtons();
    float u = ui_;
    Color accent = rgba(.25f, .62f, 1.f, .7f);

    // Top bar
    d.rect(0, 0, screenW_, topH_, rgba(.05f, .06f, .08f, .92f));
    d.rect(0, topH_ - 2 * u, screenW_, 2 * u, accent);
    float tp = 2.8f * u, ty = (topH_ - 7 * tp) * 0.5f;
    // Ore: a rusty chunk. Fuel: an amber drop.
    Vec2 mi{22 * u, topH_ * 0.5f};
    d.polygon(mi, 10 * u, 6, 0.3f, rgba(.55f, .36f, .24f));
    d.polygon(mi + Vec2(-2 * u, -3 * u), 5 * u, 5, 0, rgba(.74f, .5f, .32f));
    d.rect(mi.x + 2 * u, mi.y + 1 * u, 3 * u, 3 * u, rgba(1, .74f, .32f));
    d.text(std::to_string(ore_[PLAYER]), 40 * u, ty, tp, kWhite);
    Vec2 fi{152 * u, topH_ * 0.5f + 3 * u};
    Color fuelCol = rgba(1, .72f, .2f);
    d.circle(fi, 7 * u, fuelCol, 14);
    d.tri(fi + Vec2(-6.2f * u, -3 * u), fi + Vec2(0, -14 * u), fi + Vec2(6.2f * u, -3 * u), fuelCol);
    d.circle(fi + Vec2(-2.5f * u, 1 * u), 2 * u, rgba(1, .92f, .65f), 8);
    d.text(std::to_string(fuel_[PLAYER]), 168 * u, ty, tp, kWhite);

    float sx = 290 * u;
    bool capped = supplyUsed_[PLAYER] >= supplyCap_[PLAYER];
    Color supCol = capped ? rgba(1, .35f, .3f) : rgba(.45f, .95f, .5f);
    d.rect(sx - 10 * u, topH_ * 0.5f - 2 * u, 20 * u, 12 * u, supCol);
    d.tri({sx - 13 * u, topH_ * 0.5f - 2 * u}, {sx, topH_ * 0.5f - 12 * u}, {sx + 13 * u, topH_ * 0.5f - 2 * u}, supCol);
    d.text(std::to_string(supplyUsed_[PLAYER]) + "/" + std::to_string(supplyCap_[PLAYER]), sx + 20 * u, ty, tp,
           capped ? rgba(1, .45f, .4f) : kWhite);

    d.text(clockText(gameTime_), 460 * u, ty, tp, rgba(.75f, .8f, .9f));

    // Attack alerts: an arrow at the screen edge pointing at the fight when it's off screen,
    // pulsing rings on it when it's in view, and a red flash around the edges at first.
    if (pingT_ > 0 && screen_ == SCR_PLAY) {
        Color ac = pingOwner_ == PLAYER ? rgba(1, .25f, .2f) : teamColor(pingOwner_);
        float pulse = 0.55f + 0.45f * std::sin(realTime_ * 10);
        if (pingT_ > 4.5f && pingOwner_ == PLAYER) {
            float ea = (pingT_ - 4.5f) / 1.5f * .35f * pulse, ew = 10 * u;
            d.rect(0, topH_, screenW_, ew, fade(ac, ea));
            d.rect(0, panelY_ - ew, screenW_, ew, fade(ac, ea));
            d.rect(0, topH_, ew, panelY_ - topH_, fade(ac, ea));
            d.rect(screenW_ - ew, topH_, ew, panelY_ - topH_, fade(ac, ea));
        }
        Vec2 sp = toScreen(pingPos_);
        if (onScreen(pingPos_)) {
            for (int k = 0; k < 2; ++k) {
                float f = std::fmod(realTime_ * 1.2f + k * 0.5f, 1.f);
                d.ring(sp, (14 + 46 * f) * u, 3 * u, fade(ac, (1 - f) * .9f), 28);
            }
        } else {
            Vec2 c{screenW_ * 0.5f, (topH_ + panelY_) * 0.5f};
            Vec2 dir = normalize(sp - c);
            float mx = 40 * u, hx = screenW_ * 0.5f - mx, hy = (panelY_ - topH_) * 0.5f - mx;
            float k = std::min(hx / std::max(1e-3f, std::fabs(dir.x)), hy / std::max(1e-3f, std::fabs(dir.y)));
            Vec2 tip = c + dir * k, side{-dir.y, dir.x};
            float len = 34 * u, wid = 20 * u;
            Vec2 base = tip - dir * len;
            d.tri(tip + dir * 3 * u, base + side * (wid + 3 * u), base - side * (wid + 3 * u), rgba(0, 0, 0, .6f));
            d.tri(tip, base + side * wid, base - side * wid, fade(ac, 0.5f + 0.5f * pulse));
        }
    }
    if (msgT_ > 0) {
        float a = std::min(1.f, msgT_ / 0.5f);
        float px = (msgIsAlert_ ? 3.f : 2.6f) * u;
        float w = Draw2D::textWidth(msg_, px);
        msgRect_ = {screenW_ * 0.5f - w * 0.5f - 12 * u, topH_ + 10 * u, w + 24 * u, 7 * px + 16 * u};
        if (msgIsAlert_) {
            float pulse = 0.6f + 0.4f * std::sin(realTime_ * 10);
            Color ac = pingOwner_ == PLAYER ? rgba(1, .25f, .2f) : teamColor(pingOwner_);
            d.rect(msgRect_, fade(shade(ac, 0.35f), .85f * a));
            d.rectOutline(msgRect_, 2.5f * u, fade(ac, a * pulse));
            d.textCentered(msg_, screenW_ * 0.5f, topH_ + 18 * u, px, fade(kWhite, a));
        } else {
            d.rect(msgRect_, rgba(0, 0, 0, .55f * a));
            d.textCentered(msg_, screenW_ * 0.5f, topH_ + 18 * u, px, fade(rgba(1, .9f, .5f), a));
        }
    }
    if (mode_ == MODE_PLACE) {
        d.textCentered("TAP THE MAP TO PLACE - DRAG TO ADJUST", screenW_ * 0.5f, panelY_ - 26 * u, 2 * u,
                       rgba(1, 1, 1, .85f));
    } else if (mode_ == MODE_ATTACK) {
        d.textCentered("ATTACK: TAP AN ENEMY OR A LOCATION", screenW_ * 0.5f, panelY_ - 26 * u, 2 * u,
                       rgba(1, .6f, .5f, .9f));
    } else if (mode_ == MODE_BOARD) {
        d.textCentered("BOARD: TAP ONE OF YOUR TANKS, ROVERS OR BUNKERS", screenW_ * 0.5f, panelY_ - 26 * u, 2 * u,
                       rgba(.5f, 1, .6f, .9f));
    } else if (mode_ == MODE_STRIKE) {
        d.textCentered("ORBITAL STRIKE: TAP ANYWHERE ON THE MAP - IT HITS EVERYONE IN THE BLAST", screenW_ * 0.5f,
                       panelY_ - 26 * u, 2 * u, rgba(1, .45f, .35f, .95f));
    }

    // Box selection
    if (gesture_ == G_BOX && numTouches_ > 0) {
        Vec2 a = touches_[0].start, b = touches_[0].cur;
        Rectf r{std::min(a.x, b.x), std::min(a.y, b.y), std::fabs(a.x - b.x), std::fabs(a.y - b.y)};
        d.rect(r, rgba(.3f, 1, .4f, .12f));
        d.rectOutline(r, 2 * u, rgba(.3f, 1, .4f, .9f));
    }

    // Bottom panel
    d.rect(0, panelY_, screenW_, panelH_, rgba(.07f, .08f, .1f, .96f));
    d.rect(0, panelY_, screenW_, 2 * u, accent);
    renderMinimap(d);
    renderSelectionInfo(d);

    // Buttons
    for (size_t i = 0; i < buttons_.size(); ++i) {
        const Button &b = buttons_[i];
        bool pressed = (int) i == pressedBtn_ && gesture_ == G_HUD;
        Color bg = pressed ? rgba(.25f, .32f, .42f) : (b.enabled ? rgba(.13f, .16f, .21f) : rgba(.09f, .09f, .11f));
        d.rect(b.r, bg);
        d.rectOutline(b.r, 1.5f * u, b.enabled ? rgba(.3f, .5f, .75f) : rgba(.2f, .2f, .24f));
        Color txt = b.enabled ? kWhite : rgba(.45f, .45f, .5f);
        if (b.action == A_IDLE || b.action == A_ARMY || b.action == A_SPEED || b.action == A_PAUSE) {
            float px = 2 * u;
            d.textCentered(b.label, b.r.x + b.r.w * 0.5f, b.r.y + (b.r.h - 7 * px) * 0.5f, px, txt);
            continue;
        }
        if (b.action == A_SQUAD) {
            // Squad number on the left, how many are in it on the right ("+" when empty).
            bool empty = b.sub == "+";
            float px = 2.4f * u, py = b.r.y + (b.r.h - 7 * px) * 0.5f;
            d.text(b.label, b.r.x + 7 * u, py, px, empty ? rgba(.6f, .65f, .75f) : rgba(.45f, .95f, .55f));
            float sp = 1.7f * u;
            float sw = Draw2D::textWidth(b.sub, sp);
            d.text(b.sub, b.r.x + b.r.w - 6 * u - sw, b.r.y + (b.r.h - 7 * sp) * 0.5f + 1 * u, sp,
                   empty ? rgba(.5f, .55f, .65f) : kWhite);
            continue;
        }
        Vec2 ic{b.r.x + b.r.w * 0.5f, b.r.y + b.r.h * 0.26f};
        float is = b.r.h * 0.34f;
        switch (b.action) {
            case A_TRAIN:
            case A_BUILD:
            case A_FORTIFY:
            case A_LAY_MINE:
            case A_ORBITAL:
                drawIcon(d, b.param, PLAYER, ic, is);
                if (b.action == A_FORTIFY) {
                    Color c = rgba(1, .85f, .3f);
                    Vec2 a = ic + Vec2(is * 0.7f, 0);
                    d.tri(a + Vec2(0, -is * 0.4f), a + Vec2(is * 0.25f, -is * 0.05f), a + Vec2(-is * 0.25f, -is * 0.05f), c);
                    d.rect(a.x - 2 * u, a.y - is * 0.05f, 4 * u, is * 0.4f, c);
                }
                break;
            case A_RESEARCH: {
                drawIcon(d, b.param, PLAYER, ic, is);
                Color c = rgba(1, .85f, .3f);
                Vec2 a = ic + Vec2(is * 0.75f, -is * 0.1f);
                if (b.arg == UK_WEAPONS) {   // a blade
                    d.line(a + Vec2(-is * 0.2f, is * 0.3f), a + Vec2(is * 0.2f, -is * 0.3f), 3 * u, c);
                    d.line(a + Vec2(-is * 0.22f, 0), a + Vec2(0, is * 0.2f), 3 * u, c);
                } else if (b.arg == UK_ARMOR) {   // a shield
                    d.polygon(a, is * 0.28f, 6, kPi / 6, c);
                    d.polygon(a, is * 0.16f, 6, kPi / 6, rgba(.13f, .16f, .21f));
                } else {                          // cargo bay: a plus
                    d.rect(a.x - is * 0.25f, a.y - 2 * u, is * 0.5f, 4 * u, c);
                    d.rect(a.x - 2 * u, a.y - is * 0.25f, 4 * u, is * 0.5f, c);
                }
                break;
            }
            case A_SELF_DESTRUCT: {
                float pulse = b.warn ? 0.6f + 0.4f * std::sin(realTime_ * 12) : 1.f;
                Color c = rgba(1, .3f * pulse, .2f * pulse);
                for (int k = 0; k < 8; ++k) {
                    Vec2 dir = fromAngle(k * kPi / 4);
                    d.line(ic + dir * (is * 0.22f), ic + dir * (is * 0.48f), 3 * u, c);
                }
                d.circle(ic, is * 0.2f, c, 16);
                break;
            }
            case A_CATEGORY:
                if (b.param != T_COUNT) {
                    drawIcon(d, b.param, PLAYER, ic, is);
                } else {
                    Color c = b.enabled ? rgba(.5f, .9f, 1) : rgba(.35f, .38f, .45f);
                    d.tri(ic + Vec2(0, -is * 0.5f), ic + Vec2(is * 0.4f, 0), ic + Vec2(-is * 0.4f, 0), c);
                    d.rect(ic.x - is * 0.15f, ic.y, is * 0.3f, is * 0.45f, c);
                }
                break;
            case A_BACK: {
                Color c = rgba(.5f, .9f, 1);
                d.tri(ic + Vec2(-is * 0.5f, 0), ic + Vec2(0, -is * 0.4f), ic + Vec2(0, is * 0.4f), c);
                d.rect(ic.x, ic.y - is * 0.15f, is * 0.45f, is * 0.3f, c);
                break;
            }
            case A_STOP:
                d.rect(ic.x - is * 0.3f, ic.y - is * 0.3f, is * 0.6f, is * 0.6f, rgba(.9f, .3f, .25f));
                break;
            case A_HOLD:
                d.ring(ic, is * 0.32f, 4 * u, rgba(.9f, .8f, .3f), 20);
                d.rect(ic.x - 2 * u, ic.y - is * 0.2f, 4 * u, is * 0.4f, rgba(.9f, .8f, .3f));
                break;
            case A_ATTACK:
                d.ring(ic, is * 0.32f, 3 * u, rgba(1, .35f, .3f), 20);
                d.rect(ic.x - is * 0.5f, ic.y - 1.5f * u, is, 3 * u, rgba(1, .35f, .3f));
                d.rect(ic.x - 1.5f * u, ic.y - is * 0.5f, 3 * u, is, rgba(1, .35f, .3f));
                break;
            case A_BOARD:
            case A_UNLOAD: {
                // A vehicle bay with an arrow going in (board) or out (unload).
                Color c = rgba(.45f, .95f, .55f);
                d.rectOutline(ic.x - is * 0.4f, ic.y, is * 0.8f, is * 0.35f, 2.5f * u, c);
                float tip = b.action == A_BOARD ? ic.y + is * 0.1f : ic.y - is * 0.45f;
                float tail = b.action == A_BOARD ? ic.y - is * 0.45f : ic.y + is * 0.1f;
                float head = b.action == A_BOARD ? -1.f : 1.f;
                d.rect(ic.x - 1.5f * u, std::min(tip, tail), 3 * u, std::fabs(tail - tip), c);
                d.tri({ic.x - is * 0.18f, tip + head * is * 0.18f}, {ic.x + is * 0.18f, tip + head * is * 0.18f},
                      {ic.x, tip}, c);
                break;
            }
            case A_CANCEL:
            case A_DEQUEUE:
                d.line(ic + Vec2(-is, -is) * 0.3f, ic + Vec2(is, is) * 0.3f, 5 * u, rgba(.9f, .3f, .25f));
                d.line(ic + Vec2(-is, is) * 0.3f, ic + Vec2(is, -is) * 0.3f, 5 * u, rgba(.9f, .3f, .25f));
                break;
            default:
                break;
        }
        float lpx = std::min(1.6f * u, (b.r.w - 8 * u) / (b.label.size() * 6.f));
        float spx = b.sub.empty() ? 0 : std::min(1.4f * u, (b.r.w - 8 * u) / (b.sub.size() * 6.f));
        float ly = b.r.y + b.r.h * 0.5f;
        if (b.sub.empty()) ly += 4 * u;
        d.textCentered(b.label, b.r.x + b.r.w * 0.5f, ly, lpx, txt);
        if (!b.sub.empty()) {
            Color sc = !b.enabled ? rgba(.8f, .45f, .4f) : (b.warn ? rgba(1, .4f, .35f) : rgba(.45f, .85f, 1));
            d.textCentered(b.sub, b.r.x + b.r.w * 0.5f, ly + 7 * lpx + 3 * u, spx, sc);
        }
    }
}

void Game::renderMinimap(Draw2D &d) {
    const Rectf &m = minimap_;
    float sx = m.w / mapW_, sy = m.h / mapH_;
    d.rect(m.x - 2, m.y - 2, m.w + 4, m.h + 4, rgba(.2f, .22f, .28f));
    d.rect(m, kBlack);
    // Terrain with fog, run-length encoded per row.
    for (int y = 0; y < mapH_; ++y) {
        int x = 0;
        while (x < mapW_) {
            int i = idx(x, y);
            uint8_t v = vis_[i], t = terrain_[i];
            int x2 = x + 1;
            while (x2 < mapW_ && vis_[idx(x2, y)] == v && terrain_[idx(x2, y)] == t) ++x2;
            if (v != 0) {
                float k = v == 2 ? 1.f : 0.55f;
                Color c = t ? rgba(.14f * k, .13f * k, .12f * k) : rgba(.36f * k, .31f * k, .24f * k);
                d.rect(m.x + x * sx, m.y + y * sy, (x2 - x) * sx, sy, c);
            }
            x = x2;
        }
    }
    float dot = std::max(2.f, 1.4f * sx);
    for (int id: live_) {
        const Entity &e = ents_[id];
        if (!e.alive) continue;
        if (isBuilding(e)) {
            if (isDeposit(e.type) && (e.cover >= 0 || vis_[idx(e.tx, e.ty)] == 0)) continue;
            if (hostile(e.owner, PLAYER) && !e.seen) continue;
            const TypeDef &td = kTypes[e.type];
            Color c = e.type == T_ORE ? rgba(.85f, .55f, .3f)
                                      : (e.type == T_OIL ? rgba(.6f, .5f, .75f) : teamColor(e.owner));
            d.rect(m.x + e.tx * sx, m.y + e.ty * sy, td.tilesW * sx, td.tilesH * sy, c);
        } else {
            if (inside(e) || (e.owner != PLAYER && !visibleToPlayer(e))) continue;
            d.rect(m.x + e.pos.x / TILE * sx - dot * 0.5f, m.y + e.pos.y / TILE * sy - dot * 0.5f, dot, dot,
                   teamColor(e.owner));
        }
    }
    if (pingT_ > 0) {
        Vec2 p{m.x + pingPos_.x / TILE * sx, m.y + pingPos_.y / TILE * sy};
        float k = std::fmod(pingT_, 1.f);
        Color pc = pingOwner_ == PLAYER ? rgba(1, .3f, .25f) : teamColor(pingOwner_);
        d.ring(p, (4 + 14 * (1 - k)) * ui_, 2 * ui_, fade(pc, k), 20);
        d.ring(p, (10 + 22 * (1 - k)) * ui_, 1.5f * ui_, fade(pc, k * .6f), 24);
    }
    // Camera frustum
    float cx = m.x + cam_.x / TILE * sx, cy = m.y + (cam_.y + topH_ / scale_) / TILE * sy;
    float cw = screenW_ / scale_ / TILE * sx, chh = (panelY_ - topH_) / scale_ / TILE * sy;
    float x0 = std::max(cx, m.x), y0 = std::max(cy, m.y);
    float x1 = std::min(cx + cw, m.x + m.w), y1 = std::min(cy + chh, m.y + m.h);
    if (x1 > x0 && y1 > y0) d.rectOutline(x0, y0, x1 - x0, y1 - y0, 1.5f * ui_, rgba(1, 1, 1, .9f));
}

void Game::renderSelectionInfo(Draw2D &d) {
    const Rectf &r = info_;
    float u = ui_;
    d.rect(r, rgba(.05f, .06f, .08f));
    d.rectOutline(r, 1.5f * u, rgba(.18f, .22f, .3f));
    float px = 2.f * u, pad = 10 * u;

    if (sel_.empty()) {
        d.text("TAP A UNIT TO SELECT IT\nTAP THE GROUND TO MOVE OR ATTACK\nHOLD, THEN DRAG TO BOX SELECT\n"
               "DRAG TO SCROLL - PINCH TO ZOOM\nDOUBLE TAP: SELECT ALL OF A TYPE",
               r.x + pad, r.y + pad, 1.6f * u, rgba(.55f, .6f, .7f));
        return;
    }

    if (sel_.size() == 1) {
        const Entity &e = ents_[sel_[0]];
        const TypeDef &td = kTypes[e.type];
        d.text(td.name, r.x + pad, r.y + pad, 2.6f * u, e.owner == PLAYER || e.owner < 0 ? kWhite : mix(relationColor(e.owner), kWhite, .3f));
        float iconS = std::min(64 * u, r.h - 50 * u);
        Vec2 ic{r.x + pad + iconS * 0.5f, r.y + 34 * u + iconS * 0.5f};
        d.rect(ic.x - iconS * 0.5f, ic.y - iconS * 0.5f, iconS, iconS, rgba(.1f, .12f, .15f));
        drawIcon(d, e.type, e.owner, ic, iconS * 0.8f);
        float tx = r.x + pad * 2 + iconS, tyy = r.y + 36 * u, tw = r.w - (tx - r.x) - pad;
        Color dim = rgba(.7f, .75f, .85f);

        if (e.type == T_ORE) {
            d.text("ORE LEFT: " + std::to_string(e.amount), tx, tyy, px, rgba(1, .7f, .4f));
            d.text("BUILD A SMELTER ON IT FOR +60% ORE", tx, tyy + 24 * u, 1.5f * u, dim);
            return;
        }
        if (e.type == T_OIL) {
            d.text("OIL LEFT: " + std::to_string(e.amount), tx, tyy, px, rgba(1, .72f, .2f));
            d.text("BUILD AN OIL REFINERY ON IT FOR FUEL", tx, tyy + 24 * u, 1.5f * u, dim);
            return;
        }
        drawHealthBar(d, {tx + tw * 0.5f, tyy}, tw, e.hp / maxHp(e), 8 * u);
        d.text("HP " + std::to_string((int) std::ceil(e.hp)) + "/" + std::to_string((int) maxHp(e)), tx,
               tyy + 16 * u, px, dim);
        float ly = tyy + 40 * u;
        if (!td.building) {
            if (td.damage > 0) {
                char buf[64];
                snprintf(buf, sizeof(buf), "DMG %d  RANGE %d  ARMOR %d", (int) td.damage,
                         std::max(1, (int) (td.range / TILE + 0.5f)), (int) td.armor);
                d.text(buf, tx, ly, 1.7f * u, dim);
                ly += 22 * u;
            }
            if (td.damage > 0 || e.kills > 0) {
                d.text("KILLS " + std::to_string(e.kills), tx + tw - Draw2D::textWidth("KILLS " + std::to_string(e.kills), 1.7f * u),
                       tyy + 16 * u, 1.7f * u, e.kills > 0 ? rgba(1, .8f, .3f) : dim);
            }
            const char *status = "IDLE";
            switch (e.order) {
                case O_MOVE: status = "MOVING"; break;
                case O_ATTACK_MOVE: status = e.target >= 0 ? "ENGAGING" : "ATTACK MOVING"; break;
                case O_ATTACK: status = "ATTACKING"; break;
                case O_HOLD: status = "HOLDING POSITION"; break;
                case O_GATHER: status = "MINING ORE"; break;
                case O_RETURN: status = "RETURNING CARGO"; break;
                case O_BUILD: status = "GOING TO BUILD SITE"; break;
                case O_CONSTRUCT: status = "CONSTRUCTING"; break;
                case O_BOARD: status = "BOARDING"; break;
                default: break;
            }
            if (e.owner == PLAYER) {
                d.text(status, tx, ly, 1.7f * u, rgba(.5f, .9f, 1));
                ly += 22 * u;
            }
            static const struct { EType t; const char *note; } kNotes[] = {
                {T_ROCKET, "3X DAMAGE VS VEHICLES AND AIRSHIPS"},
                {T_MEDIC, "HEALS NEARBY SOLDIERS AND WORKERS"},
                {T_FLAMER, "SPLASH - BURNS SOLDIERS AND BUNKERS"},
                {T_INFILTRATOR, "HIDES WHEN STILL - ATTACK A BUILDING TO PLANT A CHARGE"},
                {T_HOWITZER, "LONG RANGE - MUST STOP TO FIRE - NOT UP CLOSE"},
                {T_FLAK, "ANTI-AIR ONLY - BURSTS HIT GROUPS"},
                {T_REPAIR_RIG, "REPAIRS VEHICLES AND BUILDINGS FOR ORE"},
                {T_MINELAYER, "LAYS HIDDEN MINES (20 ORE EACH)"},
                {T_INTERCEPTOR, "FAST - HITS AIRSHIPS ONLY"},
                {T_DIRIGIBLE, "BOMBARDS STRUCTURES FROM LONG RANGE"},
                {T_TENDER, "LAUNCHES UP TO 4 ATTACK DRONES"},
                {T_DRONE, "FOLLOWS ITS TENDER"},
                {T_MINE, "HIDDEN - EXPLODES UNDER ENEMY GROUND UNITS"},
            };
            const char *note = nullptr;
            for (const auto &n: kNotes) {
                if (n.t == e.type) note = n.note;
            }
            if (e.type == T_INFILTRATOR && cloaked(e)) note = "HIDDEN";
            if (e.type == T_HOWITZER) note = e.deployT >= kDeployTime ? "DEPLOYED - READY TO FIRE" : note;
            if (note) {
                d.text(note, tx, ly, 1.5f * u, rgba(1, .85f, .4f));
            } else if (e.type == T_AIR_HEAVY) {
                d.text("BOMBS GROUND TARGETS ONLY", tx, ly, 1.5f * u, rgba(1, .85f, .4f));
            } else if (e.type == T_AIR_LIGHT) {
                d.text("HITS AIR AND GROUND", tx, ly, 1.5f * u, rgba(1, .85f, .4f));
            } else if (e.type == T_AIR_SCOUT) {
                d.text("FAST - SEES FAR - UNARMED", tx, ly, 1.5f * u, rgba(1, .85f, .4f));
            } else if (e.type == T_OFFICER) {
                d.text("AURA: +25% DMG, FIRE RATE, +1 ARMOR", tx, ly, 1.5f * u, rgba(1, .85f, .4f));
            } else if (isTransport(e.type)) {
                std::string seats = "PASSENGERS " + std::to_string(e.passengers.size()) + "/" +
                                    std::to_string(seatsOf(e));
                if (e.type == T_ROVER) seats += " - THEY FIRE FROM INSIDE";
                if (e.type == T_AIR_TRANSPORT) seats += " - SOLDIERS OR WORKERS";
                if (e.type == T_MEDEVAC) seats += " - HEALS THEM";
                d.text(seats, tx, ly, 1.5f * u, rgba(.45f, .95f, .55f));
            }
            return;
        }
        if (!e.complete) {
            d.text("UNDER CONSTRUCTION " + std::to_string((int) (e.progress * 100)) + "%", tx, ly, 1.7f * u,
                   rgba(1, .85f, .4f));
            return;
        }
        if (td.damage > 0 || e.kills > 0) {
            d.text("KILLS " + std::to_string(e.kills), tx + tw - Draw2D::textWidth("KILLS " + std::to_string(e.kills), 1.7f * u),
                   tyy + 16 * u, 1.7f * u, e.kills > 0 ? rgba(1, .8f, .3f) : dim);
        }
        {
            const char *bnote = e.type == T_WALL ? "BLOCKS ALL GROUND UNITS"
                              : e.type == T_GATE ? "OPENS FOR YOUR TEAM ONLY"
                              : e.type == T_FLAK_CANNON ? "ANTI-AIR ONLY - BURSTS HIT GROUPS"
                              : e.type == T_RADAR ? "SEES FAR - REVEALS HIDDEN UNITS AND MINES"
                              : e.type == T_HOSPITAL ? "HEALS SOLDIERS AND WORKERS NEARBY"
                              : e.type == T_REPAIR_BAY ? "REPAIRS VEHICLES AND AIRSHIPS NEARBY"
                              : e.type == T_SHIELD_GEN ? "NEARBY STRUCTURES TAKE 40% LESS DAMAGE"
                              : nullptr;
            if (bnote) {
                d.text(bnote, tx, ly, 1.6f * u, rgba(1, .85f, .4f));
                ly += 22 * u;
            }
            if (e.type == T_UPLINK) {
                bool ready = e.charge >= kUplinkCharge;
                d.text(ready ? "STRIKE READY" : "CHARGING " + std::to_string((int) (100 * e.charge / kUplinkCharge)) + "%", tx, ly,
                       1.7f * u, ready ? rgba(1, .4f, .3f) : rgba(.5f, .9f, 1));
                ly += 22 * u;
            }
        }
        if (td.supplyProvided > 0) {
            d.text("PROVIDES " + std::to_string(td.supplyProvided) + " SUPPLY", tx, ly, 1.7f * u, dim);
            ly += 22 * u;
        }
        if (const Entity *dep = ent(e.deposit)) {
            if (e.type == T_SMELTER) {
                d.text("ORE LEFT " + std::to_string(dep->amount) + " - MINED HERE YIELDS +60%", tx, ly, 1.6f * u,
                       rgba(1, .7f, .4f));
            } else if (dep->amount > 0) {
                d.text("OIL LEFT " + std::to_string(dep->amount) + " - SEND 2 WORKERS TO DRAW FUEL", tx, ly, 1.6f * u,
                       rgba(1, .72f, .2f));
            } else {
                d.text("OIL DEPLETED", tx, ly, 1.6f * u, rgba(1, .45f, .4f));
            }
            ly += 22 * u;
        }
        if (e.type == T_BUNKER) {
            int n = (int) e.passengers.size();
            d.text("LEVEL " + std::to_string(e.level) + "/" + std::to_string(maxFortify(e.type)) + "  ARMOR " +
                   std::to_string((int) armorOf(e)) + "  RANGE " + std::to_string((int) (td.range / TILE)),
                   tx, ly, 1.7f * u, dim);
            ly += 22 * u;
            std::string fire = n == 0 ? "EMPTY - SEND SOLDIERS IN TO FIRE"
                                      : "DMG " + std::to_string((int) td.damage) + " X " + std::to_string(n) +
                                        " INSIDE = " + std::to_string((int) td.damage * n);
            d.text(fire, tx, ly, 1.6f * u, n == 0 ? rgba(1, .6f, .4f) : rgba(.45f, .95f, .55f));
            ly += 22 * u;
            if (e.owner == PLAYER && e.upgrading) {
                d.text("FORTIFYING TO LEVEL " + std::to_string(e.level + 1), tx, ly, 1.6f * u, rgba(.5f, .9f, 1));
                d.rect(tx, ly + 16 * u, tw, 6 * u, rgba(0, 0, 0, .8f));
                d.rect(tx, ly + 16 * u, tw * clampf(e.trainT / std::max(1.f, e.upgradeTime), 0, 1), 6 * u, rgba(.4f, .8f, 1));
            }
        } else if (e.type == T_HQ) {
            d.text("REINFORCED " + std::to_string(e.level) + "/" + std::to_string(maxFortify(T_HQ)) + "  ARMOR " +
                   std::to_string((int) armorOf(e)) + "  BLAST RADIUS " + std::to_string((int) (kSelfDestructRadius / TILE)),
                   tx, ly, 1.6f * u, dim);
            ly += 22 * u;
            if (e.owner == PLAYER && e.upgrading) {
                d.text("REINFORCING TO LEVEL " + std::to_string(e.level + 1), tx, ly, 1.6f * u, rgba(.5f, .9f, 1));
                d.rect(tx, ly + 16 * u, tw, 6 * u, rgba(0, 0, 0, .8f));
                d.rect(tx, ly + 16 * u, tw * clampf(e.trainT / std::max(1.f, e.upgradeTime), 0, 1), 6 * u, rgba(.4f, .8f, 1));
                ly += 30 * u;
            }
        } else if (int line = researchLine(e.type); line >= 0) {
            std::string lv = "WEAPONS " + std::to_string(upg_[e.owner][line][0]) + "/" + std::to_string(kMaxUpgrade) + "   ARMOR " +
                             std::to_string(upg_[e.owner][line][1]) + "/" + std::to_string(kMaxUpgrade);
            if (line == U_AIR) lv += "   CARGO " + std::to_string(upg_[e.owner][line][2]) + "/" + std::to_string(kMaxUpgrade);
            d.text(lv, tx, ly, 1.7f * u, dim);
            ly += 22 * u;
            if (e.owner == PLAYER && e.upgrading) {
                static const char *kName[4] = {"", "WEAPONS ", "ARMOR ", "CARGO BAY "};
                d.text(std::string("RESEARCHING ") + kName[e.research] +
                       std::to_string(upg_[e.owner][line][e.research - 1] + 1), tx, ly, 1.6f * u, rgba(.5f, .9f, 1));
                d.rect(tx, ly + 16 * u, tw, 6 * u, rgba(0, 0, 0, .8f));
                d.rect(tx, ly + 16 * u, tw * clampf(e.trainT / std::max(1.f, e.upgradeTime), 0, 1), 6 * u, rgba(.4f, .8f, 1));
                ly += 30 * u;
            }
        } else if (td.damage > 0) {
            d.text("DMG " + std::to_string((int) td.damage) + "  RANGE " + std::to_string((int) (td.range / TILE)),
                   tx, ly, 1.7f * u, dim);
        }
        if (e.owner == PLAYER && !e.queue.empty()) {
            float prog = e.trainT / kTypes[e.queue.front()].buildTime;
            d.text(std::string("TRAINING ") + kTypes[e.queue.front()].name, tx, ly, 1.7f * u, rgba(.5f, .9f, 1));
            d.rect(tx, ly + 16 * u, tw, 6 * u, rgba(0, 0, 0, .8f));
            d.rect(tx, ly + 16 * u, tw * clampf(prog, 0, 1), 6 * u, rgba(.4f, .8f, 1));
            float cs = std::min(34 * u, (tw - 4 * 4 * u) / 5);
            for (int i = 0; i < 5; ++i) {
                Rectf c{tx + i * (cs + 4 * u), ly + 28 * u, cs, cs};
                d.rect(c, rgba(.1f, .12f, .15f));
                d.rectOutline(c, 1, rgba(.25f, .3f, .4f));
                if (i < (int) e.queue.size()) drawIcon(d, e.queue[i], PLAYER, c.center(), cs * 0.8f);
            }
        }
        return;
    }

    // Multi-selection grid
    float cell = 42 * u;
    int cols = std::max(1, (int) ((r.w - pad) / cell));
    int rows = std::max(1, (int) ((r.h - pad) / cell));
    int maxShown = cols * rows;
    int n = (int) sel_.size();
    for (int i = 0; i < n && i < maxShown; ++i) {
        const Entity &e = ents_[sel_[i]];
        Rectf c{r.x + pad * 0.5f + (i % cols) * cell, r.y + pad * 0.5f + (i / cols) * cell, cell - 4 * u,
                cell - 4 * u};
        if (i == maxShown - 1 && n > maxShown) {
            d.textCentered("+" + std::to_string(n - maxShown + 1), c.x + c.w * 0.5f, c.y + c.h * 0.35f, 2 * u, kWhite);
            break;
        }
        d.rect(c, rgba(.1f, .12f, .15f));
        drawIcon(d, e.type, e.owner, {c.x + c.w * 0.5f, c.y + c.h * 0.42f}, c.w * 0.6f);
        drawHealthBar(d, {c.x + c.w * 0.5f, c.y + c.h - 6 * u}, c.w - 8 * u, e.hp / maxHp(e), 3 * u);
        if (e.kills > 0) {
            std::string k = std::to_string(e.kills);
            d.text(k, c.x + c.w - 2 * u - Draw2D::textWidth(k, 1.3f * u), c.y + 2 * u, 1.3f * u, rgba(1, .8f, .3f));
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Screens
// ---------------------------------------------------------------------------------------------

Color Game::relationColor(int owner) const {
    if (owner == PLAYER) return rgba(.3f, 1, .4f);
    if (allied(owner, PLAYER)) return rgba(.4f, .85f, 1);
    if (hostile(owner, PLAYER)) return rgba(1, .3f, .25f);
    return rgba(1, 1, .5f);
}

void Game::renderEnd(Draw2D &d) {
    const float u = ui_, cx = screenW_ * 0.5f;
    const float a = std::min(1.f, endTimer_ * 1.5f);
    d.rect(0, 0, screenW_, screenH_, rgba(.01f, .02f, .04f, .9f * a));
    const Color dim = rgba(.6f, .65f, .75f);

    const char *title = victory_ ? "VICTORY" : "DEFEAT";
    Color col = victory_ ? rgba(.4f, 1, .5f) : rgba(1, .35f, .3f);
    d.textCentered(title, cx, 22 * u, 7 * u, fade(col, a));
    d.textCentered("MATCH TIME " + clockText(gameTime_), cx, 80 * u, 2 * u, fade(dim, a));

    // Table: one row per player.
    static const char *kSides[MAX_PLAYERS] = {"BLUE", "RED", "GREEN", "GOLD", "PURPLE", "ORANGE", "TEAL", "PINK"};
    const char *heads[] = {"PLAYER", "PLAYED AS", "BUILT", "LOST", "KILLS", "BUILT", "LOST", "RAZED", "ORE", "FUEL"};
    const float colX[] = {0, 230, 400, 480, 560, 660, 740, 820, 920, 1020};
    const float x0 = cx - 560 * u, hp = 1.6f * u;
    float y = 112 * u;
    d.text("UNITS", x0 + 400 * u, y - 18 * u, 1.3f * u, fade(dim, a * .7f));
    d.text("STRUCTURES", x0 + 660 * u, y - 18 * u, 1.3f * u, fade(dim, a * .7f));
    d.text("GATHERED", x0 + 920 * u, y - 18 * u, 1.3f * u, fade(dim, a * .7f));
    for (int c = 0; c < 10; ++c) d.text(heads[c], x0 + colX[c] * u, y, hp, fade(dim, a));
    d.rect(x0, y + 15 * u, 1120 * u, 1.5f * u, fade(rgba(.3f, .5f, .75f), a));
    y += 26 * u;
    int rows = 0;
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        if (!active(i)) continue;
        const MatchStats &s = stats_[i];
        std::string who = std::string(kSides[i]) + (i == PLAYER ? " (YOU)" : allied(i, PLAYER) ? " (ALLY)" : " (ENEMY)");
        std::string style = pl_[i].human ? "-" : aiStyleName(pl_[i].brain.style);
        std::string cells[] = {who, style, std::to_string(s.unitsBuilt), std::to_string(s.unitsLost),
                               std::to_string(s.kills), std::to_string(s.buildingsBuilt), std::to_string(s.buildingsLost),
                               std::to_string(s.razed), std::to_string(s.oreMined), std::to_string(s.fuelMined)};
        if (i == PLAYER) d.rect(x0 - 6 * u, y - 5 * u, 1132 * u, 22 * u, fade(rgba(.2f, .45f, .25f, .35f), a));
        for (int c = 0; c < 10; ++c) {
            Color cc = c == 0 ? teamColor(i) : (pl_[i].alive ? kWhite : rgba(.6f, .6f, .65f));
            d.text(cells[c], x0 + colX[c] * u, y, hp, fade(cc, a));
        }
        y += 24 * u;
        ++rows;
    }

    // Army size over time, one line per player.
    Rectf g{x0 + 40 * u, y + 34 * u, 1080 * u, 0};
    g.h = std::max(80 * u, screenH_ - 70 * u - g.y);
    d.text("ARMY SIZE OVER TIME", x0, g.y - 22 * u, 1.6f * u, fade(dim, a));
    d.rect(g, fade(rgba(.05f, .07f, .1f, .9f), a));
    d.rectOutline(g, 1.5f * u, fade(rgba(.2f, .26f, .35f), a));
    size_t samples = 0;
    int peak = 10;
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        if (!active(i)) continue;
        samples = std::max(samples, armyHist_[i].size());
        for (uint16_t v: armyHist_[i]) peak = std::max(peak, (int) v);
    }
    peak = (peak + 9) / 10 * 10;
    for (int k = 1; k < 4; ++k) {
        float gy = g.y + g.h * k / 4.f;
        d.rect(g.x, gy, g.w, 1 * u, fade(rgba(.2f, .25f, .32f, .6f), a));
    }
    d.text(std::to_string(peak), g.x - 36 * u, g.y, 1.4f * u, fade(dim, a));
    d.text("0", g.x - 18 * u, g.y + g.h - 10 * u, 1.4f * u, fade(dim, a));
    d.text(clockText(gameTime_), g.x + g.w - Draw2D::textWidth(clockText(gameTime_), 1.4f * u), g.y + g.h + 6 * u, 1.4f * u,
           fade(dim, a));
    if (samples >= 2) {
        // Draw the lines in from left to right as the screen opens.
        float reveal = std::min(1.f, endTimer_ / 1.2f);
        for (int i = MAX_PLAYERS - 1; i >= 0; --i) {   // you on top
            if (!active(i) || armyHist_[i].size() < 2) continue;
            const auto &hst = armyHist_[i];
            float thick = (i == PLAYER ? 3.f : 2.f) * u;
            for (size_t k = 1; k < hst.size(); ++k) {
                float f0 = (float) (k - 1) / (float) (samples - 1), f1 = (float) k / (float) (samples - 1);
                if (f0 > reveal) break;
                Vec2 p0{g.x + g.w * f0, g.y + g.h * (1 - hst[k - 1] / (float) peak)};
                Vec2 p1{g.x + g.w * f1, g.y + g.h * (1 - hst[k] / (float) peak)};
                d.line(p0, p1, thick, fade(teamColor(i), a));
            }
        }
    } else {
        d.textCentered("MATCH TOO SHORT TO CHART", g.x + g.w * 0.5f, g.y + g.h * 0.5f - 6 * u, 1.6f * u, fade(dim, a));
    }

    if (endTimer_ > 1.5f && std::fmod(realTime_, 1.2f) < 0.8f) {
        d.textCentered("TAP TO CONTINUE", cx, screenH_ - 34 * u, 2 * u, rgba(.8f, .85f, 1));
    }
}

void Game::renderPause(Draw2D &d) {
    const float u = ui_, cx = screenW_ * 0.5f;
    d.rect(0, 0, screenW_, screenH_, rgba(0, 0, 0, .6f));
    std::vector<MenuButton> bs;
    pauseButtons(bs);
    float top = bs.empty() ? screenH_ * 0.3f : bs[0].r.y;
    d.textCentered("PAUSED", cx, top - 70 * u, 5 * u, rgba(.4f, .75f, 1));
    d.textCentered("SQUADS: TAP 1-5 TO SAVE OR SELECT - TAP TWICE TO FIND - HOLD TO REPLACE", cx, top - 26 * u,
                   1.5f * u, rgba(.6f, .65f, .75f));
    for (const MenuButton &b: bs) {
        bool pressed = numTouches_ > 0 && b.r.contains(touches_[0].cur) && b.r.contains(touches_[0].start);
        bool danger = b.label.find("SURRENDER") != std::string::npos;
        Color edge = danger ? rgba(1, .4f, .35f) : rgba(.4f, .75f, 1);
        d.rect(b.r, pressed ? shade(edge, 0.45f) : rgba(.08f, .1f, .14f, .95f));
        d.rectOutline(b.r, 2.5f * u, edge);
        float px = 2.6f * u;
        d.textCentered(b.label, b.r.x + b.r.w * 0.5f, b.r.y + (b.r.h - 7 * px) * 0.5f, px, kWhite);
    }
}

void Game::render(Draw2D &d, int width, int height) {
    screenW_ = (float) width;
    screenH_ = (float) height;
    layout();
    glClearColor(.02f, .02f, .03f, 1);
    glClear(GL_COLOR_BUFFER_BIT);

    if (screen_ != SCR_PLAY && screen_ != SCR_END) {
        d.setView(0, 0, screenW_, screenH_);
        renderMenu(d);
        d.flush();
        return;
    }
    if (needCenter_) {
        int hq = nearestHQ(PLAYER, {0, 0});
        if (hq >= 0) centerCamera(ents_[hq].pos);
        needCenter_ = false;
    }
    clampCamera();
    d.setView(cam_.x, cam_.y, cam_.x + screenW_ / scale_, cam_.y + screenH_ / scale_);
    renderWorld(d);
    d.setView(0, 0, screenW_, screenH_);
    renderHud(d);
    if (screen_ == SCR_PLAY && paused_) renderPause(d);
    if (screen_ == SCR_END) renderEnd(d);
    d.flush();
}
