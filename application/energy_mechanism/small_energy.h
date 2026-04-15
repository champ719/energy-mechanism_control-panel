#ifndef SMALL_ENERGY_H
#define SMALL_ENERGY_H

#include "struct_typedef.h"

#define SMALL_ENERGY_ARMOR_COUNT 5U
#define SMALL_ENERGY_INVALID_ARMOR 0xFFU
#define SMALL_ENERGY_HIT_WINDOW_MS 2500U

typedef enum
{
    SMALL_ENERGY_STATE_IDLE = 0,
    SMALL_ENERGY_STATE_ACTIVATING,
    SMALL_ENERGY_STATE_SUCCESS,
} small_energy_state_e;

typedef enum
{
    SMALL_ENERGY_LIGHT_OFF = 3,
    SMALL_ENERGY_LIGHT_ACTIVE = 0,
    SMALL_ENERGY_LIGHT_ACTIVATED = 2,
} small_energy_light_state_e;

typedef struct
{
    uint8_t state;
    uint8_t current_target;
    uint8_t hit_count;
    uint8_t activated_mask;
    uint8_t light_state[SMALL_ENERGY_ARMOR_COUNT];
    uint32_t deadline_ms;
    uint32_t target_start_ms;
} small_energy_t;

void small_energy_init(small_energy_t *small_energy, uint32_t seed);
void small_energy_start(small_energy_t *small_energy, uint32_t now_ms);
void small_energy_stop(small_energy_t *small_energy);
void small_energy_update(small_energy_t *small_energy, uint32_t now_ms);
void small_energy_register_hit(small_energy_t *small_energy, uint8_t armor_index, uint32_t now_ms);

#endif
