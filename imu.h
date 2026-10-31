#ifndef IMU_H
#define IMU_H

//extern volatile uint64_t clock_array[2500] ; 
//extern volatile uint64_t tick_idx = 0 ; 

void main_imu(void) ; 

I2C_status_t IMU_read(uint32_t cycle , IMU_sample *pra);

const char *I2C_StatusToString(I2C_status_t status);


#endif /* IMU_H */