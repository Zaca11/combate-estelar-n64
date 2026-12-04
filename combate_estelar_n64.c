/*
 * COMBATE ESTELAR 64 - Versão Texturizada e Iluminada para Nintendo 64
 * ...
 */

#include <libdragon.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <GL/gl_integration.h>
#include <math.h>
#include <stdlib.h>
#include <stdbool.h>
/*

COMBATE ESTELAR 64 - Versão Texturizada e Iluminada para Nintendo 64

SDK: Libdragon + OpenGL nativo (RCP Hardware)

Controles N64:

Control Stick (Analógico): Pilotar a nave (Pitch / Yaw)

Botão A: Disparar lasers quádruplos

Botão B ou Z: Turbo de impulso

Botão R: Abrir / Fechar asas S-Foil

Botão C-Up: Alternar entre 3ª Pessoa e 1ª Pessoa (Cockpit)

Botões C-Left / C-Right / C-Down: Girar a câmera / olhar pelos lados

Botão START: Reiniciar partida
*/

#include
#include
#include
#include
#include
#include
#include

#define MAX_ENEMIES   16
#define MAX_LASERS    48
#define MAX_STARS     180
#define DEG2RAD(a)    ((a) * 0.0174532925f)

typedef struct {
float x, y, z;
} Vec3;

typedef struct {
Vec3 pos;
Vec3 vel;
float life;
bool is_player;
bool active;
} Laser;

typedef struct {
Vec3 pos;
float yaw;
float pitch;
int hp;
int variant; /* 0 = Nave Inimiga 1 (Verde/Roxo), 1 = Nave Inimiga 2 (Escura/Neon) */
float fire_timer;
float wobble;
bool active;
} Enemy;

/* Estado global do jogo */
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

/* Controle de câmera 1ª / 3ª Pessoa e Botões C */
static float cam_look_yaw = 0.0f;
static float cam_look_pitch = 0.0f;
static bool  first_person_view = false;

static Enemy enemies[MAX_ENEMIES];
static Laser lasers[MAX_LASERS];
static Vec3  stars[MAX_STARS];

/* IDs das Texturas OpenGL armazenadas na TMEM de 4KB do N64 */
static GLuint tex_player_hull = 0;
static GLuint tex_enemy_1     = 0;
static GLuint tex_enemy_2     = 0;
static GLuint tex_earth       = 0;

/* Converte RGB 8-bit para RGBA5551 (formato nativo de 16 bits do Nintendo 64) */
static inline uint16_t rgba5551(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
return ((r >> 3) << 11) | ((g >> 3) << 6) | ((b >> 3) << 1) | (a ? 1 : 0);
}

/* Gera as 4 texturas (32x32 e 64x32 = 2KB/4KB cada) baseadas no sprite sheet */
static void generate_n64_textures(void) {
static uint16_t tex32[32 * 32];
static uint16_t tex_planet[64 * 32];

/* 1. Textura da Nave do Jogador (Azul-Aço, painéis rebitados e detalhes laranja) */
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
        if (x >= 14 && x <= 17 && y >= 6 && y <= 9) {
            r = 239; g = 68; b = 68;
        }
        tex32[y * 32 + x] = rgba5551(r, g, b, 1);
    }
}
glGenTextures(1, &tex_player_hull);
glBindTexture(GL_TEXTURE_2D, tex_player_hull);
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 32, 32, 0, GL_RGBA, GL_UNSIGNED_SHORT_5_5_5_1, tex32);

/* 2. Textura Nave Inimiga 1 (Verde-musgo, bordas roxas, ferrugem e visor vermelho) */
for (int y = 0; y < 32; y++) {
    for (int x = 0; x < 32; x++) {
        uint8_t r = 77, g = 93, b = 66;
        if (x < 8 || x >= 24) {
            r = 92; g = 60; b = 88;
        }
        if ((x >= 10 && x <= 14 && y >= 4 && y <= 9) ||
            (x >= 17 && x <= 22 && y >= 20 && y <= 24)) {
            r = 124; g = 63; b = 44;
        }
        if (y >= 13 && y <= 16 && ((x >= 10 && x <= 13) || (x >= 18 && x <= 21))) {
            r = 239; g = 68; b = 68;
        }
        tex32[y * 32 + x] = rgba5551(r, g, b, 1);
    }
}
glGenTextures(1, &tex_enemy_1);
glBindTexture(GL_TEXTURE_2D, tex_enemy_1);
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 32, 32, 0, GL_RGBA, GL_UNSIGNED_SHORT_5_5_5_1, tex32);

/* 3. Textura Nave Inimiga 2 (Blindagem escura com núcleo verde-néon e roxo) */
for (int y = 0; y < 32; y++) {
    for (int x = 0; x < 32; x++) {
        uint8_t r = 38, g = 38, b = 42;
        if (x == 2 || x == 29 || y == 2 || y == 29) {
            r = 63; g = 63; b = 70;
        }
        if (x >= 13 && x <= 18 && y >= 7 && y <= 24) {
            r = 74; g = 222; b = 128;
        }
        if ((x >= 7 && x <= 8 && y >= 11 && y <= 20) ||
            (x >= 23 && x <= 24 && y >= 11 && y <= 20)) {
            r = 168; g = 85; b = 247;
        }
        tex32[y * 32 + x] = rgba5551(r, g, b, 1);
    }
}
glGenTextures(1, &tex_enemy_2);
glBindTexture(GL_TEXTURE_2D, tex_enemy_2);
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 32, 32, 0, GL_RGBA, GL_UNSIGNED_SHORT_5_5_5_1, tex32);

/* 4. Textura do Planeta Terra (64x32 RGBA16 = 4KB exatos na TMEM) */
for (int y = 0; y < 32; y++) {
    for (int x = 0; x < 64; x++) {
        uint8_t r = 12, g = 59, b = 142; /* Oceano azul-cobalto profundo */
        if (y >= 7 && y <= 24) {
            r = 29; g = 91; b = 191;
        }

        /* Groenlândia branca no topo */
        if (y >= 1 && y <= 5 && x >= 22 && x <= 28) {
            r = 248; g = 250; b = 252;
        }

        /* América do Norte e América do Sul */
        float dx_na = (x - 15.0f) / 5.5f;
        float dy_na = (y - 11.0f) / 3.8f;
        float dx_sa = (x - 20.0f) / 4.2f;
        float dy_sa = (y - 21.0f) / 6.2f;
        if (dx_na * dx_na + dy_na * dy_na < 1.0f || dx_sa * dx_sa + dy_sa * dy_sa < 1.0f) {
            r = 45; g = 122; b = 54;
        }

        /* Europa, África e Ásia */
        float dx_eu = (x - 37.0f) / 6.5f;
        float dy_eu = (y - 9.0f) / 3.2f;
        float dx_af = (x - 38.0f) / 5.5f;
        float dy_af = (y - 19.0f) / 6.5f;
        float dx_as = (x - 51.0f) / 7.0f;
        float dy_as = (y - 11.0f) / 4.0f;
        if (dx_eu * dx_eu + dy_eu * dy_eu < 1.0f ||
            dx_af * dx_af + dy_af * dy_af < 1.0f ||
            dx_as * dx_as + dy_as * dy_as < 1.0f) {
            r = 60; g = 138; b = 62;
        }

        /* Deserto do Saara / Arábia e Austrália em bege dourado */
        float dx_sah = (x - 37.0f) / 4.8f;
        float dy_sah = (y - 15.0f) / 2.2f;
        float dx_au  = (x - 54.0f) / 3.5f;
        float dy_au  = (y - 24.0f) / 2.5f;
        if (dx_sah * dx_sah + dy_sah * dy_sah < 1.0f ||
            dx_au * dx_au + dy_au * dy_au < 1.0f) {
            r = 212; g = 180; b = 117;
        }

        /* Calota Polar Sul */
        if (y >= 29) {
            r = 241; g = 245; b = 249;
        }

        /* Faixas curvas de nuvens brancas */
        if ((y == 7 && x >= 6 && x <= 19) ||
            (y == 13 && x >= 24 && x <= 41) ||
            (y == 24 && x >= 10 && x <= 33) ||
            (y == 18 && x >= 42 && x <= 57)) {
            r = (uint8_t)((r + 255) / 2);
            g = (uint8_t)((g + 255) / 2);
            b = (uint8_t)((b + 255) / 2);
        }

        tex_planet[y * 64 + x] = rgba5551(r, g, b, 1);
    }
}
glGenTextures(1, &tex_earth);
glBindTexture(GL_TEXTURE_2D, tex_earth);
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 32, 0, GL_RGBA, GL_UNSIGNED_SHORT_5_5_5_1, tex_planet);


}

static Vec3 get_forward(float pitch_deg, float yaw_deg) {
float p = DEG2RAD(pitch_deg);
float y = DEG2RAD(yaw_deg);
Vec3 f = {
-sinf(y) * cosf(p),
sinf(p),
-cosf(y) * cosf(p)
};
return f;
}

static void draw_box(float w, float h, float d) {
float hw = w * 0.5f, hh = h * 0.5f, hd = d * 0.5f;
glBegin(GL_QUADS);
/* Frente /
glNormal3f(0, 0, -1);
glTexCoord2f(0, 0); glVertex3f(-hw, -hh, -hd);
glTexCoord2f(1, 0); glVertex3f( hw, -hh, -hd);
glTexCoord2f(1, 1); glVertex3f( hw,  hh, -hd);
glTexCoord2f(0, 1); glVertex3f(-hw,  hh, -hd);
/ Traseira /
glNormal3f(0, 0, 1);
glTexCoord2f(0, 0); glVertex3f( hw, -hh,  hd);
glTexCoord2f(1, 0); glVertex3f(-hw, -hh,  hd);
glTexCoord2f(1, 1); glVertex3f(-hw,  hh,  hd);
glTexCoord2f(0, 1); glVertex3f( hw,  hh,  hd);
/ Topo /
glNormal3f(0, 1, 0);
glTexCoord2f(0, 0); glVertex3f(-hw,  hh, -hd);
glTexCoord2f(1, 0); glVertex3f( hw,  hh, -hd);
glTexCoord2f(1, 1); glVertex3f( hw,  hh,  hd);
glTexCoord2f(0, 1); glVertex3f(-hw,  hh,  hd);
/ Base /
glNormal3f(0, -1, 0);
glTexCoord2f(0, 0); glVertex3f(-hw, -hh,  hd);
glTexCoord2f(1, 0); glVertex3f( hw, -hh,  hd);
glTexCoord2f(1, 1); glVertex3f( hw, -hh, -hd);
glTexCoord2f(0, 1); glVertex3f(-hw, -hh, -hd);
/ Direita /
glNormal3f(1, 0, 0);
glTexCoord2f(0, 0); glVertex3f( hw, -hh, -hd);
glTexCoord2f(1, 0); glVertex3f( hw, -hh,  hd);
glTexCoord2f(1, 1); glVertex3f( hw,  hh,  hd);
glTexCoord2f(0, 1); glVertex3f( hw,  hh, -hd);
/ Esquerda */
glNormal3f(-1, 0, 0);
glTexCoord2f(0, 0); glVertex3f(-hw, -hh,  hd);
glTexCoord2f(1, 0); glVertex3f(-hw, -hh, -hd);
glTexCoord2f(1, 1); glVertex3f(-hw,  hh, -hd);
glTexCoord2f(0, 1); glVertex3f(-hw,  hh,  hd);
glEnd();
}

static void draw_xwing_model(bool boost_active) {
glPushMatrix();
glTranslatef(player_pos.x, player_pos.y, player_pos.z);
glRotatef(player_yaw,   0.0f, 1.0f, 0.0f);
glRotatef(player_pitch, 1.0f, 0.0f, 0.0f);
glRotatef(player_roll,  0.0f, 0.0f, 1.0f);

glEnable(GL_TEXTURE_2D);
glBindTexture(GL_TEXTURE_2D, tex_player_hull);
glColor3f(1.0f, 1.0f, 1.0f);

/* Fuselagem principal e nariz */
glPushMatrix();
glTranslatef(0.0f, 0.0f, 1.0f);
draw_box(1.15f, 0.78f, 2.3f);
glPopMatrix();

glPushMatrix();
glTranslatef(0.0f, -0.05f, -1.6f);
draw_box(0.68f, 0.48f, 3.2f);
glPopMatrix();

/* Estabilizador dorsal laranja */
glDisable(GL_TEXTURE_2D);
glColor3f(0.98f, 0.45f, 0.09f);
glPushMatrix();
glTranslatef(0.0f, 0.62f, 1.4f);
draw_box(0.12f, 0.75f, 1.2f);
glPopMatrix();

/* Cabine do piloto */
glColor3f(0.05f, 0.65f, 0.91f);
glPushMatrix();
glTranslatef(0.0f, 0.46f, 0.1f);
draw_box(0.72f, 0.42f, 1.35f);
glPopMatrix();

/* 4 Asas S-Foil articuladas com chamas de propulsão */
float signs[4][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
for (int i = 0; i < 4; i++) {
    float sx = signs[i][0];
    float sy = signs[i][1];
    glPushMatrix();
    glTranslatef(sx * 0.48f, sy * 0.12f, 1.1f);
    glRotatef(sx * sy * s_foil_angle, 0.0f, 0.0f, 1.0f);

    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, tex_player_hull);
    glColor3f(1.0f, 1.0f, 1.0f);
    glPushMatrix();
    glTranslatef(sx * 1.3f, 0.0f, 0.0f);
    draw_box(2.6f, 0.09f, 1.15f);
    glPopMatrix();

    glDisable(GL_TEXTURE_2D);
    /* Canhão laser na ponta da asa */
    glColor3f(0.15f, 0.18f, 0.24f);
    glPushMatrix();
    glTranslatef(sx * 2.55f, 0.0f, -0.65f);
    draw_box(0.12f, 0.12f, 2.2f);
    glPopMatrix();

    /* Chama pulsante do propulsor */
    glColor3f(1.0f, 0.42f, 0.05f);
    glPushMatrix();
    glTranslatef(sx * 0.45f, sy * 0.12f, boost_active ? 1.15f : 0.85f);
    draw_box(0.24f, 0.24f, boost_active ? 1.25f : 0.65f);
    glPopMatrix();

    glPopMatrix();
}

glPopMatrix();


}

static void draw_cockpit_first_person(float stick_x, float stick_y) {
glPushMatrix();
glTranslatef(player_pos.x, player_pos.y, player_pos.z);
glRotatef(player_yaw,   0.0f, 1.0f, 0.0f);
glRotatef(player_pitch, 1.0f, 0.0f, 0.0f);
glRotatef(player_roll,  0.0f, 0.0f, 1.0f);

/* Painel principal texturizado */
glEnable(GL_TEXTURE_2D);
glBindTexture(GL_TEXTURE_2D, tex_player_hull);
glColor3f(0.75f, 0.80f, 0.88f);
glPushMatrix();
glTranslatef(0.0f, -0.52f, -0.95f);
glRotatef(12.0f, 1.0f, 0.0f, 0.0f);
draw_box(1.5f, 0.45f, 0.55f);
glPopMatrix();

/* Nariz e canhões visíveis pela janela */
glPushMatrix();
glTranslatef(0.0f, -0.55f, -2.5f);
draw_box(0.55f, 0.35f, 3.2f);
glPopMatrix();
glDisable(GL_TEXTURE_2D);

/* Tela de radar azul no centro do painel */
glColor3f(0.01f, 0.52f, 0.78f);
glPushMatrix();
glTranslatef(0.0f, -0.35f, -0.72f);
draw_box(0.46f, 0.18f, 0.04f);
glPopMatrix();

/* Manche articulado que acompanha o analógico */
glColor3f(0.98f, 0.45f, 0.09f);
glPushMatrix();
glTranslatef(0.0f, -0.55f, -0.52f);
glRotatef(stick_y * 22.0f, 1.0f, 0.0f, 0.0f);
glRotatef(-stick_x * 22.0f, 0.0f, 0.0f, 1.0f);
draw_box(0.06f, 0.28f, 0.06f);
glPopMatrix();

glPopMatrix();


}

static void draw_enemy_ship(const Enemy *e) {
glPushMatrix();
glTranslatef(e->pos.x, e->pos.y, e->pos.z);
glRotatef(e->yaw,   0.0f, 1.0f, 0.0f);
glRotatef(e->pitch, 1.0f, 0.0f, 0.0f);

glEnable(GL_TEXTURE_2D);
glBindTexture(GL_TEXTURE_2D, (e->variant % 2 == 1) ? tex_enemy_2 : tex_enemy_1);
glColor3f(1.0f, 1.0f, 1.0f);

/* Cápsula central */
draw_box(1.4f, 1.4f, 1.5f);

/* Asas laterais e hastes */
glPushMatrix();
glTranslatef(-2.1f, 0.0f, 0.0f);
draw_box(0.14f, 3.8f, 3.0f);
glPopMatrix();

glPushMatrix();
glTranslatef(2.1f, 0.0f, 0.0f);
draw_box(0.14f, 3.8f, 3.0f);
glPopMatrix();

glDisable(GL_TEXTURE_2D);

/* Núcleo energético frontal */
if (e->variant % 2 == 1) {
    glColor3f(0.29f, 0.87f, 0.50f);
} else {
    glColor3f(0.94f, 0.27f, 0.27f);
}
glPushMatrix();
glTranslatef(0.0f, 0.0f, -0.78f);
draw_box(0.55f, 0.55f, 0.12f);
glPopMatrix();

glPopMatrix();


}

static void spawn_wave(int wave) {
int count = 2 + wave * 2;
if (count > MAX_ENEMIES) count = MAX_ENEMIES;

for (int i = 0; i < MAX_ENEMIES; i++) {
    enemies[i].active = false;
}

for (int i = 0; i < count; i++) {
    float ang = ((float)i / (float)count) * 6.28318f;
    float dist = 95.0f + (float)(rand() % 60);
    enemies[i].pos.x = player_pos.x + cosf(ang) * dist;
    enemies[i].pos.y = player_pos.y + (float)((rand() % 45) - 22);
    enemies[i].pos.z = player_pos.z - 160.0f - (float)(rand() % 90);
    enemies[i].hp = 30 + wave * 10;
    enemies[i].variant = i;
    enemies[i].fire_timer = 1.5f + (float)(rand() % 15) * 0.1f;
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

for (int i = 0; i < MAX_LASERS; i++) {
    lasers[i].active = false;
}
spawn_wave(1);


}

int main(void) {
display_init(RESOLUTION_320x240, DEPTH_16_BPP, 3, GAMMA_NONE, FILTERS_RESAMPLE_ANTIALIAS);
rdpq_init();
gl_init();
joypad_init();

rdpq_text_register_font(FONT_BUILTIN_DEBUG_MONO, rdpq_font_load_builtin(FONT_BUILTIN_DEBUG_MONO));

for (int i = 0; i < MAX_STARS; i++) {
    stars[i].x = (float)((rand() % 340) - 170);
    stars[i].y = (float)((rand() % 340) - 170);
    stars[i].z = (float)((rand() % 340) - 170);
}

glEnable(GL_DEPTH_TEST);
glEnable(GL_LIGHTING);
glEnable(GL_LIGHT0);
glEnable(GL_COLOR_MATERIAL);
glShadeModel(GL_SMOOTH);

/* Fog atmosférico por hardware do Nintendo 64 */
GLfloat fog_color[4] = {0.012f, 0.031f, 0.086f, 1.0f};
glEnable(GL_FOG);
glFogi(GL_FOG_MODE, GL_EXP2);
glFogfv(GL_FOG_COLOR, fog_color);
glFogf(GL_FOG_DENSITY, 0.00145f);

GLfloat light_dir[]  = {1.0f, 0.8f, -0.6f, 0.0f};
GLfloat light_diff[] = {1.0f, 0.98f, 0.92f, 1.0f};
GLfloat light_spec[] = {0.5f, 0.6f, 0.7f, 1.0f};
glLightfv(GL_LIGHT0, GL_POSITION, light_dir);
glLightfv(GL_LIGHT0, GL_DIFFUSE, light_diff);
glLightfv(GL_LIGHT0, GL_SPECULAR, light_spec);

generate_n64_textures();
GLUquadric *planet_quad = gluNewQuadric();
gluQuadricTexture(planet_quad, GL_TRUE);
gluQuadricNormals(planet_quad, GLU_SMOOTH);

float earth_rot = 0.0f;
reset_game();

const float dt = 1.0f / 30.0f;

while (1) {
    joypad_poll();
    joypad_buttons_t pressed = joypad_get_buttons_pressed(JOYPAD_PORT_1);
    joypad_buttons_t held    = joypad_get_buttons_held(JOYPAD_PORT_1);
    joypad_inputs_t  inputs  = joypad_get_inputs(JOYPAD_PORT_1);

    if (pressed.start && game_over) {
        reset_game();
    }
    if (pressed.c_up) {
        first_person_view = !first_person_view;
        cam_look_yaw = 0.0f;
        cam_look_pitch = 0.0f;
    }
    if (pressed.r) {
        s_foil_open = !s_foil_open;
    }

    /* Olhar livre pelos botões amarelos C-Left, C-Right e C-Down */
    float target_look_yaw = (held.c_left ? 45.0f : 0.0f) - (held.c_right ? 45.0f : 0.0f);
    float target_look_pitch = (held.c_down ? -25.0f : 0.0f);
    cam_look_yaw += (target_look_yaw - cam_look_yaw) * 0.2f;
    cam_look_pitch += (target_look_pitch - cam_look_pitch) * 0.2f;

    float sx = (float)inputs.stick_x / 85.0f;
    float sy = (float)inputs.stick_y / 85.0f;
    if (fabsf(sx) < 0.08f) sx = 0.0f;
    if (fabsf(sy) < 0.08f) sy = 0.0f;
    bool boost_active = (held.b || held.z);

    if (!game_over) {
        player_yaw   -= sx * 90.0f * dt;
        player_pitch += sy * 75.0f * dt;
        if (player_pitch > 68.0f)  player_pitch = 68.0f;
        if (player_pitch < -68.0f) player_pitch = -68.0f;

        float roll_btn = (held.l ? 45.0f : 0.0f);
        float target_roll = -sx * 32.0f + roll_btn;
        player_roll += (target_roll - player_roll) * 0.2f;

        float target_speed = boost_active ? 88.0f : 44.0f;
        player_speed += (target_speed - player_speed) * 0.15f;

        float target_wing = s_foil_open ? 16.0f : 1.0f;
        s_foil_angle += (target_wing - s_foil_angle) * 0.2f;

        Vec3 fwd = get_forward(player_pitch, player_yaw);
        player_pos.x += fwd.x * player_speed * dt;
        player_pos.y += fwd.y * player_speed * dt;
        player_pos.z += fwd.z * player_speed * dt;

        if (fire_cooldown > 0.0f) fire_cooldown -= dt;
        if (held.a && fire_cooldown <= 0.0f) {
            fire_cooldown = s_foil_open ? 0.16f : 0.28f;
            Vec3 muzzle = {
                player_pos.x + fwd.x * 3.0f,
                player_pos.y + fwd.y * 3.0f,
                player_pos.z + fwd.z * 3.0f
            };
            fire_laser(muzzle, fwd, true);
        }

        /* Atualiza lasers e colisões */
        for (int i = 0; i < MAX_LASERS; i++) {
            if (!lasers[i].active) continue;
            lasers[i].life -= dt;
            lasers[i].pos.x += lasers[i].vel.x * dt;
            lasers[i].pos.y += lasers[i].vel.y * dt;
            lasers[i].pos.z += lasers[i].vel.z * dt;
            if (lasers[i].life <= 0.0f) {
                lasers[i].active = false;
                continue;
            }

            if (lasers[i].is_player) {
                for (int j = 0; j < MAX_ENEMIES; j++) {
                    if (!enemies[j].active) continue;
                    float dx = lasers[i].pos.x - enemies[j].pos.x;
                    float dy = lasers[i].pos.y - enemies[j].pos.y;
                    float dz = lasers[i].pos.z - enemies[j].pos.z;
                    if (dx*dx + dy*dy + dz*dz < 20.0f) {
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
                if (dx*dx + dy*dy + dz*dz < 11.5f) {
                    player_hull -= 12;
                    lasers[i].active = false;
                    if (player_hull <= 0) {
                        player_hull = 0;
                        game_over = true;
                    }
                }
            }
        }

        /* Atualiza IA dos caças inimigos */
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

            enemies[i].yaw   = atan2f(-dir.x, -dir.z) * 57.29578f;
            enemies[i].pitch = asinf(dir.y / 1.15f) * 57.29578f;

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

    earth_rot += dt * 2.5f;

    /* Renderização 3D no chip RCP do Nintendo 64 */
    surface_t *disp = display_get();
    surface_t zbuf = display_get_zbuf();
    rdpq_attach(disp, &zbuf);

    gl_context_begin();
    glClearColor(0.008f, 0.015f, 0.04f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(60.0f, 320.0f / 240.0f, 0.4f, 2400.0f);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    Vec3 fwd = get_forward(player_pitch + cam_look_pitch, player_yaw + cam_look_yaw);
    if (first_person_view) {
        gluLookAt(
            player_pos.x, player_pos.y + 0.42f, player_pos.z - 0.22f,
            player_pos.x + fwd.x * 20.0f, player_pos.y + 0.42f + fwd.y * 20.0f, player_pos.z - 0.22f + fwd.z * 20.0f,
            0.0f, 1.0f, 0.0f
        );
    } else {
        Vec3 cam_fwd = get_forward(player_pitch * 0.7f - cam_look_pitch * 0.6f, player_yaw + cam_look_yaw);
        gluLookAt(
            player_pos.x - cam_fwd.x * 13.5f,
            player_pos.y - cam_fwd.y * 13.5f + 3.2f,
            player_pos.z - cam_fwd.z * 13.5f,
            player_pos.x + fwd.x * 18.0f,
            player_pos.y + fwd.y * 18.0f,
            player_pos.z + fwd.z * 18.0f,
            0.0f, 1.0f, 0.0f
        );
    }

    /* Planeta Terra Texturizado no Horizonte */
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, tex_earth);
    glColor3f(1.0f, 1.0f, 1.0f);
    glPushMatrix();
    glTranslatef(player_pos.x * 0.9f, player_pos.y * 0.9f - 275.0f, player_pos.z * 0.9f - 355.0f);
    glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
    glRotatef(earth_rot, 0.0f, 0.0f, 1.0f);
    gluSphere(planet_quad, 245.0f, 24, 18);
    glPopMatrix();

    /* Lua no horizonte superior direito */
    glBindTexture(GL_TEXTURE_2D, tex_enemy_2);
    glColor3f(0.82f, 0.86f, 0.92f);
    glPushMatrix();
    glTranslatef(player_pos.x * 0.92f + 165.0f, player_pos.y * 0.92f + 85.0f, player_pos.z * 0.92f - 390.0f);
    gluSphere(planet_quad, 34.0f, 16, 12);
    glPopMatrix();
    glDisable(GL_TEXTURE_2D);

    /* Campo Estelar envolvente */
    glDisable(GL_LIGHTING);
    glColor3f(1.0f, 1.0f, 1.0f);
    glBegin(GL_POINTS);
    for (int i = 0; i < MAX_STARS; i++) {
        float sx_pos = player_pos.x + fmodf(stars[i].x - player_pos.x + 170.0f, 340.0f) - 170.0f;
        float sy_pos = player_pos.y + fmodf(stars[i].y - player_pos.y + 170.0f, 340.0f) - 170.0f;
        float sz_pos = player_pos.z + fmodf(stars[i].z - player_pos.z + 170.0f, 340.0f) - 170.0f;
        glVertex3f(sx_pos, sy_pos, sz_pos);
    }
    glEnd();
    glEnable(GL_LIGHTING);

    /* Nave do jogador (3ª pessoa ou Cockpit 1ª pessoa) e inimigos */
    if (!game_over) {
        if (first_person_view) {
            draw_cockpit_first_person(sx, sy);
        } else {
            draw_xwing_model(boost_active);
        }
    }
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (enemies[i].active) draw_enemy_ship(&enemies[i]);
    }

    /* Disparos Laser */
    glDisable(GL_LIGHTING);
    for (int i = 0; i < MAX_LASERS; i++) {
        if (!lasers[i].active) continue;
        if (lasers[i].is_player) glColor3f(1.0f, 0.2f, 0.25f);
        else glColor3f(0.2f, 1.0f, 0.35f);
        glPushMatrix();
        glTranslatef(lasers[i].pos.x, lasers[i].pos.y, lasers[i].pos.z);
        draw_box(0.22f, 0.22f, 2.2f);
        glPopMatrix();
    }
    glEnable(GL_LIGHTING);

    gl_context_end();

    /* HUD 2D de Telemetria via RDP */
    rdpq_text_printf(NULL, FONT_BUILTIN_DEBUG_MONO, 12, 18,
        "ONDA: %02d   PONTOS: %06d", current_wave, player_score);
    rdpq_text_printf(NULL, FONT_BUILTIN_DEBUG_MONO, 12, 30,
        "CASCO: %d%%  CAM: %s", player_hull, first_person_view ? "1a PESSOA" : "3a PESSOA");

    if (game_over) {
        rdpq_text_printf(NULL, FONT_BUILTIN_DEBUG_MONO, 84, 115,
            "NAVE ABATIDA - PRESSIONE START");
    }

    rdpq_detach_show();
}

return 0;

}
