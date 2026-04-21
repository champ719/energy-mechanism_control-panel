#ifndef BIG_ENERGY_H
#define BIG_ENERGY_H

#include "struct_typedef.h"

#define BIG_ENERGY_ARMOR_COUNT 5U
#define BIG_ENERGY_ACTIVE_COUNT 2U
#define BIG_ENERGY_GROUP_TARGET 5U
#define BIG_ENERGY_INVALID_ARMOR 0xFFU
#define BIG_ENERGY_FIRST_HIT_WINDOW_MS 2500U
#define BIG_ENERGY_SECOND_HIT_WINDOW_MS 1500U

/* 目标角速度参数范围（单位：rad/s） */
#define BIG_ENERGY_SPEED_A_MIN 0.780f
#define BIG_ENERGY_SPEED_A_MAX 1.045f
#define BIG_ENERGY_SPEED_W_MIN 1.884f
#define BIG_ENERGY_SPEED_W_MAX 2.000f

typedef enum
{
    BIG_ENERGY_STATE_IDLE = 0,
    BIG_ENERGY_STATE_WAIT_FIRST_HIT,
    BIG_ENERGY_STATE_WAIT_SECOND_HIT,
    BIG_ENERGY_STATE_SUCCESS,
} big_energy_state_e;

typedef enum
{
    /* 0: 待激活(当前需要击打的装甲)；1: 其它(包含已激活/未激活但非当前目标) */
    BIG_ENERGY_LIGHT_PENDING = 0,
    BIG_ENERGY_LIGHT_OTHER = 1,
} big_energy_light_state_e;

typedef struct
{
    uint8_t state;
    uint8_t group_count;
    uint8_t active_pair[BIG_ENERGY_ACTIVE_COUNT];
    uint8_t first_hit_armor;
    uint8_t light_state[BIG_ENERGY_ARMOR_COUNT];
    uint32_t deadline_ms;
    /* spd(rad/s) = a*sin(w*t) + b, b = 2.090 - a */
    float speed_a;
    float speed_w;
    uint32_t speed_start_ms;
    uint8_t activated_mask;
} big_energy_t;

void big_energy_init(big_energy_t *big_energy, uint32_t seed);
void big_energy_start(big_energy_t *big_energy, uint32_t now_ms);
void big_energy_stop(big_energy_t *big_energy);
void big_energy_update(big_energy_t *big_energy, uint32_t now_ms);
void big_energy_register_hit(big_energy_t *big_energy, uint8_t armor_index, uint32_t now_ms);
int16_t big_energy_get_target_speed(big_energy_t *big_energy, uint8_t run_enabled, uint8_t rotation_direction, uint32_t now_ms);

#endif
