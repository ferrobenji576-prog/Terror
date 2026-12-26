#include "physics.h"
#include <math.h>
#include <stdlib.h>

float terrain_height(float x, float z) {
    float h = 0.0f;
    h += sinf(x * 0.05f) * 0.6f;
    h += cosf(z * 0.07f) * 0.5f;
    h += sinf((x + z) * 0.21f) * 0.12f;
    return h;
}

void physics_init_world(World *w) { w->count = 0; }

void physics_add_box(World *w, AABB b) {
    if (w->count < MAX_BOXES) w->boxes[w->count++] = b;
}

static int collides(const World *w, Vec3 pos, float y_bottom, float y_top) {
    for (int i = 0; i < w->count; i++) {
        const AABB *b = &w->boxes[i];
        if (y_top < b->min.y || y_bottom > b->max.y) continue;
        if (pos.x + PLAYER_RADIUS < b->min.x || pos.x - PLAYER_RADIUS > b->max.x) continue;
        if (pos.z + PLAYER_RADIUS < b->min.z || pos.z - PLAYER_RADIUS > b->max.z) continue;
        return 1;
    }
    return 0;
}

void player_update(Player *p, World *w, float fwd, float strafe, int jump, float dt) {
    float cs = cosf(p->yaw), sn = sinf(p->yaw);
    float dx = sn * fwd + cs * strafe;
    float dz = cs * fwd - sn * strafe;
    float len = sqrtf(dx * dx + dz * dz);
    if (len > 1.0f) { dx /= len; dz /= len; }

    p->vel.x = dx * WALK_SPEED;
    p->vel.z = dz * WALK_SPEED;

    if (jump && p->grounded) {
        p->vel.y = JUMP_SPEED;
        p->grounded = 0;
    }
    p->vel.y += GRAVITY * dt;

    Vec3 np = p->pos;
    np.x += p->vel.x * dt;
    if (collides(w, np, p->pos.y, p->pos.y + PLAYER_HEIGHT)) np.x = p->pos.x;

    np.z += p->vel.z * dt;
    if (collides(w, np, p->pos.y, p->pos.y + PLAYER_HEIGHT)) np.z = p->pos.z;

    np.y += p->vel.y * dt;
    float floor_y = terrain_height(np.x, np.z);
    for (int i = 0; i < w->count; i++) {
        const AABB *b = &w->boxes[i];
        if (np.x + PLAYER_RADIUS < b->min.x || np.x - PLAYER_RADIUS > b->max.x) continue;
        if (np.z + PLAYER_RADIUS < b->min.z || np.z - PLAYER_RADIUS > b->max.z) continue;
        if (b->max.y <= np.y + 0.5f && b->max.y > floor_y) floor_y = b->max.y;
    }

    if (np.y <= floor_y) {
        np.y = floor_y;
        p->vel.y = 0.0f;
        p->grounded = 1;
    } else {
        p->grounded = 0;
    }
    p->pos = np;
}

void monster_update(Monster *m, const Player *p, const World *w, float dt) {
    float dx = p->pos.x - m->pos.x;
    float dz = p->pos.z - m->pos.z;
    float dist2 = dx * dx + dz * dz;
    Vec3 dir;
    float speed;

    if (dist2 < 400.0f) {                       /* persigue dentro de 20 m */
        float d = sqrtf(dist2);
        if (d < 0.001f) d = 0.001f;
        dir.x = dx / d;
        dir.z = dz / d;
        speed = MAX_MONSTER_SPEED;
    } else {                                    /* deambula */
        m->wander_t -= dt;
        if (m->wander_t <= 0.0f) {
            m->wander_t = 2.0f + (float)(rand() % 300) / 100.0f;
            float a = (float)(rand() % 628) / 100.0f;
            m->wander_dir.x = cosf(a);
            m->wander_dir.z = sinf(a);
        }
        dir = m->wander_dir;
        speed = 0.8f;
    }

    Vec3 np = m->pos;
    np.x += dir.x * speed * dt;
    np.z += dir.z * speed * dt;
    if (!collides(w, np, np.y, np.y + 2.2f)) {
        m->pos.x = np.x;
        m->pos.z = np.z;
    }
    m->pos.y = terrain_height(m->pos.x, m->pos.z);
}
