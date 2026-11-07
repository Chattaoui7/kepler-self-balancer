#ifndef SAMPLE_H
#define SAMPLE_H


#include <stdint.h>

typedef enum 
{
    NORMAL,
    DEGRADED,
    SAFE,
}Task_status_t;

typedef struct 
{
    float  angle ;
    float  rate ; 
    float  timestamp ; 
    Task_status_t  state ; 
    uint32_t  sequence_number ; 

}IMU_sample;

typedef enum 
{
    I2C_STATUS_OK,
    I2C_STATUS_TIMEOUT,
    I2C_STATUS_ERROR

}I2C_status_t;



#endif /* SAMPLE_H */