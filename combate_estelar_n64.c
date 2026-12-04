cat << 'EOF' > combate_estelar_n64.c
#include <libdragon.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <stdbool.h>

#define SCREEN_W      320
#define SCREEN_H      240
#define MAX_ENEMIES   14
#define MAX_LASERS    40
#define MAX_STARS     140
#define DEG2RAD(a)    ((a) * 0.0174532925f)

typedef struct { float x, y, z; } Vec3;
typedef struct { int x, y; float z; bool visible; } ScreenPt;
typedef struct { Vec3 pos; Vec3 vel; float life; bool is_player; bool active; } Laser;
typedef struct { Vec3 pos; float yaw; float pitch; int hp; int variant; float fire_timer; float wobble; bool active; } Enemy;

static Vec3 player_pos = {0.0f, 0.0f, 0.0f};
static float player_yaw = 0.0f;
static float player_pitch = 0.0f;
static float player_roll = 0.0f;
static float player_speed = 45.0f;
static int   player_hull = 100;
static int   player_score = 0;
static int   current_wave = 1;
static bool  s_foil_open = true;
static float s_foil_angle = 16.0f;
static float fire_cooldown = 0.0f;
static bool  game_over = false;

static float cam_look_yaw = 0.0f;
static float cam_look_pitch = 0.0f;
static bool  first_person_view = false;

static Enemy enemies[MAX_ENEMIES];
static Laser lasers[MAX_LASERS];
static Vec3  stars[MAX_STARS];

static uint32_t tex_player[32 * 32];
static uint32_t tex_enemy1[32 * 32];
static uint32_t tex_enemy2[32 * 32];
static uint32_t tex_earth[64 * 32];

static void generate_textures(void) {
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            uint8_t r = 71, g = 101, b = 138;
            if ((x >= 2 && x <= 13 && y >= 2 && y <= 13) ||
                (x >= 18 && x <= 29 && y >= 2 && y <= 13) ||
                (x >= 2 && x <= 13 && y >= 18 && y <= 29) ||
                (x >= 18 && x <= 29 && y >= 18 && y <= 29)) {
                r = 98; g = 131; b = 171;
            }
            if (x == 1 || x == 14 || x == 17 || x == 30 ||
                y == 1 || y == 14 || y == 17 || y == 30) {
                r = 30; g = 41; b = 59;
            }
            if (y >= 14 && y <= 16 && ((x >= 4 && x <= 9) || (x >= 22 && x <= 27))) {
                r = 249; g = 115; b = 22;
            }
            tex_player[y * 32 + x] = graphics_make_color(r, g, b, 255);
        }
    }

    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            uint8_t r = 77, g = 93, b = 66;
            if (x < 8 || x >= 24) { r = 92; g = 60; b = 88; }
            if (y >= 13 && y <= 16 && ((x >= 10 && x <= 13) || (x >= 18 && x <= 21))) {
                r = 239; g = 68; b = 68;
            }
            tex_enemy1[y * 32 + x] = graphics_make_color(r, g, b, 255);
        }
    }

    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            uint8_t r = 38, g = 38, b = 42;
            if (x >= 13 && x <= 18 && y >= 7 && y <= 24) { r = 74; g = 222; b = 128; }
            if ((x >= 7 && x <= 8 && y >= 11 && y <= 20) ||
                (x >= 23 && x <= 24 && y >= 11 && y <= 20)) {
                r = 168; g = 85; b = 247;
            }
            tex_enemy2[y * 32 + x] = graphics_make_color(r, g, b, 255);
        }
    }

    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 64; x++) {
            uint8_t r = 12, g = 59, b = 142;
            if (y >= 7 && y <= 24) { r = 29; g = 91; b = 191; }
            if (y >= 1 && y <= 5 && x >= 22 && x <= 28) { r = 248; g = 250; b = 252; }
            float dx_na = (x - 15.0f) / 5.5f, dy_na = (y - 11.0f) / 3.8f;
            float dx_sa = (x - 20.0f) / 4.2f, dy_sa = (y - 21.0f) / 6.2f;
            if (dx_na * dx_na + dy_na * dy_na < 1.0f || dx_sa * dx_sa + dy_sa * dy_sa < 1.0f) {
                r = 45; g = 122; b = 54;
            }
            float dx_eu = (x - 37.0f) / 6.5f, dy_eu = (y - 9.0f) / 3.2f;
            float dx_af = (x - 38.0f) / 5.5f, dy_af = (y - 19.0f) / 6.5f;
            float dx_as = (x - 51.0f) / 7.0f, dy_as = (y - 11.0f) / 4.0f;
            if (dx_eu * dx_eu + dy_eu * dy_eu < 1.0f ||
                dx_af * dx_af + dy_af * dy_af < 1.0f ||
                dx_as * dx_as + dy_as * dy_as < 1.0f) {
                r = 60; g = 138; b = 62;
            }
            float dx_sah = (x - 37.0f) / 4.8f, dy_sah = (y - 15.0f) / 2.2f;
            if (dx_sah * dx_sah + dy_sah * dy_sah < 1.0f) {
                r = 212; g = 180; b = 117;
            }
            if (y >= 29) { r = 241; g = 245; b = 249; }
            if ((y == 7 && x >= 6 && x <= 19) ||
                (y == 13 && x >= 24 && x <= 41) ||
                (y == 24 && x >= 10 && x <= 33)) {
                r = (uint8_t)((r + 255) / 2);
                g = (uint8_t)((g + 255) / 2);
                b = (uint8_t)((b + 255) / 2);
            }
            tex_earth[y * 64 + x] = graphics_make_color(r, g, b, 255);
        }
    }
}

static Vec3 get_forward(float pitch_deg, float yaw_deg) {
    float p = DEG2RAD(pitch_deg);
    float y = DEG2RAD(yaw_deg);
    Vec3 f = { -sinf(y) * cosf(p), sinf(p), -cosf(y) * cosf(p) };
    return f;
}

static ScreenPt project_3d(Vec3 world, Vec3 cam_pos, float cam_yaw, float cam_pitch) {
    ScreenPt out = {0, 0, 0.0f, false};
    float dx = world.x - cam_pos.x;
    float dy = world.y - cam_pos.y;
    float dz = world.z - cam_pos.z;

    float cy = cosf(DEG2RAD(-cam_yaw));
    float sy = sinf(DEG2RAD(-cam_yaw));
    float x1 = dx * cy - dz * sy;
    float z1 = dx * sy + dz * cy;

    float cp = cosf(DEG2RAD(-cam_pitch));
    float sp = sinf(DEG2RAD(-cam_pitch));
    float y2 = dy * cp - z1 * sp;
    float z2 = dy * sp + z1 * cp;

    float depth = -z2;
    if (depth < 1.0f || depth > 2200.0f) return out;

    const float fov = 240.0f;
    out.x = (int)(SCREEN_W * 0.5f + (x1 / depth) * fov);
    out.y = (int)(SCREEN_H * 0.5f - (y2 / depth) * fov);
    out.z = depth;
    out.visible = (out.x >= -160 && out.x <= SCREEN_W + 160 && out.y >= -140 && out.y <= SCREEN_H + 140);
    return out;
}

static void fill_tri(display_context_t disp, int x0, int y0, int x1, int y1, int x2, int y2, uint32_t col) {
    if (y0 > y1) { int tx = x0, ty = y0; x0 = x1; y0 = y1; x1 = tx; y1 = ty; }
    if (y1 > y2) { int tx = x1, ty = y1; x1 = x2; y1 = y2; x2 = tx; y2 = ty; }
    if (y0 > y1) { int tx = x0, ty = y0; x0 = x1; y0 = y1; x1 = tx; y1 = ty; }
    if (y2 == y0) return;

    for (int y = y0; y <= y2; y++) {
        if (y < 0 || y >= SCREEN_H) continue;
        bool second_half = (y > y1) || (y1 == y0);
        int seg_h = second_half ? (y2 - y1) : (y1 - y0);
        if (seg_h == 0) continue;
        float alpha = (float)(y - y0) / (float)(y2 - y0);
        float beta  = (float)(y - (second_half ? y1 : y0)) / (float)seg_h;
        int ax = x0 + (int)((x2 - x0) * alpha);
        int bx = second_half ? (x1 + (int)((x2 - x1) * beta)) : (x0 + (int)((x1 - x0) * beta));
        if (ax > bx) { int t = ax; ax = bx; bx = t; }
        if (ax < 0) ax = 0;
        if (bx >= SCREEN_W) bx = SCREEN_W - 1;
        if (bx >= ax) {
            graphics_draw_line(disp, ax, y, bx, y, col);
        }
    }
}

static void draw_textured_planet(display_context_t disp, int cx, int cy, int rad, float rot) {
    if (rad < 4) return;
    int r2 = rad * rad;
    int y_start = (cy - rad < 0) ? 0 : (cy - rad);
    int y_end   = (cy + rad >= SCREEN_H) ? SCREEN_H - 1 : (cy + rad);

    for (int py = y_start; py <= y_end; py++) {
        int dy = py - cy;
        int span = (int)sqrtf((float)(r2 - dy * dy));
        int x_start = (cx - span < 0) ? 0 : (cx - span);
        int x_end   = (cx + span >= SCREEN_W) ? SCREEN_W - 1 : (cx + span);
        int v = ((dy + rad) * 31) / (rad * 2 + 1);
        if (v < 0) v = 0;
        if (v > 31) v = 31;

        for (int px = x_start; px <= x_end; px += 2) {
            int dx = px - cx;
            float nx = (float)dx / (float)rad;
            int u = ((int)((nx * 0.5f + 0.5f + rot) * 64.0f)) & 63;
            uint32_t col = tex_earth[v * 64 + u];
            graphics_draw_pixel(disp, px, py, col);
            if (px + 1 <= x_end) graphics_draw_pixel(disp, px + 1, py, col);
        }
    }
}

static void draw_xwing_3d(display_context_t disp, Vec3 cam_pos, float cam_yaw, float cam_pitch, bool boost) {
    Vec3 nose_w = {
        player_pos.x - sinf(DEG2RAD(player_yaw)) * 3.8f,
        player_pos.y + sinf(DEG2RAD(player_pitch)) * 3.8f,
        player_pos.z - cosf(DEG2RAD(player_yaw)) * 3.8f
    };
    Vec3 tail_w = {
        player_pos.x + sinf(DEG2RAD(player_yaw)) * 2.2f,
        player_pos.y - sinf(DEG2RAD(player_pitch)) * 2.2f,
        player_pos.z + cosf(DEG2RAD(player_yaw)) * 2.2f
    };

    ScreenPt p_nose = project_3d(nose_w, cam_pos, cam_yaw, cam_pitch);
    ScreenPt p_tail = project_3d(tail_w, cam_pos, cam_yaw, cam_pitch);
    if (!p_nose.visible || !p_tail.visible) return;

    float spread = (s_foil_open ? 28.0f : 12.0f);
    float bank = DEG2RAD(player_roll);
    int wx = (int)(cosf(bank) * 34.0f);
    int wy = (int)(sinf(bank) * 34.0f);
    int sy = (int)(cosf(bank) * spread * 0.45f);

    uint32_t hull_col = tex_player[4 * 32 + 4];
    uint32_t dark_col = tex_player[1 * 32 + 1];
    uint32_t orange_col = tex_player[15 * 32 + 6];
    uint32_t canopy_col = graphics_make_color(14, 165, 233, 255);
    uint32_t flame_col = boost ? graphics_make_color(255, 220, 80, 255) : graphics_make_color(255, 95, 20, 255);

    fill_tri(disp, p_tail.x, p_tail.y, p_tail.x - wx, p_tail.y - wy - sy, p_nose.x, p_nose.y, dark_col);
    fill_tri(disp, p_tail.x, p_tail.y, p_tail.x + wx, p_tail.y + wy - sy, p_nose.x, p_nose.y, dark_col);
    fill_tri(disp, p_tail.x, p_tail.y, p_tail.x - wx, p_tail.y - wy + sy, p_nose.x, p_nose.y, hull_col);
    fill_tri(disp, p_tail.x, p_tail.y, p_tail.x + wx, p_tail.y + wy + sy, p_nose.x, p_nose.y, hull_col);

    fill_tri(disp, p_nose.x, p_nose.y, p_tail.x - 10, p_tail.y + 4, p_tail.x + 10, p_tail.y + 4, hull_col);
    fill_tri(disp, p_nose.x, p_nose.y, p_tail.x - 5, p_tail.y - 6, p_tail.x + 5, p_tail.y - 6, canopy_col);
    graphics_draw_line(disp, p_nose.x, p_nose.y, p_tail.x, p_tail.y - 4, orange_col);

    int fl_len = boost ? 12 : 6;
    fill_tri(disp, p_tail.x - 9, p_tail.y - 3, p_tail.x - 4, p_tail.y - 3, p_tail.x - 6, p_tail.y + fl_len, flame_col);
    fill_tri(disp, p_tail.x + 4, p_tail.y - 3, p_tail.x + 9, p_tail.y - 3, p_tail.x + 6, p_tail.y + fl_len, flame_col);
}

static void draw_cockpit_hud(display_context_t disp, float sx, float sy) {
    uint32_t dash_col = tex_player[4 * 32 + 4];
    uint32_t frame_col = tex_player[1 * 32 + 1];
    uint32_t orange_col = tex_player[15 * 32 + 6];
    uint32_t radar_col = graphics_make_color(2, 132, 199, 255);
    uint32_t ret_col = graphics_make_color(56, 189, 248, 255);

    graphics_draw_line(disp, 0, 200, 62, 0, frame_col);
    graphics_draw_line(disp, 1, 200, 63, 0, frame_col);
    graphics_draw_line(disp, SCREEN_W - 1, 200, SCREEN_W - 63, 0, frame_col);
    graphics_draw_line(disp, SCREEN_W - 2, 200, SCREEN_W - 64, 0, frame_col);

    fill_tri(disp, 160, 128, 132, 185, 188, 185, dash_col);
    graphics_draw_line(disp, 160, 128, 160, 185, orange_col);

    graphics_draw_box(disp, 0, 182, SCREEN_W, 58, frame_col);
    graphics_draw_box(disp, 20, 186, SCREEN_W - 40, 50, dash_col);

    graphics_draw_box(disp, 126, 190, 68, 36, radar_col);
    graphics_draw_pixel(disp, 160, 208, graphics_make_color(255, 255, 255, 255));

    int stick_x = 160 + (int)(sx * 24.0f);
    int stick_y = 216 - (int)(sy * 14.0f);
    graphics_draw_line(disp, 160, 239, stick_x, stick_y, frame_col);
    graphics_draw_box(disp, stick_x - 4, stick_y - 4, 9, 8, orange_col);

    graphics_draw_line(disp, 146, 120, 154, 120, ret_col);
    graphics_draw_line(disp, 166, 120, 174, 120, ret_col);
    graphics_draw_line(disp, 160, 108, 160, 114, ret_col);
    graphics_draw_line(disp, 160, 126, 160, 132, ret_col);
}

static void draw_enemy_3d(display_context_t disp, const Enemy *e, Vec3 cam_pos, float cam_yaw, float cam_pitch) {
    ScreenPt p = project_3d(e->pos, cam_pos, cam_yaw, cam_pitch);
    if (!p.visible) return;

    int sz = (int)(360.0f / p.z);
    if (sz < 2) sz = 2;
    if (sz > 42) sz = 42;

    const uint32_t *tex = (e->variant % 2 == 1) ? tex_enemy2 : tex_enemy1;
    uint32_t wing_col = tex[2 * 32 + 2];
    uint32_t pod_col  = tex[15 * 32 + 15];
    uint32_t core_col = (e->variant % 2 == 1)
        ? graphics_make_color(74, 222, 128, 255)
        : graphics_make_color(239, 68, 68, 255);

    graphics_draw_box(disp, p.x - sz - 2, p.y - sz, 3, sz * 2, wing_col);
    graphics_draw_box(disp, p.x + sz,     p.y - sz, 3, sz * 2, wing_col);
    graphics_draw_line(disp, p.x - sz, p.y, p.x + sz, p.y, wing_col);

    int pod_r = sz / 2 + 2;
    graphics_draw_box(disp, p.x - pod_r, p.y - pod_r, pod_r * 2, pod_r * 2, pod_col);
    graphics_draw_box(disp, p.x - pod_r / 2, p.y - pod_r / 2, pod_r, pod_r, core_col);
}

static void spawn_wave(int wave) {
    int count = 2 + wave * 2;
    if (count > MAX_ENEMIES) count = MAX_ENEMIES;
    for (int i = 0; i < MAX_ENEMIES; i++) enemies[i].active = false;

    for (int i = 0; i < count; i++) {
        float ang = ((float)i / (float)count) * 6.28318f;
        float dist = 90.0f + (float)(rand() % 65);
        enemies[i].pos.x = player_pos.x + cosf(ang) * dist;
        enemies[i].pos.y = player_pos.y + (float)((rand() % 44) - 22);
        enemies[i].pos.z = player_pos.z - 150.0f - (float)(rand() % 90);
        enemies[i].hp = 30 + wave * 10;
        enemies[i].variant = i;
        enemies[i].fire_timer = 1.4f + (float)(rand() % 15) * 0.1f;
        enemies[i].wobble = (float)(rand() % 628) * 0.01f;
        enemies[i].active = true;
    }
}

static void fire_laser(Vec3 origin, Vec3 dir, bool is_player) {
    for (int i = 0; i < MAX_LASERS; i++) {
        if (!lasers[i].active) {
            float spd = is_player ? 240.0f : 145.0f;
            lasers[i].pos = origin;
            lasers[i].vel.x = dir.x * spd;
            lasers[i].vel.y = dir.y * spd;
            lasers[i].vel.z = dir.z * spd;
            lasers[i].life = 2.0f;
            lasers[i].is_player = is_player;
            lasers[i].active = true;
            break;
        }
    }
}

static void reset_game(void) {
    player_pos = (Vec3){0.0f, 0.0f, 0.0f};
    player_yaw = 0.0f;
    player_pitch = 0.0f;
    player_roll = 0.0f;
    player_hull = 100;
    player_score = 0;
    current_wave = 1;
    first_person_view = false;
    cam_look_yaw = 0.0f;
    cam_look_pitch = 0.0f;
    game_over = false;
    for (int i = 0; i < MAX_LASERS; i++) lasers[i].active = false;
    spawn_wave(1);
}

int main(void) {
    display_init(RESOLUTION_320x240, DEPTH_32_BPP, 2, GAMMA_NONE, ANTIALIAS_RESAMPLE);
    controller_init();
    generate_textures();

    for (int i = 0; i < MAX_STARS; i++) {
        stars[i].x = (float)((rand() % 340) - 170);
        stars[i].y = (float)((rand() % 340) - 170);
        stars[i].z = (float)((rand() % 340) - 170);
    }

    float earth_rot = 0.0f;
    reset_game();
    const float dt = 1.0f / 30.0f;

    while (1) {
        controller_scan();
        struct controller_data down = get_keys_down();
        struct controller_data held = get_keys_held();
        struct SI_condat p = down.c[0];
        struct SI_condat h = held.c[0];

        if (p.start && game_over) reset_game();
        if (p.C_up) {
            first_person_view = !first_person_view;
            cam_look_yaw = 0.0f;
            cam_look_pitch = 0.0f;
        }
        if (p.R) s_foil_open = !s_foil_open;

        float target_look_yaw = (h.C_left ? 45.0f : 0.0f) - (h.C_right ? 45.0f : 0.0f);
        float target_look_pitch = (h.C_down ? -25.0f : 0.0f);
        cam_look_yaw += (target_look_yaw - cam_look_yaw) * 0.2f;
        cam_look_pitch += (target_look_pitch - cam_look_pitch) * 0.2f;

        float sx = (float)h.x / 85.0f;
        float sy = (float)h.y / 85.0f;
        if (fabsf(sx) < 0.08f) sx = 0.0f;
        if (fabsf(sy) < 0.08f) sy = 0.0f;
        bool boost_active = (h.B || h.Z);

        if (!game_over) {
            player_yaw   -= sx * 90.0f * dt;
            player_pitch += sy * 75.0f * dt;
            if (player_pitch > 68.0f)  player_pitch = 68.0f;
            if (player_pitch < -68.0f) player_pitch = -68.0f;

            float roll_btn = (h.L ? 45.0f : 0.0f);
            player_roll += ((-sx * 32.0f + roll_btn) - player_roll) * 0.2f;

            float target_speed = boost_active ? 88.0f : 44.0f;
            player_speed += (target_speed - player_speed) * 0.15f;

            float target_wing = s_foil_open ? 16.0f : 1.0f;
            s_foil_angle += (target_wing - s_foil_angle) * 0.2f;

            Vec3 fwd = get_forward(player_pitch, player_yaw);
            player_pos.x += fwd.x * player_speed * dt;
            player_pos.y += fwd.y * player_speed * dt;
            player_pos.z += fwd.z * player_speed * dt;

            if (fire_cooldown > 0.0f) fire_cooldown -= dt;
            if (h.A && fire_cooldown <= 0.0f) {
                fire_cooldown = s_foil_open ? 0.16f : 0.28f;
                Vec3 muzzle = {
                    player_pos.x + fwd.x * 3.0f,
                    player_pos.y + fwd.y * 3.0f,
                    player_pos.z + fwd.z * 3.0f
                };
                fire_laser(muzzle, fwd, true);
            }

            for (int i = 0; i < MAX_LASERS; i++) {
                if (!lasers[i].active) continue;
                lasers[i].life -= dt;
                lasers[i].pos.x += lasers[i].vel.x * dt;
                lasers[i].pos.y += lasers[i].vel.y * dt;
                lasers[i].pos.z += lasers[i].vel.z * dt;
                if (lasers[i].life <= 0.0f) { lasers[i].active = false; continue; }

                if (lasers[i].is_player) {
                    for (int j = 0; j < MAX_ENEMIES; j++) {
                        if (!enemies[j].active) continue;
                        float dx = lasers[i].pos.x - enemies[j].pos.x;
                        float dy = lasers[i].pos.y - enemies[j].pos.y;
                        float dz = lasers[i].pos.z - enemies[j].pos.z;
                        if (dx*dx + dy*dy + dz*dz < 22.0f) {
                            enemies[j].hp -= 20;
                            lasers[i].active = false;
                            if (enemies[j].hp <= 0) {
                                enemies[j].active = false;
                                player_score += 250;
                            }
                            break;
                        }
                    }
                } else {
                    float dx = lasers[i].pos.x - player_pos.x;
                    float dy = lasers[i].pos.y - player_pos.y;
                    float dz = lasers[i].pos.z - player_pos.z;
                    if (dx*dx + dy*dy + dz*dz < 12.0f) {
                        player_hull -= 12;
                        lasers[i].active = false;
                        if (player_hull <= 0) {
                            player_hull = 0;
                            game_over = true;
                        }
                    }
                }
            }

            int alive_count = 0;
            for (int i = 0; i < MAX_ENEMIES; i++) {
                if (!enemies[i].active) continue;
                alive_count++;
                enemies[i].wobble += dt * 2.2f;
                float dx = player_pos.x - enemies[i].pos.x;
                float dy = player_pos.y - enemies[i].pos.y;
                float dz = player_pos.z - enemies[i].pos.z;
                float dist = sqrtf(dx*dx + dy*dy + dz*dz) + 0.001f;
                Vec3 dir = {
                    dx / dist + sinf(enemies[i].wobble) * 0.35f,
                    dy / dist + cosf(enemies[i].wobble * 0.8f) * 0.25f,
                    dz / dist
                };
                float espeed = 26.0f + (float)current_wave * 2.5f;
                enemies[i].pos.x += dir.x * espeed * dt;
                enemies[i].pos.y += dir.y * espeed * dt;
                enemies[i].pos.z += dir.z * espeed * dt;

                enemies[i].fire_timer -= dt;
                if (dist < 220.0f && enemies[i].fire_timer <= 0.0f) {
                    fire_laser(enemies[i].pos, dir, false);
                    enemies[i].fire_timer = 2.0f;
                }
            }
            if (alive_count == 0) {
                current_wave++;
                spawn_wave(current_wave);
            }
        }

        earth_rot += dt * 0.02f;

        display_context_t disp = 0;
        while (!(disp = display_lock()));

        graphics_fill_screen(disp, graphics_make_color(2, 4, 12, 255));

        float cam_yaw   = player_yaw + cam_look_yaw;
        float cam_pitch = player_pitch + cam_look_pitch;
        Vec3 cam_fwd = get_forward(cam_pitch, cam_yaw);
        Vec3 cam_pos = first_person_view
            ? (Vec3){ player_pos.x, player_pos.y + 0.4f, player_pos.z }
            : (Vec3){ player_pos.x - cam_fwd.x * 13.5f, player_pos.y - cam_fwd.y * 13.5f + 3.2f, player_pos.z - cam_fwd.z * 13.5f };

        Vec3 earth_w = { player_pos.x * 0.9f, player_pos.y * 0.9f - 250.0f, player_pos.z * 0.9f - 360.0f };
        ScreenPt pe = project_3d(earth_w, cam_pos, cam_yaw, cam_pitch);
        if (pe.visible) {
            int erad = (int)(54000.0f / pe.z);
            draw_textured_planet(disp, pe.x, pe.y, erad, earth_rot);
        }

        Vec3 moon_w = { player_pos.x * 0.92f + 165.0f, player_pos.y * 0.92f + 85.0f, player_pos.z * 0.92f - 390.0f };
        ScreenPt pm = project_3d(moon_w, cam_pos, cam_yaw, cam_pitch);
        if (pm.visible) {
            int mrad = (int)(7500.0f / pm.z);
            if (mrad > 2) graphics_draw_box(disp, pm.x - mrad, pm.y - mrad, mrad * 2, mrad * 2, graphics_make_color(180, 190, 205, 255));
        }

        uint32_t star_col = graphics_make_color(240, 248, 255, 255);
        for (int i = 0; i < MAX_STARS; i++) {
            Vec3 sw = {
                player_pos.x + fmodf(stars[i].x - player_pos.x + 170.0f, 340.0f) - 170.0f,
                player_pos.y + fmodf(stars[i].y - player_pos.y + 170.0f, 340.0f) - 170.0f,
                player_pos.z + fmodf(stars[i].z - player_pos.z + 170.0f, 340.0f) - 170.0f
            };
            ScreenPt ps = project_3d(sw, cam_pos, cam_yaw, cam_pitch);
            if (ps.visible && ps.x >= 0 && ps.x < SCREEN_W && ps.y >= 0 && ps.y < SCREEN_H) {
                graphics_draw_pixel(disp, ps.x, ps.y, star_col);
            }
        }

        for (int i = 0; i < MAX_ENEMIES; i++) {
            if (enemies[i].active) draw_enemy_3d(disp, &enemies[i], cam_pos, cam_yaw, cam_pitch);
        }

        uint32_t p_laser_col = graphics_make_color(255, 55, 65, 255);
        uint32_t e_laser_col = graphics_make_color(55, 255, 95, 255);
        for (int i = 0; i < MAX_LASERS; i++) {
            if (!lasers[i].active) continue;
            Vec3 tail_l = {
                lasers[i].pos.x - lasers[i].vel.x * 0.018f,
                lasers[i].pos.y - lasers[i].vel.y * 0.018f,
                lasers[i].pos.z - lasers[i].vel.z * 0.018f
            };
            ScreenPt p1 = project_3d(lasers[i].pos, cam_pos, cam_yaw, cam_pitch);
            ScreenPt p2 = project_3d(tail_l, cam_pos, cam_yaw, cam_pitch);
            if (p1.visible && p2.visible) {
                graphics_draw_line(disp, p1.x, p1.y, p2.x, p2.y, lasers[i].is_player ? p_laser_col : e_laser_col);
            }
        }

        if (!game_over) {
            if (first_person_view) {
                draw_cockpit_hud(disp, sx, sy);
            } else {
                draw_xwing_3d(disp, cam_pos, cam_yaw, cam_pitch, boost_active);
            }
        }

        char hud_buf[64];
        sprintf(hud_buf, "ONDA:%02d  PONTOS:%06d", current_wave, player_score);
        graphics_draw_text(disp, 10, 10, hud_buf);

        sprintf(hud_buf, "CASCO:%d%%  CAM:%s", player_hull, first_person_view ? "1a PESSOA" : "3a PESSOA");
        graphics_draw_text(disp, 10, 20, hud_buf);

        if (game_over) {
            graphics_draw_text(disp, 68, 114, "NAVE ABATIDA - APERTE START");
        }

        display_show(disp);
    }

    return 0;
}
EOF
docker run --rm -v "$PWD":/src -w /src anacierdem/libdragon:latest make
