#ifndef LM35_H
#define LM35_H
#include <inttypes.h>

void LM35_Init();
float LM35_ReadTempC(void);

#endif