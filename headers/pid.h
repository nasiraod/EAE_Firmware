#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float Kp;
    float Ki;
    float Kd;


    float tau;


    float limMin;
    float limMax;


    float T;


    float integrator;
    float prevError;
    float differentiator;
    float prevMeasurement;


    float out;

} PIDController;

void PIDController_Init(PIDController *pid);
float PIDController_Update(PIDController *pid, float setpoint, float measurement);

#ifdef __cplusplus
}
#endif