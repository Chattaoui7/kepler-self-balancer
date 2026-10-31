#ifndef SAMPLE_H
#define SAMPLE_H


#include <stdint.h>

typedef struct 
{
    float  angle ;
    float  rate ; 
    float  timestamp ; 
    float  flag ; 
    float  sequence_number ; 

}IMU_sample;


typedef enum 
{
    I2C_STATUS_OK,
    I2C_STATUS_TIMEOUT,
    I2C_STATUS_ERROR

}I2C_status_t;








#endif /* SAMPLE_H */