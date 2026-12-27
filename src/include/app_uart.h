#ifndef SRC_INCLUDE_APP_UART_H_
#define SRC_INCLUDE_APP_UART_H_

#include "app_types.h"

#define APP_UART_BAUDRATE       9600
#define APP_UART_DMA_LEN        188     /* DMA rx chunk: 4-byte aligned, > 4 */
#define APP_UART_RING_SIZE      512     /* power of two                     */
#define APP_UART_RING_MASK      (APP_UART_RING_SIZE - 1)

#define TUYA_FRAME_HDR0         0x55
#define TUYA_FRAME_HDR1         0xAA
#define TUYA_FRAME_VERSION      0x02
#define TUYA_FRAME_MAX_DATA     128     /* ES32 DP frames observed <= 62    */

typedef struct {
    uint8_t  ver;
    uint16_t seq;
    uint8_t  cmd;
    uint16_t len;
    uint8_t  data[TUYA_FRAME_MAX_DATA];
} tuyaFrame_t;

void app_uart_init(void);
void app_uart_poll(void);
uint8_t   app_uart_send(const uint8_t *buf, uint16_t len);

#endif /* SRC_INCLUDE_APP_UART_H_ */
