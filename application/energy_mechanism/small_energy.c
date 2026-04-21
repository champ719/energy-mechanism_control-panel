#include "energy_mechanism/small_energy.h"
#include "remote.h"

#include <stdlib.h>

static void small_energy_refresh_lights(small_energy_t *small_energy)
{
    uint8_t i = 0U;

    for (i = 0U; i < SMALL_ENERGY_ARMOR_COUNT; i++)
    {
        if ((small_energy->activated_mask & (1U << i)) != 0U)
        {
            small_energy->light_state[i] = SMALL_ENERGY_LIGHT_ACTIVATED;  // 2
        }
        else if (small_energy->current_target == i)
        {
            small_energy->light_state[i] = SMALL_ENERGY_LIGHT_ACTIVE;  // 0
        }
        else
        {
            small_energy->light_state[i] = SMALL_ENERGY_LIGHT_OFF;  // 3
        }
    }
}

static void small_energy_select_next_target(small_energy_t *small_energy, uint32_t now_ms)
{
    /* 规则：1号灯板（index=0，对应0x001）固定在最后一个点亮 */
    const uint8_t fixed_last_armor = 0U;
    uint8_t candidates[SMALL_ENERGY_ARMOR_COUNT];
    uint8_t candidate_count = 0;
    uint8_t i = 0;

    for (i = 0; i < SMALL_ENERGY_ARMOR_COUNT; i++)
    {
        if ((small_energy->activated_mask & (1U << i)) == 0U && i != fixed_last_armor)
        {
            candidates[candidate_count] = i;
            candidate_count++;
        }
    }

    /* 如果除固定灯板外都已激活，则最后才点亮固定灯板 */
    if (candidate_count == 0U && (small_energy->activated_mask & (1U << fixed_last_armor)) == 0U)
    {
        small_energy->state = SMALL_ENERGY_STATE_ACTIVATING;
        small_energy->current_target = fixed_last_armor;
        small_energy->deadline_ms = now_ms + SMALL_ENERGY_HIT_WINDOW_MS;
        small_energy->target_start_ms = now_ms;
        small_energy_refresh_lights(small_energy);
        return;
    }

    if (candidate_count == 0U)
    {
        small_energy->state = SMALL_ENERGY_STATE_SUCCESS;
        small_energy->current_target = SMALL_ENERGY_INVALID_ARMOR;
        small_energy->deadline_ms = 0U;
        small_energy_refresh_lights(small_energy);
        return;
    }

    small_energy->state = SMALL_ENERGY_STATE_ACTIVATING;
    small_energy->current_target = candidates[rand() % candidate_count];
    small_energy->deadline_ms = now_ms + SMALL_ENERGY_HIT_WINDOW_MS;
    small_energy->target_start_ms = now_ms;
    small_energy_refresh_lights(small_energy);
}

static void small_energy_reset_progress(small_energy_t *small_energy)
{
    uint8_t i = 0;

    small_energy->state = SMALL_ENERGY_STATE_IDLE;
    small_energy->current_target = SMALL_ENERGY_INVALID_ARMOR;
    small_energy->hit_count = 0U;
    small_energy->activated_mask = 0U;
    small_energy->deadline_ms = 0U;
    small_energy->target_start_ms = 0U;

    for (i = 0; i < SMALL_ENERGY_ARMOR_COUNT; i++)
    {
        small_energy->light_state[i] = SMALL_ENERGY_LIGHT_OFF;
    }
}

static void small_energy_restart_round(small_energy_t *small_energy, uint32_t now_ms)
{
    /* 小能量失败后回到“正在激活”状态，重新随机 1 块。 */
    small_energy_reset_progress(small_energy);
    small_energy_select_next_target(small_energy, now_ms);
}

void small_energy_init(small_energy_t *small_energy, uint32_t seed)
{
    srand(seed);
    small_energy_reset_progress(small_energy);
}

void small_energy_start(small_energy_t *small_energy, uint32_t now_ms)
{
    if (small_energy->state == SMALL_ENERGY_STATE_IDLE)
    {
        small_energy_select_next_target(small_energy, now_ms);
    }
}

void small_energy_stop(small_energy_t *small_energy)
{
    small_energy_reset_progress(small_energy);
}

void small_energy_update(small_energy_t *small_energy, uint32_t now_ms)
{
    if (small_energy->state != SMALL_ENERGY_STATE_ACTIVATING)
    {
        return;
    }

    // Auto hit after 1 second - commented out
    // if ((int32_t)(now_ms - small_energy->target_start_ms) >= 1000)
    // {
    //     small_energy_register_hit(small_energy, small_energy->current_target, now_ms);
    //     return;
    // }

    if ((int32_t)(now_ms - small_energy->deadline_ms) >= 0)
    {
        small_energy_restart_round(small_energy, now_ms);
    }
}

void small_energy_register_hit(small_energy_t *small_energy, uint8_t armor_index, uint32_t now_ms)
{
    if (small_energy->state != SMALL_ENERGY_STATE_ACTIVATING)
    {
        return;
    }

    if (armor_index >= SMALL_ENERGY_ARMOR_COUNT)
    {
        return;
    }

    // Special logic for the randomly lit armor plate
    if (armor_index == small_energy->current_target)
    {
        if (channel[1] < 600U) // Joystick up, hit the current target
        {
            // Proceed with normal hit
        }
        else if (channel[1] > 1400U) // Joystick down, hit one of the remaining armors
        {
            const uint8_t fixed_last_armor = 0U;
            uint8_t candidates[SMALL_ENERGY_ARMOR_COUNT];
            uint8_t candidate_count = 0;
            uint8_t i = 0;

            for (i = 0; i < SMALL_ENERGY_ARMOR_COUNT; i++)
            {
                if (i != small_energy->current_target &&
                    (small_energy->activated_mask & (1U << i)) == 0U &&
                    i != fixed_last_armor)
                {
                    candidates[candidate_count] = i;
                    candidate_count++;
                }
            }

            /* 若除了固定灯板外都没有可选项，则允许命中固定灯板 */
            if (candidate_count == 0U &&
                fixed_last_armor != small_energy->current_target &&
                (small_energy->activated_mask & (1U << fixed_last_armor)) == 0U)
            {
                candidates[0] = fixed_last_armor;
                candidate_count = 1U;
            }

            if (candidate_count > 0)
            {
                uint8_t hit_armor = candidates[rand() % candidate_count];
                small_energy->activated_mask |= (1U << hit_armor);
                small_energy->hit_count++;

                if (small_energy->hit_count >= SMALL_ENERGY_ARMOR_COUNT)
                {
                    small_energy->state = SMALL_ENERGY_STATE_SUCCESS;
                    small_energy->current_target = SMALL_ENERGY_INVALID_ARMOR;
                    small_energy->deadline_ms = 0U;
                    small_energy_refresh_lights(small_energy);
                    return;
                }

                small_energy_select_next_target(small_energy, now_ms);
                return;
            }
            else
            {
                // No remaining, perhaps fail or do nothing
                return;
            }
        }
        else
        {
            // Middle position, proceed with normal hit for current target
            // Proceed with normal hit
        }
    }

    if (armor_index != small_energy->current_target)
    {
        /* 击中非当前点亮装甲板，本轮直接失败并重新开始。 */
        small_energy_restart_round(small_energy, now_ms);
        return;
    }

    small_energy->activated_mask |= (1U << armor_index);
    small_energy->hit_count++;

    if (small_energy->hit_count >= SMALL_ENERGY_ARMOR_COUNT)
    {
        small_energy->state = SMALL_ENERGY_STATE_SUCCESS;
        small_energy->current_target = SMALL_ENERGY_INVALID_ARMOR;
        small_energy->deadline_ms = 0U;
        small_energy_refresh_lights(small_energy);
        return;
    }

    small_energy_select_next_target(small_energy, now_ms);
}
