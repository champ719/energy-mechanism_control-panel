#ifndef BIG_ENERGY_H
#define BIG_ENERGY_H

#include "struct_typedef.h"

#define BIG_ENERGY_ARMOR_COUNT 5U
#define BIG_ENERGY_ACTIVE_COUNT 2U
#define BIG_ENERGY_GROUP_TARGET 5U
#define BIG_ENERGY_INVALID_ARMOR 0xFFU
#define BIG_ENERGY_FIRST_HIT_WINDOW_MS 2500U
#define BIG_ENERGY_SECOND_HIT_WINDOW_MS 1000U

typedef enum
{
    BIG_ENERGY_STATE_IDLE = 0,
    BIG_ENERGY_STATE_WAIT_FIRST_HIT,
    BIG_ENERGY_STATE_WAIT_SECOND_HIT,
    BIG_ENERGY_STATE_SUCCESS,
} big_energy_state_e;

typedef enum
{
    BIG_ENERGY_LIGHT_OFF = 3,
    BIG_ENERGY_LIGHT_ACTIVE = 0,
    BIG_ENERGY_LIGHT_HIT = 2,
    BIG_ENERGY_LIGHT_SUCCESS = 2,
} big_energy_light_state_e;

typedef struct
{
    uint8_t state;
    uint8_t group_count;
    uint8_t active_pair[BIG_ENERGY_ACTIVE_COUNT];
    uint8_t first_hit_armor;
    uint8_t light_state[BIG_ENERGY_ARMOR_COUNT];
    uint32_t deadline_ms;
    float speed_phase;
    uint8_t activated_mask;
} big_energy_t;

void big_energy_init(big_energy_t *big_energy, uint32_t seed);
void big_energy_start(big_energy_t *big_energy, uint32_t now_ms);
void big_energy_stop(big_energy_t *big_energy);
void big_energy_update(big_energy_t *big_energy, uint32_t now_ms);
void big_energy_register_hit(big_energy_t *big_energy, uint8_t armor_index, uint32_t now_ms);
int16_t big_energy_get_target_speed(big_energy_t *big_energy, uint8_t run_enabled, uint8_t rotation_direction);

#endif
