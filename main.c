// AUTRE-MONDE : L'ALLIANCE  -  hommage jeu d'action 3e personne (PS Vita, vita2d)
// Vue derriere Matt, pseudo-3D. Stick G: deplacement, stick D: camera,
// CROIX: attaque, CARRE: esquive, START: demarrer/rejouer, SELECT+START: quitter.
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <vita2d.h>

#define SW 960
#define SH 544
#define HORIZON 215.0f
#define FOCAL 560.0f
#define CAM_DIST 5.0f
#define CAM_H 2.8f
#define MAX_EN 26
#define N_RUIN 46
#define N_PLANT 70
#define ARENA 55.0f

typedef struct { float x, z, hp, hit, cd; int alive; } Enemy;
typedef struct { float x, z, w, h; int shade; } Ruin;
typedef struct { float x, z, h; } Plant;
typedef struct { float rz, sx; int type, idx; } Item;
enum { T_RUIN, T_PLANT, T_ENEMY, T_PLAYER };
enum { S_TITLE, S_PLAY, S_DEAD };

static Enemy en[MAX_EN];
static Ruin ruins[N_RUIN];
static Plant plants[N_PLANT];
static float px, pz, yaw, php;
static int atk, dodge, dodgecd, invuln, score, wave, state = S_TITLE;
static float dvx, dvz;
static float camx, camz, sy, cyw;
static unsigned int seed = 12345;

static float frand(void) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0f; }

static void project(float wx, float wz, float *rx, float *rz) {
    float dx = wx - camx, dz = wz - camz;
    *rz = dx * sy + dz * cyw;
    *rx = dx * cyw - dz * sy;
}

static float norm(int v) {
    float f = (v - 128) / 128.0f;
    return fabsf(f) < 0.18f ? 0.0f : f;
}

static void spawn_wave(void) {
    int n = 3 + wave * 2;
    if (n > MAX_EN) n = MAX_EN;
    for (int i = 0; i < MAX_EN; i++) en[i].alive = 0;
    for (int i = 0; i < n; i++) {
        float a = frand() * 6.2831f, r = 28.0f + frand() * 12.0f;
        en[i].x = px + sinf(a) * r; en[i].z = pz + cosf(a) * r;
        if (en[i].x > ARENA) en[i].x = ARENA;
        if (en[i].x < -ARENA) en[i].x = -ARENA;
        if (en[i].z > ARENA) en[i].z = ARENA;
        if (en[i].z < -ARENA) en[i].z = -ARENA;
        en[i].hp = 6.0f; en[i].hit = 0; en[i].cd = 60; en[i].alive = 1;
    }
}

static void init_world(void) {
    for (int i = 0; i < N_RUIN; i++) {
        ruins[i].x = (frand() * 2 - 1) * (ARENA + 25);
        ruins[i].z = (frand() * 2 - 1) * (ARENA + 25);
        ruins[i].w = 2.5f + frand() * 4.0f;
        ruins[i].h = 3.0f + frand() * 9.0f;
        ruins[i].shade = (int)(frand() * 40);
    }
    for (int i = 0; i < N_PLANT; i++) {
        plants[i].x = (frand() * 2 - 1) * (ARENA + 25);
        plants[i].z = (frand() * 2 - 1) * (ARENA + 25);
        plants[i].h = 1.5f + frand() * 4.5f;
    }
}

static void new_game(void) {
    px = 0; pz = 0; yaw = 0; php = 100; atk = 0; dodge = 0; dodgecd = 0;
    invuln = 0; score = 0; wave = 1; state = S_PLAY;
    spawn_wave();
}

static void update(SceCtrlData *pad, unsigned int pressed) {
    float fx = sinf(yaw), fz = cosf(yaw), rx = cyw, rzv = -sy;
    yaw += norm(pad->rx) * 0.045f;

    float f = -norm(pad->ly), s = norm(pad->lx);
    float spd = 0.13f;
    px += (fx * f + rx * s) * spd;
    pz += (fz * f + rzv * s) * spd;

    if ((pressed & SCE_CTRL_SQUARE) && dodgecd == 0) {
        dodge = 12; dodgecd = 45; invuln = 20;
        float mx = fx * f + rx * s, mz = fz * f + rzv * s;
        if (fabsf(mx) + fabsf(mz) < 0.05f) { mx = fx; mz = fz; }
        float l = sqrtf(mx * mx + mz * mz);
        dvx = mx / l * 0.45f; dvz = mz / l * 0.45f;
    }
    if (dodge > 0) { px += dvx; pz += dvz; dodge--; }
    if (dodgecd > 0) dodgecd--;
    if (invuln > 0) invuln--;

    if (px > ARENA) px = ARENA;
    if (px < -ARENA) px = -ARENA;
    if (pz > ARENA) pz = ARENA;
    if (pz < -ARENA) pz = -ARENA;

    if ((pressed & SCE_CTRL_CROSS) && atk == 0) atk = 18;
    if (atk > 0) {
        if (atk == 10) {
            for (int i = 0; i < MAX_EN; i++) if (en[i].alive) {
                float dx = en[i].x - px, dz = en[i].z - pz;
                float d = sqrtf(dx * dx + dz * dz);
                if (d < 3.6f && d > 0.001f && (dx * fx + dz * fz) / d > 0.2f) {
                    en[i].hp -= 3.0f; en[i].hit = 8;
                    en[i].x += dx / d * 1.6f; en[i].z += dz / d * 1.6f;
                    if (en[i].hp <= 0) { en[i].alive = 0; score += 10; }
                }
            }
        }
        atk--;
    }

    int alive = 0;
    for (int i = 0; i < MAX_EN; i++) if (en[i].alive) {
        alive++;
        float dx = px - en[i].x, dz = pz - en[i].z;
        float d = sqrtf(dx * dx + dz * dz);
        float es = 0.045f + wave * 0.004f;
        if (es > 0.11f) es = 0.11f;
        if (d > 1.5f) { en[i].x += dx / d * es; en[i].z += dz / d * es; }
        if (en[i].hit > 0) en[i].hit--;
        if (en[i].cd > 0) en[i].cd--;
        if (d < 1.9f && en[i].cd == 0) {
            en[i].cd = 70;
            if (invuln == 0) { php -= 9.0f; invuln = 25; }
        }
    }
    if (alive == 0) { wave++; php += 15; if (php > 100) php = 100; spawn_wave(); }
    if (php <= 0) { php = 0; state = S_DEAD; }
}

static int cmp(const void *a, const void *b) {
    float d = ((const Item *)b)->rz - ((const Item *)a)->rz;
    return d > 0 ? 1 : (d < 0 ? -1 : 0);
}

static void draw_world(vita2d_pgf *pgf) {
    // ciel crepusculaire
    for (int i = 0; i < 8; i++)
        vita2d_draw_rectangle(0, i * (HORIZON / 8), SW, HORIZON / 8 + 1,
                              RGBA8(25 + i * 18, 20 + i * 12, 50 + i * 6, 255));
    // sol envahi par la vegetation, bandes ancrees dans le monde
    vita2d_draw_rectangle(0, HORIZON, SW, SH - HORIZON, RGBA8(40, 62, 38, 255));
    float f0 = camx * sy + camz * cyw;
    int k = (int)floorf((f0 + 0.6f) / 3.0f) + 1;
    for (int n = 0; n < 22; n++, k++) {
        float rzn = k * 3.0f - f0, rzf = (k + 1) * 3.0f - f0;
        float yn = HORIZON + CAM_H * FOCAL / rzn, yf = HORIZON + CAM_H * FOCAL / rzf;
        if (yn > SH) yn = SH;
        if (yn > yf && (k & 1))
            vita2d_draw_rectangle(0, yf, SW, yn - yf, RGBA8(52, 78, 46, 255));
    }

    Item items[N_RUIN + N_PLANT + MAX_EN + 1];
    int n = 0;
    for (int i = 0; i < N_RUIN; i++) {
        float rx, rz; project(ruins[i].x, ruins[i].z, &rx, &rz);
        if (rz > 1.0f && rz < 90) { items[n].rz = rz; items[n].sx = SW / 2 + rx / rz * FOCAL; items[n].type = T_RUIN; items[n++].idx = i; }
    }
    for (int i = 0; i < N_PLANT; i++) {
        float rx, rz; project(plants[i].x, plants[i].z, &rx, &rz);
        if (rz > 1.0f && rz < 90) { items[n].rz = rz; items[n].sx = SW / 2 + rx / rz * FOCAL; items[n].type = T_PLANT; items[n++].idx = i; }
    }
    for (int i = 0; i < MAX_EN; i++) if (en[i].alive) {
        float rx, rz; project(en[i].x, en[i].z, &rx, &rz);
        if (rz > 0.8f) { items[n].rz = rz; items[n].sx = SW / 2 + rx / rz * FOCAL; items[n].type = T_ENEMY; items[n++].idx = i; }
    }
    items[n].rz = CAM_DIST; items[n].sx = SW / 2; items[n].type = T_PLAYER; items[n++].idx = 0;
    qsort(items, n, sizeof(Item), cmp);

    for (int i = 0; i < n; i++) {
        Item *it = &items[i];
        float rz = it->rz, sx = it->sx;
        float yb = HORIZON + CAM_H * FOCAL / rz;
        float fog = rz > 40 ? (rz - 40) / 50.0f : 0; if (fog > 0.8f) fog = 0.8f;
        if (it->type == T_RUIN) {
            Ruin *r = &ruins[it->idx];
            float hw = r->w * 0.5f / rz * FOCAL, yt = HORIZON + (CAM_H - r->h) / rz * FOCAL;
            int g = 70 + r->shade; g = (int)(g * (1 - fog) + 60 * fog);
            vita2d_draw_rectangle(sx - hw, yt, hw * 2, yb - yt, RGBA8(g, g - 5, g + 5, 255));
            for (int w = 1; w < (int)(r->h / 2.5f); w++)
                vita2d_draw_rectangle(sx - hw * 0.5f, yt + w * 2.5f / rz * FOCAL, hw * 0.35f, 0.9f / rz * FOCAL, RGBA8(20, 20, 28, 255));
        } else if (it->type == T_PLANT) {
            Plant *p = &plants[it->idx];
            float hw = 0.5f / rz * FOCAL, yt = HORIZON + (CAM_H - p->h) / rz * FOCAL;
            vita2d_draw_rectangle(sx - hw * 0.2f, yt, hw * 0.4f, yb - yt, RGBA8(70, 50, 35, 255));
            vita2d_draw_fill_circle(sx, yt, hw * 2.2f, RGBA8(30, (int)(110 * (1 - fog) + 50 * fog), 55, 255));
        } else if (it->type == T_ENEMY) {
            Enemy *e = &en[it->idx];
            float hw = 0.7f / rz * FOCAL, yt = HORIZON + (CAM_H - 1.7f) / rz * FOCAL;
            float cy = (yt + yb) * 0.5f;
            unsigned int col = e->hit > 0 ? RGBA8(255, 255, 255, 255) : RGBA8(110, 25, 70, 255);
            vita2d_draw_fill_circle(sx, cy, hw, col);
            vita2d_draw_fill_circle(sx - hw * 0.35f, cy - hw * 0.2f, hw * 0.16f, RGBA8(255, 220, 40, 255));
            vita2d_draw_fill_circle(sx + hw * 0.35f, cy - hw * 0.2f, hw * 0.16f, RGBA8(255, 220, 40, 255));
            vita2d_draw_rectangle(sx - hw, yt - 8, hw * 2, 4, RGBA8(60, 0, 0, 255));
            vita2d_draw_rectangle(sx - hw, yt - 8, hw * 2 * (e->hp / 6.0f), 4, RGBA8(220, 40, 40, 255));
        } else {
            // Matt vu de dos
            float hw = 0.45f / rz * FOCAL, yt = HORIZON + (CAM_H - 1.7f) / rz * FOCAL;
            float body = yt + (yb - yt) * 0.28f;
            unsigned int jacket = (invuln > 0 && (invuln & 2)) ? RGBA8(255, 255, 255, 255) : RGBA8(40, 90, 170, 255);
            vita2d_draw_rectangle(sx - hw, body, hw * 2, (yb - body) * 0.62f, jacket);
            vita2d_draw_rectangle(sx - hw * 0.8f, body + (yb - body) * 0.62f, hw * 0.7f, (yb - body) * 0.38f, RGBA8(40, 40, 55, 255));
            vita2d_draw_rectangle(sx + hw * 0.1f, body + (yb - body) * 0.62f, hw * 0.7f, (yb - body) * 0.38f, RGBA8(40, 40, 55, 255));
            vita2d_draw_fill_circle(sx, yt + (yb - yt) * 0.14f, hw * 0.75f, RGBA8(70, 45, 30, 255));
            // arme (barre metallique) : balayage pendant l'attaque
            float t = atk > 0 ? (18 - atk) / 18.0f : 0.0f;
            float ex = sx + hw + (atk > 0 ? (t * 2 - 1) * hw * 7 : hw * 0.8f);
            float ey = body + (atk > 0 ? -hw * 5 * sinf(t * 3.14f) : hw * 1.5f);
            for (int w = -1; w <= 1; w++)
                vita2d_draw_line(sx + hw * 0.9f + w, body + hw, ex + w, ey, RGBA8(200, 200, 215, 255));
        }
    }
    (void)pgf;
}

static void draw_hud(vita2d_pgf *pgf) {
    char b[64];
    vita2d_draw_rectangle(20, 20, 204, 18, RGBA8(0, 0, 0, 180));
    vita2d_draw_rectangle(22, 22, 2 * php, 14, RGBA8(200, 40, 40, 255));
    snprintf(b, sizeof b, "Vague %d    Score %d", wave, score);
    vita2d_pgf_draw_text(pgf, 20, 62, RGBA8(255, 255, 255, 255), 1.0f, b);
}

int main(void) {
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    vita2d_init();
    vita2d_set_clear_color(RGBA8(0, 0, 0, 255));
    vita2d_pgf *pgf = vita2d_load_default_pgf();
    init_world();

    unsigned int prev = 0;
    for (;;) {
        SceCtrlData pad;
        sceCtrlPeekBufferPositive(0, &pad, 1);
        unsigned int pressed = pad.buttons & ~prev;
        prev = pad.buttons;
        if ((pad.buttons & SCE_CTRL_SELECT) && (pad.buttons & SCE_CTRL_START)) break;

        sy = sinf(yaw); cyw = cosf(yaw);
        if (state == S_PLAY) update(&pad, pressed);
        else if (pressed & SCE_CTRL_START) new_game();

        sy = sinf(yaw); cyw = cosf(yaw);
        camx = px - sy * CAM_DIST; camz = pz - cyw * CAM_DIST;

        vita2d_start_drawing();
        vita2d_clear_screen();
        draw_world(pgf);
        if (state == S_PLAY) draw_hud(pgf);
        else if (state == S_TITLE) {
            vita2d_pgf_draw_text(pgf, 250, 150, RGBA8(255, 200, 80, 255), 2.0f, "AUTRE-MONDE : L'ALLIANCE");
            vita2d_pgf_draw_text(pgf, 330, 230, RGBA8(255, 255, 255, 255), 1.2f, "Appuie sur START");
            vita2d_pgf_draw_text(pgf, 200, 300, RGBA8(210, 210, 210, 255), 1.0f, "Stick G: bouger   Stick D: camera   CROIX: frapper   CARRE: esquive");
        } else {
            char b[48]; snprintf(b, sizeof b, "Tu es tombe... Score %d  (vague %d)", score, wave);
            vita2d_pgf_draw_text(pgf, 260, 200, RGBA8(230, 70, 70, 255), 1.5f, b);
            vita2d_pgf_draw_text(pgf, 330, 260, RGBA8(255, 255, 255, 255), 1.2f, "START pour rejouer");
        }
        vita2d_end_drawing();
        vita2d_swap_buffers();
    }
    vita2d_fini();
    vita2d_free_pgf(pgf);
    sceKernelExitProcess(0);
    return 0;
}
