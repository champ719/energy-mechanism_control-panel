#include "energy_mechanism/energy_mechanism.h"
#include "energy_mechanism/energy_mechanism_config.h"
#include <stddef.h>

#define SUCCESS_BLINK_PHASE_MS 300U
#define SUCCESS_BLINK_COUNT 5U

/* 拷贝灯状态 */
static void energy_mechanism_copy_lights(energy_mechanism_t *energy_mechanism, const uint8_t *source)
{
    for (uint8_t i = 0U; i < SMALL_ENERGY_ARMOR_COUNT; i++)
    {
        energy_mechanism->light_state[i] = source[i];
    }
}

/* ⭐核心：统一输出（决定发给灯板的模式） */
static void energy_mechanism_sync_outputs(energy_mechanism_t *energy_mechanism)
{
    if (energy_mechanism->mode == ENERGY_MODE_SMALL)
    {
        energy_mechanism_copy_lights(energy_mechanism, energy_mechanism->small_energy.light_state);
        energy_mechanism->hit_state = energy_mechanism->small_energy.hit_count;

        energy_mechanism->light_mode = LIGHT_MODE_SMALL;
    }
    else
    {
        energy_mechanism_copy_lights(energy_mechanism, energy_mechanism->big_energy.light_state);
        /* 大能量：hit_state = 已成功击打的组数（每组一次命中即成功） */
        energy_mechanism->hit_state = energy_mechanism->big_energy.group_count;

        if (energy_mechanism->hit_state == 0U)
        {
            energy_mechanism->light_mode = LIGHT_MODE_RUN;
        }
        else
        {
            energy_mechanism->light_mode = LIGHT_MODE_HIT;
        }
    }
}

void energy_mechanism_init(energy_mechanism_t *energy_mechanism, uint32_t seed)
{
    energy_mechanism->mode = ENERGY_MODE_BIG;
    energy_mechanism->light_mode = LIGHT_MODE_OFF;
    energy_mechanism->hit_state = 0U;
    energy_mechanism->success_blink_start_ms = 0U;
    energy_mechanism->success_blink_active = 0U;

    small_energy_init(&energy_mechanism->small_energy, seed);
    big_energy_init(&energy_mechanism->big_energy, seed);

    energy_mechanism_sync_outputs(energy_mechanism);
}

void energy_mechanism_set_mode(energy_mechanism_t *energy_mechanism, uint8_t mode, uint32_t now_ms)
{
    if (mode == energy_mechanism->mode)
    {
        return;
    }

    if (energy_mechanism->mode == ENERGY_MODE_SMALL)
    {
        small_energy_stop(&energy_mechanism->small_energy);
    }
    else
    {
        big_energy_stop(&energy_mechanism->big_energy);
    }

    energy_mechanism->mode = mode;
    energy_mechanism->success_blink_active = 0U;

    if (mode == ENERGY_MODE_SMALL)
    {
        small_energy_start(&energy_mechanism->small_energy, now_ms);
    }
    else
    {
        big_energy_start(&energy_mechanism->big_energy, now_ms);
    }

    energy_mechanism_sync_outputs(energy_mechanism);
}

void energy_mechanism_update(energy_mechanism_t *energy_mechanism, uint32_t now_ms)
{
    if (energy_mechanism->mode == ENERGY_MODE_SMALL)
    {
        small_energy_start(&energy_mechanism->small_energy, now_ms);
        small_energy_update(&energy_mechanism->small_energy, now_ms);
    }
    else
    {
        big_energy_start(&energy_mechanism->big_energy, now_ms);
        big_energy_update(&energy_mechanism->big_energy, now_ms);
    }

    energy_mechanism_sync_outputs(energy_mechanism);
}

void energy_mechanism_register_hit(energy_mechanism_t *energy_mechanism, uint8_t armor_index, uint32_t now_ms)
{
    const uint8_t was_successful = energy_mechanism_is_successful(energy_mechanism);
    if (energy_mechanism->mode == ENERGY_MODE_SMALL)
    {
        small_energy_register_hit(&energy_mechanism->small_energy, armor_index, now_ms);
    }
    else
    {
        big_energy_register_hit(&energy_mechanism->big_energy, armor_index, now_ms);
    }

    if (was_successful == 0U && energy_mechanism_is_successful(energy_mechanism) != 0U)
    {
        energy_mechanism->success_blink_start_ms = now_ms;
        energy_mechanism->success_blink_active = 1U;
    }

    energy_mechanism_sync_outputs(energy_mechanism);
}

void energy_mechanism_apply_hits(energy_mechanism_t *energy_mechanism, uint8_t *hit_flags, uint32_t now_ms)
{
    for (uint8_t i = 0U; i < SMALL_ENERGY_ARMOR_COUNT; i++)
    {
        if (hit_flags[i] != 0U)
        {
            energy_mechanism_register_hit(energy_mechanism, i, now_ms);
            hit_flags[i] = 0U;
        }
    }
}

int16_t energy_mechanism_get_target_speed(energy_mechanism_t *energy_mechanism,
                                          uint8_t run_enabled,
                                          uint8_t rotation_direction,
                                          uint32_t now_ms)
{
    if (run_enabled == 0U)
    {
        return 0;
    }

    if (energy_mechanism->mode == ENERGY_MODE_BIG)
    {
        return big_energy_get_target_speed(&energy_mechanism->big_energy,
                                           run_enabled,
                                           rotation_direction,
                                           now_ms);
    }

    /* 小能量固定转速 */
    /* 小能量：固定角速度 1/3π rad/s */
    {
        const float spd_rad_s = 3.1415926f / 3.0f;
        float target_speed = spd_rad_s * 9.549296f * ENERGY_TOTAL_REDUCTION_RATIO; /* motor rotor rpm */
        if (rotation_direction != 0U)
        {
            target_speed = -target_speed;
        }
        return (int16_t)target_speed;
    }
}

const uint8_t *energy_mechanism_get_light_state(const energy_mechanism_t *energy_mechanism)
{
    if (energy_mechanism_is_successful(energy_mechanism) != 0U)
    {
        /* 使用成功图案，避免 CAN 命中回调改写灯板状态。 */
        return energy_mechanism->mode == ENERGY_MODE_SMALL
                   ? energy_mechanism->small_energy.light_state
                   : energy_mechanism->big_energy.light_state;
    }
    return energy_mechanism->light_state;
}

uint8_t energy_mechanism_success_blink_is_off(energy_mechanism_t *energy_mechanism, uint32_t now_ms)
{
    if (energy_mechanism->success_blink_active == 0U)
    {
        return 0U;
    }

    const uint32_t elapsed_ms = now_ms - energy_mechanism->success_blink_start_ms;
    if (elapsed_ms >= 2U * SUCCESS_BLINK_COUNT * SUCCESS_BLINK_PHASE_MS)
    {
        energy_mechanism->success_blink_active = 0U;
        return 0U;
    }

    return (elapsed_ms / SUCCESS_BLINK_PHASE_MS) % 2U;
}

uint8_t energy_mechanism_get_hit_state(const energy_mechanism_t *energy_mechanism)
{
    return energy_mechanism->hit_state;
}

/* ⭐新增接口 */

uint8_t energy_mechanism_get_light_mode(const energy_mechanism_t *energy_mechanism)
{
    return energy_mechanism->light_mode;
}

void energy_mechanism_force_off(energy_mechanism_t *energy_mechanism)
{
    energy_mechanism->light_mode = LIGHT_MODE_OFF;
}

uint8_t energy_mechanism_get_current_target(const energy_mechanism_t *energy_mechanism)
{
    if (energy_mechanism->mode == ENERGY_MODE_SMALL)
    {
        return energy_mechanism->small_energy.current_target;
    }
    else
    {
        return energy_mechanism->big_energy.active_pair[0];
    }
}

const uint8_t *energy_mechanism_get_active_pair(const energy_mechanism_t *energy_mechanism)
{
    if (energy_mechanism->mode == ENERGY_MODE_BIG)
    {
        return energy_mechanism->big_energy.active_pair;
    }
    else
    {
        return NULL;
    }
}

uint8_t energy_mechanism_get_state(const energy_mechanism_t *energy_mechanism)
{
    if (energy_mechanism->mode == ENERGY_MODE_SMALL)
    {
        return energy_mechanism->small_energy.state;
    }
    else
    {
        return energy_mechanism->big_energy.state;
    }
}

uint8_t energy_mechanism_is_successful(const energy_mechanism_t *energy_mechanism)
{
    const uint8_t success_state = energy_mechanism->mode == ENERGY_MODE_SMALL
                                      ? SMALL_ENERGY_STATE_SUCCESS
                                      : BIG_ENERGY_STATE_SUCCESS;
    return energy_mechanism_get_state(energy_mechanism) == success_state;
}
