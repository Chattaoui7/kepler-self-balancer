#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <stdarg.h>
#include <signal.h>
#include <string.h>
#include <errno.h>
#include <sys/select.h>
#include <math.h>

#include "sample.h"
#include "imu.h"
#include "FreeRTOS.h"
#include "task.h"
#include "console.h"
#include "queue.h"
#include <stdbool.h>
#include <stdatomic.h>

static const table_logic_t fault_array[] = {

    {.start_cycle = 100 ,.length = 1 ,.status = I2C_STATUS_TIMEOUT},
    {.start_cycle = 200 ,.length = 2 ,.status = I2C_STATUS_ERROR},
    {.start_cycle = 300 ,.length = 3 ,.status = I2C_STATUS_ERROR}
};

static atomic_bool motors_locked = false ;

void main_imu(void)
{   
    QueueHandle_t xQueue = xQueueCreate( 1 , sizeof(IMU_sample));

    if(xQueue == NULL )
    {
        printf("xQueue wasn't created successfuly !! ");
        for( ;; );
    }

    xTaskCreate( prvQueueIMUTask,
                "IMU_Task",
                configMINIMAL_STACK_SIZE,
                (void *) xQueue,
                mainQUEUE_IMU_TASK_PRIORITY,
                NULL);

    xTaskCreate( prvQueueTelemetryTask,
                "telemetry_task",
                configMINIMAL_STACK_SIZE,
                (void *) xQueue,
                mainQUEUE_TELEMETRY_TASK_PRIORITY,
                NULL);

    xTaskCreate( prvQueueWatchdogTask,
                "Watchdog task",
                configMINIMAL_STACK_SIZE,
                (void *) xQueue,
                mainQUEUE_Watchdog_TASK_PRIORITY,
                NULL);

    xTaskCreate( prvQueuePWMTask,
                "PWM task",
                configMINIMAL_STACK_SIZE,
                (void *) xQueue,
                mainQUEUE_PWM_TASK_PRIORITY,
                NULL);

    vTaskStartScheduler();
}

static void prvQueuePWMTask(void *vparameter)
{
    TickType_t  xNextWakeTime = xTaskGetTickCount() ; 
    const TickType_t xBlockTime = mainQUEUE_PWM_TASK_PERIOD_MS ; 

    for(;;)
    {
        if(atomic_load(&motors_locked))
        {
            printf("[ prvQueuePWMTask INFO ] => OFF:\n");
            fflush(stdout);
            exit(EXIT_FAILURE);
        }
        else {
            printf("[ prvQueuePWMTask INFO ] => ON :\n");
            fflush(stdout);
        }
        vTaskDelayUntil(&xNextWakeTime, xBlockTime);
    }
}

static void prvQueueWatchdogTask(void *vparameter){

    /* Watch dog Task */

    fflush(stdout);

    QueueHandle_t xQueue  = (QueueHandle_t) vparameter;
    TickType_t  xNextWakeTime = xTaskGetTickCount() ; 
    const TickType_t xBlockTime = mainQUEUE_Watchdog_TASK_PERIOD_MS; 

    BaseType_t xstatus ;
    uint32_t pre_sec = 0 ; 
    uint32_t  miss_count = 0 ;
    
    IMU_sample sample ;
    init_sample(&sample);

    for(;;)
    {
        xstatus = xQueuePeek(xQueue , &sample , 0);
        if (xstatus == pdPASS ) {
            if (sample.sequence_number != pre_sec )
            {
                pre_sec = sample.sequence_number ; 
                miss_count = 0 ;
            }else {
                miss_count ++ ;
                if (miss_count >= WDG_MISS_LIMIT )
                {
                    atomic_store(&motors_locked , true);
                }
            }
        }
        vTaskDelayUntil(&xNextWakeTime, xBlockTime);
    }
}

static void prvQueueTelemetryTask( void *vparameter){

    QueueHandle_t xQueue  = (QueueHandle_t) vparameter;
    TickType_t  xNextWakeTime = xTaskGetTickCount() ; 
    IMU_sample sample ;
    init_sample(&sample);
    BaseType_t xstatus ;
    const TickType_t xBlockTime  = mainQUEUE_TELEMETRY_TASK_PERIOD_MS ; 
    for (;;)
    {
        xstatus = xQueuePeek(xQueue , &sample , 0 );
        if (xstatus == pdPASS  )
        {
            printf("[ prvQueueTelemetryTask INFO ] => age is : %d ,  the angle  is  : %0.2f , the rate is : %0.2f , xSequence_number is : %lu , xtimestamp : %lu \n" , 
                sample.age ,  sample.angle ,  sample.rate , sample.sequence_number ,(unsigned long) sample.timestamp );
            fflush(stdout);
        }
        else 
        {
            printf("[ prvQueueTelemetryTask INFO ] => read fails or empty : %d \n", xstatus);
            fflush(stdout);
        }
        vTaskDelayUntil(&xNextWakeTime, xBlockTime);
    }
}

static void prvQueueIMUTask( void *vparameter){

    QueueHandle_t xQueue  = (QueueHandle_t) vparameter;
    TickType_t xNextWakeTime = xTaskGetTickCount();  
    const TickType_t xBlockTime = mainQUEUE_IMU_TASK_PERIOD_MS ; 
    uint32_t  age = 0 ; 
    uint16_t good_streak = 0 ; 
    uint16_t bad_streak = 0  ; 
    uint32_t cycle = 0 ; 
    
    IMU_sample last_good_sample , pr , raw; 
    init_sample(&last_good_sample);
    init_sample(&pr);
    init_sample(&raw);
    I2C_status_t status  ; 
    Task_status_t state = NORMAL ; 

    for (;;)
    {
        if  (cycle == HANG_AT_CYCLE )
        {
            vTaskDelayUntil(&xNextWakeTime, pdMS_TO_TICKS( 500 ));
        }

        status  = IMU_read( cycle , &raw); // Read the IMU 
        pr.sequence_number ++;
        if(status == I2C_STATUS_ERROR || status == I2C_STATUS_TIMEOUT ){
            
            // if the read failds ? the angl and rate are almotors_locked null 
            bad_streak++;
            good_streak=0 ;
            if(bad_streak >= FIALURE_LIMIT || state == SAFE )
            {
                /* SAFE MODE */
                state = SAFE;
                pr.angle = 0 ;
                pr.rate = 0 ;
            }
            else 
            {
                /* DEGRADED MODE */
                age += 1 ;
                state = DEGRADED ; 
                pr.angle = last_good_sample.angle ;
                pr.rate = last_good_sample.rate ;
            }
        }
        else
        {
            // read "OK"
            if ( fabsf(raw.angle) <= ANGLE_LIMIT )
            {
                good_streak++;
                bad_streak=0;
                if (state == SAFE && good_streak < GOOD_LIMIT)
                {
                    /* SAFE MODE */
                    state = SAFE; 
                    pr.angle = 0 ;
                    pr.rate = 0 ;
                }
                else
                {
                    /* NORMAL MODE */
                    age = 0 ;
                    state = NORMAL ;
                    last_good_sample.angle = raw.angle ; 
                    last_good_sample.rate  = raw.rate ;
                    pr.angle = raw.angle ; 
                    pr.rate = raw.rate ;
                }
            }
            else
            {
                /* SAFE MODE */
                good_streak = 0 ; 
                bad_streak = 0 ;
                state = SAFE;
                pr.angle = 0 ;
                pr.rate = 0 ;
            }
        }
        pr.age = age ;
        pr.timestamp = ( unsigned long )xNextWakeTime ;

        BaseType_t xstatus = xQueueOverwrite( xQueue , &pr );
        if ( xstatus != pdPASS )    printf("%d", xstatus);
        cycle++;
        vTaskDelayUntil(&xNextWakeTime, xBlockTime);
    }
}

I2C_status_t IMU_read(uint32_t cycle , IMU_sample *pra) 
{
/*Fake MUI read , it return read status  from the IMU and fill in the data output */

    for (size_t i = 0 ; i < sizeof(fault_array)/sizeof(fault_array[0]); i++)
    {
        if (fault_array[i].start_cycle <= cycle && cycle < fault_array[i].start_cycle + fault_array[i].length) 
        {
            pra->angle = 0 ;
            pra->rate = 0 ;
            return fault_array[i].status ; 
        }
    }

    float time_s = cycle * PERIOD ;

    pra->angle          = 0.2f * sinf(TWO_PI * 0.2f * time_s) + 0.02f * (((float)(noise_hash(12345u , cycle * 2u) >> 8) * SCALE) - 1.0f);
    pra->rate           = 0.2f * TWO_PI * 0.2f * cosf(TWO_PI * 0.5f * time_s) + 0.02f * (((float)(noise_hash(12345u , cycle * 2u + 1 ) >> 8) * SCALE) - 1.0f);
    return I2C_STATUS_OK ; 
}

static uint32_t noise_hash( uint32_t seed , uint32_t input )
{
    uint32_t x = seed + input * 0x9E3779B9u ; 

    x ^= x >> 16;
    x *= 0x85EBCA6Bu;
    x ^= x >> 13;
    x *= 0xC2B2AE35u;
    x ^= x >> 16;

    return x ; 
}

const char *I2C_StatusToString(I2C_status_t status)
{
    switch (status)
    {
        case I2C_STATUS_OK:      return "OK";
        case I2C_STATUS_TIMEOUT: return "TIMEOUT";
        case I2C_STATUS_ERROR:   return "ERROR";
        default:                 return "UNKNOWN";
    }
}

const char *Task_StatusToString(Task_status_t status)
{
    switch (status)
    {
        case NORMAL:        return "NORMAL";
        case DEGRADED:      return "DEGRADED";
        case SAFE:          return "SAFE";
        default:            return "UNKNOWN";
    }
}

static void  init_sample(IMU_sample *pra){

    pra->angle = 0;
    pra->rate  = 0 ; 
    pra->sequence_number = 0 ; 
    pra->timestamp = 0 ; 
    pra->age = 0 ; 
}

