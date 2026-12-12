#include "pid.h"

float PID_coculate(PID_t *pid, float feedforward)
{
    const float proportional = pid->Kp * pid->error;
    const float derivative = pid->Kd * (pid->error - pid->pre_error);
    pid->I += pid->Ki * pid->error;

    if (pid->I > pid->I_limit)
    {
        pid->I = pid->I_limit;
    }
    else if (pid->I < -pid->I_limit)
    {
        pid->I = -pid->I_limit;
    }

    float output = proportional + pid->I + derivative + feedforward;
    if (output > (float)pid->out_limit)
    {
        output = (float)pid->out_limit;
    }
    else if (output < -(float)pid->out_limit)
    {
        output = -(float)pid->out_limit;
    }

    pid->output = (int)output;
    pid->pre_error = pid->error;
    return (float)pid->output;
}


