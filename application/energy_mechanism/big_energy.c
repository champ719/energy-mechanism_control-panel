#include "energy_mechanism/big_energy.h"
#include "energy_mechanism/energy_mechanism_config.h"

#include <math.h>
#include <stdlib.h>

static void big_energy_refresh_lights(big_energy_t *big_energy)
{
    uint8_t i = 0U;

    for (i = 0U; i < BIG_ENERGY_ARMOR_COUNT; i++)
    {
        /* 默认全部为“其它”(1)：不区分已激活/未激活，只有当前待激活目标为 0 */
        big_energy->light_state[i] = BIG_ENERGY_LIGHT_OTHER;
    }

    if (big_energy->state == BIG_ENERGY_STATE_SUCCESS)
    {
        /* 成功状态下已无“待激活目标”，保持全部为 1 */
        return;
    }

    for (i = 0U; i < BIG_ENERGY_ACTIVE_COUNT; i++)
    {
        if (big_energy->active_pair[i] < BIG_ENERGY_ARMOR_COUNT)
        {
            big_energy->light_state[big_energy->active_pair[i]] = BIG_ENERGY_LIGHT_PENDING;
        }
    }

    /* 第一击后进入等待窗口：已命中的那一片不再属于“待激活”，保持为 1 */
    if (big_energy->state == BIG_ENERGY_STATE_WAIT_SECOND_HIT &&
        big_energy->first_hit_armor < BIG_ENERGY_ARMOR_COUNT)
    {
        big_energy->light_state[big_energy->first_hit_armor] = BIG_ENERGY_LIGHT_OTHER;
    }
}

static void big_energy_select_pair(big_energy_t *big_energy, uint32_t now_ms)
{
    /* 每组随机点亮两块装甲：不限制单块装甲可被点亮/击打的次数 */
    uint8_t first = (uint8_t)(rand() % BIG_ENERGY_ARMOR_COUNT);
    uint8_t second = first;
    while (second == first)
    {
        second = (uint8_t)(rand() % BIG_ENERGY_ARMOR_COUNT);
    }

    big_energy->active_pair[0] = first;
    big_energy->active_pair[1] = second;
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
    big_energy->speed_start_ms = 0U;

    for (i = 0U; i < BIG_ENERGY_ACTIVE_COUNT; i++)
    {
        big_energy->active_pair[i] = BIG_ENERGY_INVALID_ARMOR;
    }

    for (i = 0U; i < BIG_ENERGY_ARMOR_COUNT; i++)
    {
        big_energy->light_state[i] = BIG_ENERGY_LIGHT_OTHER;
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
    /* active_pair[1] 可能为 INVALID（仅剩 1 块未激活装甲时） */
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

    /* 固定在范围内随机挑选 a, w（每次上电/初始化确定一次） */
    const float rand_unit = (float)rand() / (float)RAND_MAX;
    const float rand_unit2 = (float)rand() / (float)RAND_MAX;
    big_energy->speed_a = BIG_ENERGY_SPEED_A_MIN + (BIG_ENERGY_SPEED_A_MAX - BIG_ENERGY_SPEED_A_MIN) * rand_unit;
    big_energy->speed_w = BIG_ENERGY_SPEED_W_MIN + (BIG_ENERGY_SPEED_W_MAX - BIG_ENERGY_SPEED_W_MIN) * rand_unit2;
    big_energy->speed_start_ms = 0U;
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
        /* 不限制单块装甲只能命中一次：activated_mask 不再参与组选择 */
        /* 首击成功后，切到第二击短窗口，便于实验室里验证 1 秒补击逻辑。 */
        big_energy->group_count++;

        /* 每命中一次即完成 1 组（hit_state=group_count） */
        if (big_energy->group_count >= BIG_ENERGY_GROUP_TARGET)
        {
            big_energy->state = BIG_ENERGY_STATE_SUCCESS;
            big_energy->first_hit_armor = BIG_ENERGY_INVALID_ARMOR;
            big_energy->deadline_ms = 0U;
            big_energy_refresh_lights(big_energy);
            return;
        }

        /* 成功命中当前组其中一片后，保持当前组 1.5 秒，等待另一片是否也能命中 */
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
            return;
        }

        /* 不限制单块装甲只能命中一次：activated_mask 不再参与组选择 */
        big_energy->first_hit_armor = BIG_ENERGY_INVALID_ARMOR;
        big_energy_select_pair(big_energy, now_ms);
    }
}

int16_t big_energy_get_target_speed(big_energy_t *big_energy, uint8_t run_enabled, uint8_t rotation_direction, uint32_t now_ms)
{
    if (run_enabled == 0U)
    {
        return 0;
    }

    if (big_energy->speed_start_ms == 0U)
    {
        big_energy->speed_start_ms = now_ms;
    }

    /* t: 秒 */
    const float t = ((float)(now_ms - big_energy->speed_start_ms)) / 1000.0f;
    const float a = big_energy->speed_a;
    const float w = big_energy->speed_w;
    const float b = 2.090f - a;
    const float spd_rad_s = a * sinf(w * t) + b;
    /* 转换到电机转子转速(rpm)：rpm = rad/s * 60/(2π) * 总减速比 */
    float target_speed = spd_rad_s * 9.549296f * ENERGY_TOTAL_REDUCTION_RATIO;
    if (rotation_direction == 1U)
    {
        target_speed = -target_speed;
    }

    return (int16_t)target_speed;
}
