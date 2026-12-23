#ifndef IMU_H
#define IMU_H

#define mainQUEUE_Watchdog_TASK_PRIORITY          ( tskIDLE_PRIORITY + 4)
#define mainQUEUE_Watchdog_TASK_PERIOD_MS         pdMS_TO_TICKS( 100 ) // 100 ms == 10Hz

#define mainQUEUE_CONTROL_TASK_PRIORITY               ( tskIDLE_PRIORITY + 3)
#define mainQUEUE_CONTROL_TASK_PERIOD_MS              pdMS_TO_TICKS( 5 ) // 5 ms == 200 Hz 

#define mainQUEUE_PWM_TASK_PRIORITY               ( tskIDLE_PRIORITY + 2)
#define mainQUEUE_PWM_TASK_PERIOD_MS              pdMS_TO_TICKS( 5 ) // 100 ms == 10Hz

#define mainQUEUE_TELEMETRY_TASK_PRIORITY         ( tskIDLE_PRIORITY + 1)
#define mainQUEUE_TELEMETRY_TASK_PERIOD_MS        pdMS_TO_TICKS( 100 ) // 100 ms == 10Hz 

#define TWO_PI                          6.28318530718f
#define PERIOD                          0.005f
#define SCALE                           (1.0f / 8388607.5f)

#define ANGLE_LIMIT                     0.3f
#define FIALURE_LIMIT                   3
#define GOOD_LIMIT                      10

#define WDG_MISS_LIMIT                  3

#ifndef HANG_AT_CYCLE
#define HANG_AT_CYCLE                   250
#endif

void app_start_tasks(void) ;

/* webots_devices.h */
extern WbDeviceTag hip;
extern WbDeviceTag horizontal_motor;
extern int webots_time_step_ms;

extern typedef struct 
{
    float  angle ;
    float  rate ; 
    uint32_t  timestamp ; 
    uint32_t  sequence_number ; 
    double power ;
    
}IMU_sample;

extern typedef struct
{
    double force_n;
} MotorCommand_t;

/* Communication entre les tâches. */
static QueueHandle_t xMotorCommandQueue;
static TaskHandle_t xControlTaskHandle;

static void prvQueueControlTask(void *vparameter);
static void prvQueuePWMTask(void *vparameter);
static void prvQueueTelemetryTask(void *vparameter);

static void init_sample(IMU_sample *sample);

#endif /* IMU_H */