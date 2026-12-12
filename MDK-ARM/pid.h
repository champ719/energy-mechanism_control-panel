#ifndef PID_H
#define PID_H

typedef struct {
    float Kp;
    float Kd;
    float Ki;
    float I;
    float I_limit;
    int out_limit;
    float error;
    float pre_error;
		int output;
}PID_t;

float PID_coculate(PID_t *pid, float feedforward);

#endif
