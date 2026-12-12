
#include "CAN_receive.h"
#include "main.h"
#include "energy_mechanism/energy_mechanism.h"

extern CAN_HandleTypeDef hcan1;
extern CAN_HandleTypeDef hcan2;
extern uint8_t hitted[5];
extern energy_mechanism_t g_energy_mechanism;


void can_filter_init(void)
{

    CAN_FilterTypeDef can_filter_st;
    can_filter_st.FilterActivation = ENABLE;
    can_filter_st.FilterMode = CAN_FILTERMODE_IDMASK;
    can_filter_st.FilterScale = CAN_FILTERSCALE_32BIT;
    can_filter_st.FilterIdHigh = 0x0000;
    can_filter_st.FilterIdLow = 0x0000;
    can_filter_st.FilterMaskIdHigh = 0x0000;
    can_filter_st.FilterMaskIdLow = 0x0000;
    can_filter_st.FilterBank = 0;
    can_filter_st.FilterFIFOAssignment = CAN_RX_FIFO0;
    HAL_CAN_ConfigFilter(&hcan1, &can_filter_st);
    HAL_CAN_Start(&hcan1);
    HAL_CAN_ActivateNotification(&hcan1, CAN_IT_RX_FIFO0_MSG_PENDING);


    can_filter_st.SlaveStartFilterBank = 14;
    can_filter_st.FilterBank = 14;
    HAL_CAN_ConfigFilter(&hcan2, &can_filter_st);
    HAL_CAN_Start(&hcan2);
    HAL_CAN_ActivateNotification(&hcan2, CAN_IT_RX_FIFO0_MSG_PENDING);



}

#define get_motor_measure(ptr, data)                                    \
    {                                                                   \
        (ptr)->last_ecd = (ptr)->ecd;                                   \
        (ptr)->ecd = (uint16_t)((data)[0] << 8 | (data)[1]);            \
        (ptr)->speed_rpm = (uint16_t)((data)[2] << 8 | (data)[3]);      \
        (ptr)->given_current = (uint16_t)((data)[4] << 8 | (data)[5]);  \
        (ptr)->temperate = (data)[6];                                   \
    }


extern motor_measure_t motor_chassis;

static CAN_TxHeaderTypeDef  chassis_tx_message;
uint8_t              chassis_can_send_data[8];

/* 保存最后一次发送给灯板的light_state，用于过滤灯板回传的显示命令 */
static uint8_t last_sent_light_state[5] = {0U};

void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
    CAN_RxHeaderTypeDef rx_header;
    uint8_t rx_data[8];

    HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &rx_header, rx_data);

    if (hcan->Instance == CAN1)
    {
        switch (rx_header.StdId)
        {
            case 0x201:
            {
                get_motor_measure(&motor_chassis, rx_data);
                break;
            }
            default:
            {
                break;
            }
        }
    }
    else if (hcan->Instance == CAN2)
    {
        /* 灯板CAN通讯处理：
           0x001~0x005 为C板发给五块灯板的RXID
           0x101~0x105 为灯板发回C板的TXID
           一旦收到灯板TXID消息，认为对应装甲已击中，将C板的 light_state 设为 2 */
        if (rx_header.StdId >= 0x101 && rx_header.StdId <= 0x105)
        {
            uint8_t armor_index = rx_header.StdId - 0x101;

            if (rx_data[0] != 0U)
            {
                hitted[armor_index] = 1U;
                g_energy_mechanism.light_state[armor_index] = 2U;
            }
        }
        else if (rx_header.StdId >= 0x001 && rx_header.StdId <= 0x005)
        {
            uint8_t armor_index = rx_header.StdId - 0x001;
            
            /* 只有当接收的data[0]不等于最后发送的light_state，且不为0时，才认为是命中 */
            if (rx_data[0] != last_sent_light_state[armor_index] && rx_data[0] != 0U)
            {
                hitted[armor_index] = 1U;
                g_energy_mechanism.light_state[armor_index] = 2U;
            }
        }
    }
}


void ctrl_3508(int16_t current)
{
    uint32_t send_mail_box;
    uint8_t motor_can_send_data[8] = {0U};
    chassis_tx_message.StdId = 0x200;
    chassis_tx_message.IDE = CAN_ID_STD;
    chassis_tx_message.RTR = CAN_RTR_DATA;
    chassis_tx_message.DLC = 0x08;

    /* CAN 0x200 bytes 0..1 control motor ID 1; keep IDs 2..4 at zero. */
    motor_can_send_data[0] = (uint8_t)((uint16_t)current >> 8);
    motor_can_send_data[1] = (uint8_t)current;

    HAL_CAN_AddTxMessage(&hcan1, &chassis_tx_message, motor_can_send_data, &send_mail_box);
}

void ctrl_6020(int16_t current,int moter_ID)
{
    uint32_t send_mail_box;
    chassis_tx_message.StdId = 0x1FF;
    chassis_tx_message.IDE = CAN_ID_STD;
    chassis_tx_message.RTR = CAN_RTR_DATA;
    chassis_tx_message.DLC = 0x08;

    chassis_can_send_data[0] = current >> 8;
    chassis_can_send_data[1] = current;

    HAL_CAN_AddTxMessage(&hcan1, &chassis_tx_message, chassis_can_send_data, &send_mail_box);
}

void Ctrl_ws2812(uint16_t ID, uint8_t light_state, uint8_t hit_state, uint8_t color)
{
	   uint32_t send_mail_box;
    chassis_tx_message.StdId = ID;
    chassis_tx_message.IDE = CAN_ID_STD;
    chassis_tx_message.RTR = CAN_RTR_DATA;
    chassis_tx_message.DLC = 0x08;

    chassis_can_send_data[0] = light_state;
		chassis_can_send_data[1] = hit_state;
		chassis_can_send_data[2] = color;

    /* 保存发送的light_state，用于过滤灯板回传 */
    if (ID >= 0x001 && ID <= 0x005)
    {
        last_sent_light_state[ID - 0x001] = light_state;
    }

    HAL_CAN_AddTxMessage(&hcan2, &chassis_tx_message, chassis_can_send_data, &send_mail_box);
}

