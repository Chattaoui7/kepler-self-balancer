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

#define TWO_PI                          6.28318530718f
#define PERIOD                          0.005f
#define SCALE                           (1.0f / 8388607.5f)
#define mainQUEUE_IMU_TASK_PRIORITY     ( tskIDLE_PRIORITY + 3)
#define mainQUEUE_TASK_PERIOD_MS        pdMS_TO_TICKS( 5 ) // 5 ms 
#define ANGLE_LIMIT                     0.3f 
#define FIALURE_LIMIT                   3 
#define GOOD_LIMIT                      10

static void prvQueueIMUTask(void * vparameter );
I2C_status_t IMU_read(uint32_t cycle , IMU_sample *pra) ;
static uint32_t noise_hash( uint32_t seed , uint32_t input );
const char *I2C_StatusToString(I2C_status_t status);
const char *Task_StatusToString(Task_status_t status);
static void  init_sample(IMU_sample *pra);

typedef struct
{

    uint32_t start_cycle; 
    uint32_t length ; 
    I2C_status_t status ;

}table_logic_t;

static const table_logic_t fault_array[] = {

    {.start_cycle = 100 ,.length = 1 ,.status = I2C_STATUS_TIMEOUT},
    {.start_cycle = 200 ,.length = 2 ,.status = I2C_STATUS_ERROR},
    {.start_cycle = 300 ,.length = 3 ,.status = I2C_STATUS_ERROR}

};

void main_imu(void)
{
    xTaskCreate( prvQueueIMUTask,
                "fake_IMU",
                configMINIMAL_STACK_SIZE,
                NULL,
                mainQUEUE_IMU_TASK_PRIORITY,
                NULL);

    vTaskStartScheduler();
}

/*
static void prvQueueIMUTask( void * vparameter)
{
TickType_t  xNextWakeTime ; 
const TickType_t xBlockTime = mainQUEUE_TASK_PERIOD_MS;  

xNextWakeTime = xTaskGetTickCount(); 
while( tick_idx < 2500 )
{
    //console_print("FreeRTOS tick: %lu ticks : , mis : %llu \n",(unsigned long) xNextWakeTime, (unsigned long long) micsec);
    I2C_status_t status = I2C_STATUS_OK ; 
    vTaskDelayUntil(&xNextWakeTime, xBlockTime);
}

uint64_t max = 0 ; 
uint64_t min = clock_array[0];
uint64_t sum = 0  ; 

for (size_t i = 0; i < tick_idx ; i++)
{
    //console_print("the period_us : %llu \n" , ( long long unsigned ) array[i] );
    if ( clock_array[i] <= min)   min = clock_array[i] ;
    if (clock_array[i] > max )    max = clock_array[i] ; 
    sum += clock_array[i];
}
console_print("the min  : %llu , the max : %llu , the avrg : %llu \n" ,
                    ( long long unsigned ) min , 
                    (long long unsigned ) max , 
                    (long long unsigned ) (sum / tick_idx ));
            
vTaskDelete(NULL);

}
*/

static void prvQueueIMUTask( void *vparameter){

    TickType_t xNextWakeTime ;
    const TickType_t xBlockTime = mainQUEUE_TASK_PERIOD_MS ; 

    bool valid = true  ; 

    uint16_t bad_streak = 0  ; 
    uint16_t good_streak = 0 ;

    IMU_sample last_good_sample , pr , raw; 

    init_sample(&last_good_sample);
    init_sample(&pr);
    init_sample(&raw);

    I2C_status_t status  ; 
    Task_status_t state = NORMAL ; 

    xNextWakeTime = xTaskGetTickCount(); 
    for (size_t cycle = 0 ; cycle < 601 ; cycle++)
    {
        status  = IMU_read( cycle , &raw); // Read the IMU 
        pr.sequence_number ++;

        if(status == I2C_STATUS_ERROR || status == I2C_STATUS_TIMEOUT ){
            
            // if the read failds ? the angl and rate are already null 
            bad_streak++;
            good_streak=0 ;

            if(bad_streak >= FIALURE_LIMIT || state == SAFE )
            {
                /* SAFE MODE */
                valid = false ;
                state = SAFE;
                pr.angle = 0 ;
                pr.rate = 0 ;
                printf("I2c status is : %s ,  the angle  is  : %0.2f , the rate is : %0.2f , task state is : %s , good_streak : %d , bad_streak : %d \n" , 
                    I2C_StatusToString(status) , raw.angle , 
                    raw.rate , Task_StatusToString(state) , good_streak , bad_streak );
                fflush(stdout);
            }
            else 
            {
                valid = true ;
                state = DEGRADED ; 
                pr.angle = last_good_sample.angle ;
                pr.rate = last_good_sample.rate ;
                printf("I2c status is : %s ,  the angle  is  : %0.2f , the rate is : %0.2f , task state is : %s , good_streak : %d , bad_streak : %d \n" , 
                    I2C_StatusToString(status) , pr.angle , 
                    pr.rate , Task_StatusToString(state) , good_streak , bad_streak );
                fflush(stdout);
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
                    valid = false ;
                    state = SAFE; 
                    pr.angle = 0 ;
                    pr.rate = 0 ; 
                    printf("I2c status is : %s ,  the angle  is  : %0.2f , the rate is : %0.2f , task state is : %s , good_streak : %d , bad_streak : %d \n" , 
                        I2C_StatusToString(status) , raw.angle , 
                        raw.rate , Task_StatusToString(state) , good_streak , bad_streak );
                    fflush(stdout);
                }
                else
                {
                    valid = true ;
                    state = NORMAL ;
                    last_good_sample.angle = raw.angle ; 
                    last_good_sample.rate  = raw.rate ;
                    last_good_sample.sequence_number = pr.sequence_number ;
                    pr.angle = raw.angle ; 
                    pr.rate = raw.rate ;  
                    printf("I2c status is : %s ,  the angle  is  : %0.2f , the rate is : %0.2f , task state is : %s , good_streak : %d , bad_streak : %d \n" , 
                        I2C_StatusToString(status) , raw.angle , 
                        raw.rate , Task_StatusToString(state) , good_streak , bad_streak );
                    fflush(stdout);
                }
            }
            else
            {   
                /* SAFE MODE */
                good_streak = 0 ; 
                bad_streak = 0 ;
                valid = false ; 
                state = SAFE;
                pr.angle = 0 ;
                pr.rate = 0 ;
                printf("I2c status is : %s ,  the angle  is  : %0.2f , the rate is : %0.2f , task state is : %s , good_streak : %d , bad_streak : %d \n" , 
                    I2C_StatusToString(status) , raw.angle , 
                    raw.rate , Task_StatusToString(state) , good_streak , bad_streak );
                fflush(stdout);
            }
        }
        pr.state = state ;
        pr.timestamp = ( unsigned long )xNextWakeTime ; 
        vTaskDelayUntil(&xNextWakeTime, xBlockTime);
    }
    vTaskDelete(NULL);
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
    pra->state = NORMAL ; 
}