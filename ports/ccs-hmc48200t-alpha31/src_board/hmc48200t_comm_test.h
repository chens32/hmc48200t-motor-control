#ifndef HMC48200T_COMM_TEST_H
#define HMC48200T_COMM_TEST_H

#include <stdbool.h>

bool HMC48200T_testCanInternalLoopback(void);
bool HMC48200T_testCanFdInternalLoopback(void);
bool HMC48200T_testRs485UartInternalLoopback(void);

#endif
