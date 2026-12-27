#ifndef SRC_INCLUDE_TUYA_PROTO_H_
#define SRC_INCLUDE_TUYA_PROTO_H_

#include "app_types.h"
#include "app_uart.h"

#define TUYA_PROTO_PID_INFO_MAX 64

/* Set to OFF after the stage-1 capability check (owner's decision). */
#define TUYA_OTA_PROBE          OFF

#define TUYA_DP_FAST_POLL_MS    5000
#define TUYA_DP_FULL_POLL_MS    60000

/* No unsolicited 0x02 during the first seconds after init, unless joined. */
#define TUYA_NETSTATUS_GRACE_MS  5000

/* Reinit the UART and resync the protocol after this much ES32 silence. */
#define TUYA_RX_SILENCE_MS      60000

void tuya_proto_init(void);
void tuya_proto_poll(void);
void tuya_proto_onFrame(const tuyaFrame_t *frame);

void tuya_proto_sendDpSet(const uint8_t *dpMsg, uint16_t len);   /* cmd 0x04 */
void tuya_proto_sendUnbind(void);                      /* cmd 0x00 */
void tuya_proto_sendDpQuery(void);                     /* cmd 0x28 */
uint8_t   tuya_proto_netStatus(void);

#endif /* SRC_INCLUDE_TUYA_PROTO_H_ */
