/* Juego de terror en primera persona para PS2 con ps2sdk + gsKit.
 * Mapa único: cabaña de troncos, pasto y tierra, linterna con batería
 * y un bicho que te persigue. */

#include <kernel.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <gsKit.h>
#include <dmaKit.h>
#include <libpad.h>
#include "physics.h"

#define SCREEN_W     640
#define SCREEN_H     448
#define FOCAL        380.0f
#define MAX_TRIS     6000
#define DT           (1.0f / 60.0f)
#define BATTERY_DRAIN 0.004f   /* por frame con la linterna prendida */
#define LOOK_SPEED    2.0f

typedef struct {
    float depth;
    float sx[3], sy[3], u[3], v[3];
    GSTEXTURE *tex;
    float shade;
} Tri;

static GSGLOBAL  *gs;
static GSTEXTURE  tex_grass, tex_dirt, tex_logs;
static Player     player;
static Monster    monster;
static World      world;
static float      battery = 1.0f;
static int        flashlight_on = 1;
static int        l1_prev = 0;

static Tri tris[MAX_TRIS];
static int tri_count;

static Vec3  cam_pos;
static float cam_cs, cam_sn;

static char pad_buf[256] __attribute__((aligned(64)));

/* ---------- inicialización ---------- */

static void init_gs(void) {
    gs = gsKit_init_global();
    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STD_OFF,
                D_CTRL_RCYC_OFF, D_CTRL_STD_OFF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);
    gsKit_init_screen(gs);
    gsKit_mode_switch(gs, GS_ONESHOT);
    gsKit_set_test(gs, GS_ZTEST_OFF);
}

static void init_pad(void) {
    padInit(0);
    padPortOpen(0, 0, pad_buf);
    while (padGetState(0, 0) != PAD_STATE_STABLE &&
           padGetState(0, 0) != PAD_STATE_FINDCTP1) { /* espera */ }
}

static void load_textures(void) {
    /* gsKit_texture_png carga el PNG en la memoria de texturas de la GS.
       Si tu versión de gsKit pide otra firma, ajustala acá. */
    gsKit_texture_png(gs, &tex_grass, "host0:textures/grass.png");
    gsKit_texture_png(gs, &tex_dirt,  "host0:textures/dirt.png");
    gsKit_texture_png(gs, &tex_logs,  "host0:textures/logs.png");
}

static void add_wall(float x0, float y0, float z0, float x1, float y1, float z1) {
    AABB b = { {x0, y0, z0}, {x1, y1, z1} };
    physics_add_box(&world, b);
}

static void init_world(void) {
    physics_init_world(&world);

    /* Cabaña de troncos: centro (0, -12), 8 m x 6 m, paredes de 0.3 m */
    const float zf = -9.0f, zb = -15.0f, xl = -4.0f, xr = 4.0f, h = 3.5f, t = 0.15f;
    add_wall(-xr - t, 0, zb, -xr + t, h, zf);          /* pared derecha */
    add_wall( xl - t, 0, zb,  xl + t, h, zf);          /* pared izquierda */
    add_wall(-4.0f, 0, zb - t, 4.0f, h, zb + t);       /* fondo */
    add_wall(-4.0f, 0, zf - t, -0.9f, h, zf + t);      /* frente, izq del marco */
    add_wall( 0.9f, 0, zf - t,  4.0f, h, zf + t);      /* frente, der del marco */
    add_wall(-4.0f, 3.2f, zb, 4.0f, 3.5f, zf);         /* techo */

    /* Árboles como cajas */
    add_wall( 9.0f, 0, -4.0f,  9.6f, 6.0f, -3.4f);
    add_wall(-10.0f, 0, 2.0f, -9.4f, 6.0f, 2.6f);
    add_wall( 14.0f, 0, -18.0f, 14.6f, 6.0f, -17.4f);
    add_wall(-16.0f, 0, -8.0f, -15.4f, 6.0f, -7.4f);

    player.pos = (Vec3){0.0f, 0.0f, 4.0f};
    player.yaw = 0.0f;
    player.grounded = 1;

    monster.pos = (Vec3){-20.0f, 0.0f, -22.0f};
    monster.wander_t = 0.0f;
}

/* ---------- entrada ---------- */

static void read_input(float *fwd, float *strafe, int *jump, float *look) {
    padButtonStatus d;
    if (padRead(0, 0, &d) == 0) return;

    int ly = d.ljoy_v, lx = d.ljoy_h, rx = d.rjoy_h;
    *fwd    = (128 - ly) / 128.0f;
    *strafe = (lx - 128) / 128.0f;
    *look   = (rx - 128) / 128.0f;
    *jump   = !(d.btns & PAD_CROSS);

    int l1 = !(d.btns & PAD_L1);
    if (l1 && !l1_prev) flashlight_on = !flashlight_on;   /* toggle con L1 */
    l1_prev = l1;
}

/* ---------- cámara y proyección ---------- */

static void setup_camera(void) {
    cam_pos.x = player.pos.x;
    cam_pos.y = player.pos.y + PLAYER_HEIGHT - 0.15f;
    cam_pos.z = player.pos.z;
    cam_cs = cosf(player.yaw);
    cam_sn = sinf(player.yaw);
}

/* forward = (sin, 0, cos), right = (cos, 0, -sin): mismo sistema que la física */
static int project(Vec3 w, float *sx, float *sy, float *depth) {
    float rx = w.x - cam_pos.x, ry = w.y - cam_pos.y, rz = w.z - cam_pos.z;
    float d = rx * cam_sn + rz * cam_cs;
    float r = rx * cam_cs - rz * cam_sn;
    if (d < 0.2f) return 0;
    *sx = SCREEN_W * 0.5f + r / d * FOCAL;
    *sy = SCREEN_H * 0.5f - ry / d * FOCAL;
    *depth = d;
    return 1;
}

/* Brillo de un punto: cono de la linterna + caída por distancia + luz ambiente */
static float shade_at(Vec3 c) {
    float ambient = 0.05f;
    if (!flashlight_on || battery <= 0.0f) return ambient;

    float dx = c.x - cam_pos.x, dz = c.z - cam_pos.z;
    float dist = sqrtf(dx * dx + dz * dz);
    if (dist < 0.01f) dist = 0.01f;
    float facing = (dx * cam_sn + dz * cam_cs) / dist;   /* cos del ángulo */

    float cone = facing > 0.85f ? 1.0f : (facing > 0.6f ? (facing - 0.6f) / 0.25f : 0.0f);
    float falloff = 1.0f - dist / 16.0f;
    if (falloff < 0.0f) falloff = 0.0f;

    float s = ambient + cone * falloff * battery * 1.1f;
    return s > 1.0f ? 1.0f : s;
}

static void push_tri(GSTEXTURE *tex, Vec3 a, Vec3 b, Vec3 c,
                     float ua, float va, float ub, float vb, float uc, float vc) {
    if (tri_count >= MAX_TRIS) return;
    Tri *t = &tris[tri_count];
    float d0, d1, d2;
    if (!project(a, &t->sx[0], &t->sy[0], &d0)) return;
    if (!project(b, &t->sx[1], &t->sy[1], &d1)) return;
    if (!project(c, &t->sx[2], &t->sy[2], &d2)) return;

    t->depth = (d0 + d1 + d2) / 3.0f;
    t->u[0] = ua; t->v[0] = va;
    t->u[1] = ub; t->v[1] = vb;
    t->u[2] = uc; t->v[2] = vc;
    t->tex = tex;

    Vec3 centro = { (a.x + b.x + c.x) / 3.0f, (a.y + b.y + c.y) / 3.0f, (a.z + b.z + c.z) / 3.0f };
    t->shade = shade_at(centro);
    tri_count++;
}

static void push_quad(GSTEXTURE *tex, Vec3 a, Vec3 b, Vec3 c, Vec3 d, float uvs) {
    push_tri(tex, a, b, c, 0, 0, uvs, 0, uvs, uvs);
    push_tri(tex, a, c, d, 0, 0, uvs, uvs, 0, uvs);
}

/* Terreno: grilla alrededor de la cabaña, pasto con parches de tierra */
static void build_terrain(void) {
    const float size = 2.0f, radius = 30.0f;
    int x0 = (int)((player.pos.x - radius) / size), x1 = (int)((player.pos.x + radius) / size);
    int z0 = (int)((player.pos.z - radius) / size), z1 = (int)((player.pos.z + radius) / size);

    for (int i = x0; i < x1; i++) {
        for (int j = z0; j < z1; j++) {
            float x = i * size, z = j * size;
            Vec3 a = { x,        terrain_height(x, z),               z };
            Vec3 b = { x + size, terrain_height(x + size, z),        z };
            Vec3 c = { x + size, terrain_height(x + size, z + size), z + size };
            Vec3 d = { x,        terrain_height(x, z + size),        z + size };
            GSTEXTURE *tex = ((i * 31 + j * 17) % 7 == 0) ? &tex_dirt : &tex_grass;
            push_quad(tex, a, b, c, d, 2.0f);
        }
    }
}

/* Cajas de la cabaña y árboles: 4 caras laterales + techo */
static void build_boxes(void) {
    for (int i = 0; i < world.count; i++) {
        AABB *bx = &world.boxes[i];
        Vec3 p0 = { bx->min.x, bx->min.y, bx->min.z };
        Vec3 p1 = { bx->max.x, bx->min.y, bx->min.z };
        Vec3 p2 = { bx->max.x, bx->min.y, bx->max.z };
        Vec3 p3 = { bx->min.x, bx->min.y, bx->max.z };
        Vec3 q0 = { p0.x, bx->max.y, p0.z };
        Vec3 q1 = { p1.x, bx->max.y, p1.z };
        Vec3 q2 = { p2.x, bx->max.y, p2.z };
        Vec3 q3 = { p3.x, bx->max.y, p3.z };

        push_quad(&tex_logs, p0, p1, q1, q0, 1.0f);   /* cara -z */
        push_quad(&tex_logs, p1, p2, q2, q1, 1.0f);   /* cara +x */
        push_quad(&tex_logs, p2, p3, q3, q2, 1.0f);   /* cara +z */
        push_quad(&tex_logs, p3, p0, q0, q3, 1.0f);   /* cara -x */
        push_quad(&tex_dirt, q0, q1, q2, q3, 1.0f);   /* techo */
    }
}

/* Bicho: billboard oscuro que siempre mira a la cámara */
static void build_monster(void) {
    float dx = monster.pos.x - cam_pos.x, dz = monster.pos.z - cam_pos.z;
    float dist = sqrtf(dx * dx + dz * dz);
    if (dist < 0.01f) return;
    float rx = cam_cs, rz = -cam_sn;          /* vector "derecha" de la cámara */
    float w = 0.45f, h = 2.2f;
    Vec3 base = monster.pos;
    Vec3 a = { base.x - rx * w, base.y,     base.z - rz * w };
    Vec3 b = { base.x + rx * w, base.y,     base.z + rz * w };
    Vec3 c = { base.x + rx * w, base.y + h, base.z + rz * w };
    Vec3 d = { base.x - rx * w, base.y + h, base.z - rz * w };
    push_quad(&tex_dirt, a, b, c, d, 1.0f);
}

static int cmp_depth(const void *x, const void *y) {
    float a = ((const Tri *)x)->depth, b = ((const Tri *)y)->depth;
    return (a < b) - (a > b);   /* lejos primero (pintor) */
}

static void draw_tri(const Tri *t) {
    unsigned char c = (unsigned char)(t->shade * 128.0f);   /* 128 = neutro */
    gsKit_prim_triangle_texture_3d(gs, t->tex,
        t->sx[0], t->sy[0], 0, t->u[0], t->v[0],
        t->sx[1], t->sy[1], 0, t->u[1], t->v[1],
        t->sx[2], t->sy[2], 0, t->u[2], t->v[2],
        GS_SETREG_RGBAQ(c, c, c, 0x80, 0x00));
}

static void render_frame(void) {
    setup_camera();
    tri_count = 0;
    build_terrain();
    build_boxes();
    build_monster();

    qsort(tris, tri_count, sizeof(Tri), cmp_depth);

    gsKit_clear(gs, GS_SETREG_RGBA(0x00, 0x00, 0x00, 0x00));
    for (int i = 0; i < tri_count; i++) draw_tri(&tris[i]);
    gsKit_queue_exec(gs);
    gsKit_sync_flip(gs);
}

/* ---------- lógica ---------- */

static void update(float fwd, float strafe, int jump, float look) {
    player.yaw += look * LOOK_SPEED * DT;
    player_update(&player, &world, fwd, strafe, jump, DT);
    monster_update(&monster, &player, &world, DT);

    if (flashlight_on && battery > 0.0f) {
        battery -= BATTERY_DRAIN;
        if (battery < 0.0f) battery = 0.0f;
    }

    /* Si te alcanza, volvés a la puerta con la linterna recargada */
    float dx = monster.pos.x - player.pos.x, dz = monster.pos.z - player.pos.z;
    if (dx * dx + dz * dz < 1.0f) {
        player.pos = (Vec3){0.0f, 0.0f, 4.0f};
        monster.pos = (Vec3){-20.0f, 0.0f, -22.0f};
        battery = 1.0f;
    }
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;

    init_gs();
    init_pad();
    load_textures();
    init_world();
    srand(12345);

    while (1) {
        float fwd, strafe, look;
        int jump;
        read_input(&fwd, &strafe, &jump, &look);
        update(fwd, strafe, jump, look);
        render_frame();
    }
    return 0;
}
