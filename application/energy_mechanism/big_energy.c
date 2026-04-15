#include "energy_mechanism/big_energy.h"

#include <math.h>
#include <stdlib.h>

static void big_energy_refresh_lights(big_energy_t *big_energy)
{
    uint8_t i = 0U;

    for (i = 0U; i < BIG_ENERGY_ARMOR_COUNT; i++)
    {
        if ((big_energy->activated_mask & (1U << i)) != 0U)
        {
            big_energy->light_state[i] = BIG_ENERGY_LIGHT_SUCCESS;  // 2, activated
        }
        else
        {
            big_energy->light_state[i] = BIG_ENERGY_LIGHT_OFF;  // 3
        }
    }

    if (big_energy->state == BIG_ENERGY_STATE_SUCCESS)
    {
        for (i = 0U; i < BIG_ENERGY_ARMOR_COUNT; i++)
        {
            big_energy->light_state[i] = BIG_ENERGY_LIGHT_SUCCESS;
        }
        return;
    }

    for (i = 0U; i < BIG_ENERGY_ACTIVE_COUNT; i++)
    {
        if (big_energy->active_pair[i] < BIG_ENERGY_ARMOR_COUNT)
        {
            big_energy->light_state[big_energy->active_pair[i]] = BIG_ENERGY_LIGHT_ACTIVE;
        }
    }

    if (big_energy->first_hit_armor < BIG_ENERGY_ARMOR_COUNT)
    {
        big_energy->light_state[big_energy->first_hit_armor] = BIG_ENERGY_LIGHT_HIT;
    }
}

static void big_energy_select_pair(big_energy_t *big_energy, uint32_t now_ms)
{
    uint8_t candidates[BIG_ENERGY_ARMOR_COUNT];
    uint8_t candidate_count = 0;
    uint8_t i = 0;

    for (i = 0; i < BIG_ENERGY_ARMOR_COUNT; i++)
    {
        if ((big_energy->activated_mask & (1U << i)) == 0U)
        {
            candidates[candidate_count] = i;
            candidate_count++;
        }
    }

    if (candidate_count < 2)
    {
        // Not enough candidates, perhaps success or error
        big_energy->state = BIG_ENERGY_STATE_SUCCESS;
        big_energy->active_pair[0] = BIG_ENERGY_INVALID_ARMOR;
        big_energy->active_pair[1] = BIG_ENERGY_INVALID_ARMOR;
        big_energy->deadline_ms = 0U;
        big_energy_refresh_lights(big_energy);
        return;
    }

    uint8_t first_index = (uint8_t)(rand() % candidate_count);
    uint8_t second_index = first_index;
    while (second_index == first_index)
    {
        second_index = (uint8_t)(rand() % candidate_count);
    }

    big_energy->active_pair[0] = candidates[first_index];
    big_energy->active_pair[1] = candidates[second_index];
    big_energy->first_hit_armor = BIG_ENERGY_INVALID_ARMOR;
    big_energy->state = BIG_ENERGY_STATE_WAIT_FIRST_HIT;
    big_energy->deadline_ms = now_ms + BIG_ENERGY_FIRST_HIT_WINDOW_MS;
    big_energy_refresh_lights(big_energy);
}

static void big_energy_reset(big_energy_t *big_energy)
{
    uint8_t i = 0U;

    big_energy->state = BIG_ENERGY_STATE_IDLE;
    big_energy->group_count = 0U;
    big_energy->activated_mask = 0U;
    big_energy->first_hit_armor = BIG_ENERGY_INVALID_ARMOR;
    big_energy->deadline_ms = 0U;
    big_energy->speed_phase = 0.0f;

    for (i = 0U; i < BIG_ENERGY_ACTIVE_COUNT; i++)
    {
        big_energy->active_pair[i] = BIG_ENERGY_INVALID_ARMOR;
    }

    for (i = 0U; i < BIG_ENERGY_ARMOR_COUNT; i++)
    {
        big_energy->light_state[i] = BIG_ENERGY_LIGHT_OFF;
    }
}

static void big_energy_restart_current_group(big_energy_t *big_energy, uint32_t now_ms)
{
    /* 大能量失败只重开当前轮，不丢失已经完成的组数。 */
    big_energy_select_pair(big_energy, now_ms);
}

static uint8_t big_energy_is_active_armor(const big_energy_t *big_energy, uint8_t armor_index)
{
    uint8_t i = 0U;

    for (i = 0U; i < BIG_ENERGY_ACTIVE_COUNT; i++)
    {
        if (big_energy->active_pair[i] == armor_index)
        {
            return 1U;
        }
    }

    return 0U;
}

static uint8_t big_energy_get_other_armor(const big_energy_t *big_energy)
{
    if (big_energy->active_pair[0] == big_energy->first_hit_armor)
    {
        return big_energy->active_pair[1];
    }

    return big_energy->active_pair[0];
}

void big_energy_init(big_energy_t *big_energy, uint32_t seed)
{
    srand(seed + 97U);
    big_energy_reset(big_energy);
}

void big_energy_start(big_energy_t *big_energy, uint32_t now_ms)
{
    if (big_energy->state == BIG_ENERGY_STATE_IDLE)
    {
        big_energy_select_pair(big_energy, now_ms);
    }
}

void big_energy_stop(big_energy_t *big_energy)
{
    big_energy_reset(big_energy);
}

void big_energy_update(big_energy_t *big_energy, uint32_t now_ms)
{
    if (big_energy->state == BIG_ENERGY_STATE_WAIT_FIRST_HIT || big_energy->state == BIG_ENERGY_STATE_WAIT_SECOND_HIT)
    {
        if ((int32_t)(now_ms - big_energy->deadline_ms) >= 0)
        {
            big_energy_restart_current_group(big_energy, now_ms);
        }
    }
}

void big_energy_register_hit(big_energy_t *big_energy, uint8_t armor_index, uint32_t now_ms)
{
    if (armor_index >= BIG_ENERGY_ARMOR_COUNT)
    {
        return;
    }

    if (big_energy->state == BIG_ENERGY_STATE_WAIT_FIRST_HIT)
    {
        if (big_energy_is_active_armor(big_energy, armor_index) == 0U)
        {
            /* 首击打错目标，立即重开当前轮。 */
            big_energy_restart_current_group(big_energy, now_ms);
            return;
        }

        big_energy->first_hit_armor = armor_index;
        big_energy->activated_mask |= (1U << armor_index);
        /* 首击成功后，切到第二击短窗口，便于实验室里验证 1 秒补击逻辑。 */
        big_energy->state = BIG_ENERGY_STATE_WAIT_SECOND_HIT;
        big_energy->deadline_ms = now_ms + BIG_ENERGY_SECOND_HIT_WINDOW_MS;
        big_energy_refresh_lights(big_energy);
        return;
    }

    if (big_energy->state == BIG_ENERGY_STATE_WAIT_SECOND_HIT)
    {
        if (armor_index != big_energy_get_other_armor(big_energy))
        {
            /* 第二击必须命中另一块点亮装甲板，否则当前轮失败。 */
            big_energy_restart_current_group(big_energy, now_ms);
            return;
        }

        big_energy->activated_mask |= (1U << armor_index);
        big_energy->group_count++;
        if (big_energy->group_count >= BIG_ENERGY_GROUP_TARGET)
        {
            big_energy->state = BIG_ENERGY_STATE_SUCCESS;
            big_energy->first_hit_armor = BIG_ENERGY_INVALID_ARMOR;
            big_energy->deadline_ms = 0U;
            big_energy_refresh_lights(big_energy);
            return;
        }

        big_energy_select_pair(big_energy, now_ms);
    }
}

int16_t big_energy_get_target_speed(big_energy_t *big_energy, uint8_t run_enabled, uint8_t rotation_direction)
{
    static const float speed_amplitude = 1.0f;
    static const float speed_frequency = 2.0f;
    float speed_bias = 2.090f - speed_amplitude;
    float target_speed = 0.0f;

    if (run_enabled == 0U)
    {
        return 0;
    }

    big_energy->speed_phase += 0.005f;
    if (big_energy->speed_phase >= 60000.0f)
    {
        big_energy->speed_phase = 0.0f;
    }

    target_speed = 9.55f * (speed_amplitude * sinf(speed_frequency * big_energy->speed_phase) + speed_bias) * 240.0f;
    if (rotation_direction == 1U)
    {
        target_speed = -target_speed;
    }

    return (int16_t)target_speed;
}
