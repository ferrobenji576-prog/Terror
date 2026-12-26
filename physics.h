#ifndef PHYSICS_H
#define PHYSICS_H

#include <stdint.h>

#define GRAVITY           -18.0f
#define JUMP_SPEED          6.5f
#define WALK_SPEED          3.2f
#define PLAYER_HEIGHT       1.75f
#define PLAYER_RADIUS       0.35f
#define MAX_BOXES           96
#define MAX_MONSTER_SPEED   2.6f

typedef struct { float x, y, z; } Vec3;
typedef struct { Vec3 min; Vec3 max; } AABB;

typedef struct {
    Vec3  pos;       /* pies del jugador */
    Vec3  vel;
    float yaw;       /* mirada horizontal en radianes */
    int   grounded;
} Player;

typedef struct {
    Vec3  pos;
    float wander_t;
    Vec3  wander_dir;
} Monster;

typedef struct {
    AABB  boxes[MAX_BOXES];
    int   count;
} World;

void  physics_init_world(World *w);
void  physics_add_box(World *w, AABB b);
float terrain_height(float x, float z);

void  player_update(Player *p, World *w, float fwd, float strafe, int jump, float dt);
void  monster_update(Monster *m, const Player *p, const World *w, float dt);

#endif
