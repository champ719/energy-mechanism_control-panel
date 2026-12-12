#ifndef ENERGY_MECHANISM_H
#define ENERGY_MECHANISM_H

#include "energy_mechanism/big_energy.h"
#include "energy_mechanism/small_energy.h"

typedef enum
{
    ENERGY_MODE_BIG = 0,
    ENERGY_MODE_SMALL = 1,
} energy_mode_e;

/* ⭐新增：灯板模式（和灯板完全对应） */
typedef enum
{
    LIGHT_MODE_RUN = 0,    // 跑马灯
    LIGHT_MODE_HIT = 1,    // 击中
    LIGHT_MODE_SMALL = 2,  // 小能量
    LIGHT_MODE_OFF = 3     // 全灭
} light_mode_e;

typedef struct
{
    uint8_t mode;

    uint8_t light_mode;   // ⭐新增（给灯板用）
    uint8_t light_state[SMALL_ENERGY_ARMOR_COUNT];

    uint8_t hit_state;

    small_energy_t small_energy;
    big_energy_t big_energy;
    uint32_t success_blink_start_ms;
    uint8_t success_blink_active;

} energy_mechanism_t;

void energy_mechanism_init(energy_mechanism_t *energy_mechanism, uint32_t seed);
void energy_mechanism_set_mode(energy_mechanism_t *energy_mechanism, uint8_t mode, uint32_t now_ms);
void energy_mechanism_update(energy_mechanism_t *energy_mechanism, uint32_t now_ms);
void energy_mechanism_register_hit(energy_mechanism_t *energy_mechanism, uint8_t armor_index, uint32_t now_ms);
void energy_mechanism_apply_hits(energy_mechanism_t *energy_mechanism, uint8_t *hit_flags, uint32_t now_ms);
int16_t energy_mechanism_get_target_speed(energy_mechanism_t *energy_mechanism,
                                          uint8_t run_enabled,
                                          uint8_t rotation_direction,
                                          uint32_t now_ms);

const uint8_t *energy_mechanism_get_light_state(const energy_mechanism_t *energy_mechanism);
uint8_t energy_mechanism_success_blink_is_off(energy_mechanism_t *energy_mechanism, uint32_t now_ms);
uint8_t energy_mechanism_get_hit_state(const energy_mechanism_t *energy_mechanism);

/* ⭐新增接口 */
uint8_t energy_mechanism_get_light_mode(const energy_mechanism_t *energy_mechanism);
void energy_mechanism_force_off(energy_mechanism_t *energy_mechanism);
uint8_t energy_mechanism_get_current_target(const energy_mechanism_t *energy_mechanism);
const uint8_t *energy_mechanism_get_active_pair(const energy_mechanism_t *energy_mechanism);
uint8_t energy_mechanism_get_state(const energy_mechanism_t *energy_mechanism);
uint8_t energy_mechanism_is_successful(const energy_mechanism_t *energy_mechanism);

#endif
