#ifndef SRC_INCLUDE_APP_TIME_H_
#define SRC_INCLUDE_APP_TIME_H_

#include "app_types.h"

void app_time_init(void);
void app_time_onReadRsp(uint32_t utc, uint32_t localTime);
void app_time_getUnix(uint32_t *utc, uint32_t *local);
bool app_time_isSynced(void);

#endif /* SRC_INCLUDE_APP_TIME_H_ */
