#ifndef IMU_H
#define IMU_H

#define mainQUEUE_Watchdog_TASK_PRIORITY          ( tskIDLE_PRIORITY + 4)
#define mainQUEUE_Watchdog_TASK_PERIOD_MS         pdMS_TO_TICKS( 100 ) // 100 ms == 10Hz

#define mainQUEUE_IMU_TASK_PRIORITY               ( tskIDLE_PRIORITY + 3)
#define mainQUEUE_IMU_TASK_PERIOD_MS              pdMS_TO_TICKS( 5 ) // 5 ms == 200 Hz 

#define mainQUEUE_PWM_TASK_PRIORITY               ( tskIDLE_PRIORITY + 2)
#define mainQUEUE_PWM_TASK_PERIOD_MS              pdMS_TO_TICKS( 100 ) // 100 ms == 10Hz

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
#define HANG_AT_CYCLE                   200
#endif

void main_imu(void) ;

static void prvQueueIMUTask(void * vparameter );
static void prvQueueTelemetryTask( void *vparameter);
static void prvQueueWatchdogTask(void *vparameter);
static void prvQueuePWMTask(void *vparameter);

I2C_status_t IMU_read(uint32_t cycle , IMU_sample *pra) ;
static uint32_t noise_hash( uint32_t seed , uint32_t input );
const char *I2C_StatusToString(I2C_status_t status);
const char *Task_StatusToString(Task_status_t status);
static void  init_sample(IMU_sample *pra); 

I2C_status_t IMU_read(uint32_t cycle , IMU_sample *pra);

const char *I2C_StatusToString(I2C_status_t status);

#endif /* IMU_H */