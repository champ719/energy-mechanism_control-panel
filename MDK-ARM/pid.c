#include "pid.h"

float PID_coculate(PID_t *PID)
{
    float P=0,I=0,D=0;
		int out;
    
    P=(PID->Kp)*PID->error;
	D=(PID->Kd)*(PID->error-PID->pre_error);
	PID->I+=PID->Ki * PID->error;

    if(PID->I>=PID->I_limit||PID->I<=-PID->I_limit)
    {
        if(PID->I>0)
        {
            PID->I=PID->I_limit;
					
        }
        else
        {
            PID->I=-PID->I_limit;
        }
    }

    out=P+PID->I+D;

    if(out>=PID->out_limit||out<=-PID->out_limit)
	{
		if(out>0)
		{
			out=PID->out_limit;
		}
		else
		{
			out=-PID->out_limit;
		}
		
	}
	
	PID->output = out;

    PID->pre_error=PID->error;

    return out;
}


