#include "app_circuit_breaker.h"
#include "app_uart.h"
#include "board_ztu.h"
#include "tuya_proto.h"

/* DMA receive buffer: first 4 bytes hold the hardware byte count. */
typedef struct {
    uint32_t dma_len;
    uint8_t  data[APP_UART_DMA_LEN];
} uartDmaBuf_t;

typedef enum {
    PARSE_HDR0 = 0,
    PARSE_HDR1,
    PARSE_VER,
    PARSE_SEQ_H,
    PARSE_SEQ_L,
    PARSE_CMD,
    PARSE_LEN_H,
    PARSE_LEN_L,
    PARSE_DATA,
    PARSE_CSUM,
} parseState_t;

static uartDmaBuf_t s_rxbuf;
static uint8_t  s_ring[APP_UART_RING_SIZE];
static volatile uint16_t s_head;     /* shared with the RX IRQ */
static volatile uint16_t s_tail;     /* shared with the RX IRQ */
static volatile uint32_t s_ringOverflow;

#define APP_UART_OVERFLOW_LOG_MS    5000
#define APP_UART_CSUM_LOG_MS        1000

static uint32_t s_ringOverflowLoggedAt;
static uint32_t s_csumErrors;
static uint32_t s_csumLoggedAt;

static parseState_t s_state;
static tuyaFrame_t  s_frame;
static uint16_t s_idx;
static uint16_t s_dlen;
static uint8_t  s_csum;

/*********************************************************************
 * @fn      ringPut
 *
 * @brief   Append bytes to the RX ring (IRQ context). Drops bytes and
 *          counts them when the ring is full.
 *
 * @param   data - source bytes
 * @param   len  - number of bytes
 *
 * @return  None
 */
static void ringPut(const uint8_t *data, uint16_t len) {
    uint16_t i;
    for (i = 0; i < len; i++) {
        uint16_t next = (uint16_t)((s_head + 1) & APP_UART_RING_MASK);
        if (next == s_tail) {
            s_ringOverflow++;
            return;
        }
        s_ring[s_head] = data[i];
        s_head = next;
    }
}

/*********************************************************************
 * @fn      ringGet
 *
 * @brief   Pop one byte from the RX ring.
 *
 * @param   out - destination
 *
 * @return  1 if a byte was read, 0 when empty
 */
static uint8_t ringGet(uint8_t *out) {
    if (s_head == s_tail) {
        return 0;
    }
    *out = s_ring[s_tail];
    s_tail = (uint16_t)((s_tail + 1) & APP_UART_RING_MASK);
    return 1;
}

/*********************************************************************
 * @fn      uartRecvCb
 *
 * @brief   DMA RX callback (IRQ): move the hardware chunk into the ring.
 *
 * @return  None
 */
static void uartRecvCb(void) {
    uint16_t len = (uint16_t)s_rxbuf.dma_len;
    if (len > APP_UART_DMA_LEN) {
        len = APP_UART_DMA_LEN;
    }
    ringPut(s_rxbuf.data, len);
    s_rxbuf.dma_len = 0;
}

/*********************************************************************
 * @fn      parserFeed
 *
 * @brief   Feed one byte into the 0x55AA frame state machine. Complete
 *          frames are handed to the protocol layer.
 *
 * @param   b - received byte
 *
 * @return  None
 */
static void parserFeed(uint8_t b) {
    switch (s_state) {
    case PARSE_HDR0:
        if (b == TUYA_FRAME_HDR0) {
            s_csum = b;
            s_state = PARSE_HDR1;
        }
        break;
    case PARSE_HDR1:
        if (b == TUYA_FRAME_HDR1) {
            s_csum += b;
            s_state = PARSE_VER;
        } else if (b == TUYA_FRAME_HDR0) {
            s_csum = TUYA_FRAME_HDR0;
        } else {
            s_state = PARSE_HDR0;
        }
        break;
    case PARSE_VER:
        s_frame.ver = b;
        s_csum += b;
        s_state = PARSE_SEQ_H;
        break;
    case PARSE_SEQ_H:
        s_frame.seq = (uint16_t)b << 8;
        s_csum += b;
        s_state = PARSE_SEQ_L;
        break;
    case PARSE_SEQ_L:
        s_frame.seq |= b;
        s_csum += b;
        s_state = PARSE_CMD;
        break;
    case PARSE_CMD:
        s_frame.cmd = b;
        s_csum += b;
        s_state = PARSE_LEN_H;
        break;
    case PARSE_LEN_H:
        s_dlen = (uint16_t)b << 8;
        s_csum += b;
        s_state = PARSE_LEN_L;
        break;
    case PARSE_LEN_L:
        s_dlen |= b;
        s_csum += b;
        if (s_dlen > TUYA_FRAME_MAX_DATA) {
            s_state = PARSE_HDR0;               /* oversized: resync */
        } else if (s_dlen == 0) {
            s_state = PARSE_CSUM;
        } else {
            s_idx = 0;
            s_state = PARSE_DATA;
        }
        break;
    case PARSE_DATA:
        s_frame.data[s_idx++] = b;
        s_csum += b;
        if (s_idx >= s_dlen) {
            s_state = PARSE_CSUM;
        }
        break;
    case PARSE_CSUM:
        if (b == s_csum) {
            s_frame.len = s_dlen;
            tuya_proto_onFrame(&s_frame);
        } else {
            s_csumErrors++;
            if (clock_time_exceed(s_csumLoggedAt, APP_UART_CSUM_LOG_MS * 1000)) {
                s_csumLoggedAt = clock_time();
                printf("tuya: bad csum (exp 0x%02x got 0x%02x), total %d\r\n", s_csum, b, s_csumErrors);
            }
        }
        s_state = PARSE_HDR0;
        break;
    default:
        s_state = PARSE_HDR0;
        break;
    }
}

/*********************************************************************
 * @fn      app_uart_init
 *
 * @brief   Configure pins and the hardware UART (9600 8N1, DMA RX/TX).
 *
 * @return  None
 */
void app_uart_init(void) {
    memset(&s_rxbuf, 0, sizeof(s_rxbuf));
    s_head = s_tail = 0;
    s_ringOverflow = 0;
    s_ringOverflowLoggedAt = clock_time();
    s_csumErrors = 0;
    s_csumLoggedAt = clock_time();
    s_state = PARSE_HDR0;

    drv_uart_pin_set(GPIO_UART_TX, GPIO_UART_RX);
    drv_uart_init(APP_UART_BAUDRATE, (uint8_t *)&s_rxbuf, sizeof(uartDmaBuf_t), uartRecvCb);
}

/*********************************************************************
 * @fn      ringOverflowCheck
 *
 * @brief   Report and clear the RX ring overflow counter (main loop,
 *          at most once per APP_UART_OVERFLOW_LOG_MS).
 *
 * @return  None
 */
static void ringOverflowCheck(void) {
    uint32_t lost;
    uint32_t r;

    if (!s_ringOverflow ||
        !clock_time_exceed(s_ringOverflowLoggedAt, APP_UART_OVERFLOW_LOG_MS * 1000)) {
        return;
    }
    r = drv_disable_irq();
    lost = s_ringOverflow;
    s_ringOverflow = 0;
    drv_restore_irq(r);
    s_ringOverflowLoggedAt = clock_time();
    printf("tuya: rx ring overflow, %d bytes lost\r\n", lost);
}

/*********************************************************************
 * @fn      app_uart_poll
 *
 * @brief   Drain the RX ring through the frame parser. Called from
 *          app_task, never from IRQ context.
 *
 * @return  None
 */
void app_uart_poll(void) {
    uint8_t b;
    while (ringGet(&b)) {
        parserFeed(b);
    }
    ringOverflowCheck();
}

/*********************************************************************
 * @fn      app_uart_send
 *
 * @brief   Transmit a raw frame via DMA (waits for the previous TX to
 *          finish inside the driver).
 *
 * @param   buf - frame bytes
 * @param   len - frame length
 *
 * @return  1 if accepted, 0 otherwise
 */
uint8_t app_uart_send(const uint8_t *buf, uint16_t len) {
    if (len == 0 || len > APP_UART_DMA_LEN) {
        return 0;
    }
    if (drv_uart_tx_start((uint8_t *)buf, len)) {
        return 1;
    }
    return 0;
}
