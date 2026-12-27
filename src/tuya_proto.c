#include "app_circuit_breaker.h"
#include "tuya_proto.h"
#include "app_datapoint.h"
#include "app_time.h"

/* One-shot soft reset, defined in src/zb_appCb.c. */
extern int32_t app_softReset(void *arg);

/* Tuya command ids (module <-> MCU). */
#define TUYA_CMD_UNBIND           0x00
#define TUYA_CMD_PRODUCT_INFO     0x01
#define TUYA_CMD_NET_STATUS_SYNC  0x02
#define TUYA_CMD_RESET_PAIR       0x03
#define TUYA_CMD_DP_SET           0x04   /* module -> MCU: receive DP   */
#define TUYA_CMD_DP_RESPONSE      0x05   /* MCU -> module: DP confirmed */
#define TUYA_CMD_DP_REPORT        0x06   /* MCU -> module: DP report    */
#define TUYA_CMD_DP_REPORT_NOLINK 0x2C   /* MCU -> module: DP report, no linkage */
#define TUYA_CMD_MCU_VERSION      0x0B
#define TUYA_CMD_OTA_INIT         0x0C
#define TUYA_CMD_OTA_REQ          0x0D
#define TUYA_CMD_OTA_RESULT       0x0E
#define TUYA_CMD_NET_STATUS_Q     0x20
#define TUYA_CMD_TIME_SYNC        0x24
#define TUYA_CMD_DP_QUERY         0x28

#define TUYA_RESP_TIMEOUT_US      (500 * 1000)  /* 500 ms */
#define TUYA_TXQ_NUM              4
#define TUYA_TX_RETRY_DP          1             /* one extra attempt for 0x04 */
#define TUYA_TX_RETRY_REQ         1             /* one extra attempt for other requests */
#define TUYA_TX_RETRY_RESP        3             /* send attempts for terminal responses */

typedef enum {
    TX_FREE = 0,
    TX_QUEUED,
    TX_SENT,
} txState_t;

typedef struct {
    txState_t state;
    uint8_t  retries;
    uint8_t  expectResp;         /* 1: ES32 must answer this request      */
    uint16_t seq;
    uint8_t  cmd;
    uint32_t sentAt;
    uint16_t len;
    uint8_t  buf[10 + TUYA_FRAME_MAX_DATA];
} txSlot_t;

static txSlot_t s_txq[TUYA_TXQ_NUM];
static uint16_t s_txSeq = 0;
static uint8_t  s_lastNetStatus = 0xFF;
static uint8_t  s_pidInfo[TUYA_PROTO_PID_INFO_MAX + 1];
static uint8_t  s_pidInfoLen = 0;
static uint8_t  s_mcuVersion = 0;
static uint8_t  s_pidResends = 0;
static bool     s_netNotified = false;   /* any unsolicited 0x02 sent yet */
static uint32_t s_initTime;              /* clock_time() at tuya_proto_init */
static uint32_t s_lastRxAt;              /* clock_time() of the last valid frame from ES32 */

#if (TUYA_OTA_PROBE == ON)
static int32_t tuya_proto_otaProbeCb(void *arg);
#endif
static int32_t tuya_proto_pidRetryCb(void *arg);

/*********************************************************************
 * @fn      tuya_checksum
 *
 * @brief   Sum of all frame bytes before the checksum field, mod 256.
 *
 * @param   buf - frame bytes
 * @param   len - number of bytes
 *
 * @return  checksum
 */
static uint8_t tuya_checksum(const uint8_t *buf, uint16_t len) {
    uint16_t i;
    uint8_t sum = 0;
    for (i = 0; i < len; i++) {
        sum += buf[i];
    }
    return sum;
}

/*********************************************************************
 * @fn      tuya_proto_logFrame
 *
 * @brief   Debug log of one Tuya frame exchanged with ES32, guarded
 *          by DEBUG_UART_EN.
 *
 * @param   dir  - "TX" or "RX"
 * @param   cmd  - command id
 * @param   seq  - sequence number
 * @param   data - payload bytes
 * @param   dlen - payload length
 *
 * @return  None
 */
static void tuya_proto_logFrame(const char *dir, uint8_t cmd, uint16_t seq, const uint8_t *data, uint16_t dlen) {
    uint16_t i;
    uint32_t r;

    if (!DEBUG_UART_EN) {
        return;
    }
    /* One atomic section: the byte loop must not interleave with the
     * header or with prints from interrupt context. */
    r = drv_disable_irq();
    APP_DEBUG(DEBUG_UART_EN, "tuya: %s cmd=0x%02x seq=0x%04x len=%d data=", dir, cmd, seq, dlen);
    for (i = 0; i < dlen; i++) {
        TRACE("%02x", data[i]);
    }
    TRACE("\r\n");
    drv_restore_irq(r);
}

/*********************************************************************
 * @fn      tuya_proto_enqueue
 *
 * @brief   Build one 0x55AA request frame (own sequence number) and
 *          put it into the TX queue.
 *
 * @param   cmd    - command id
 * @param   data   - payload (may be NULL when len == 0)
 * @param   len    - payload length
 * @param   retries- extra send attempts after a response timeout
 *
 * @return  1 if queued, 0 if the queue is full or len is too big
 */
static uint8_t tuya_proto_enqueue(uint8_t cmd, const uint8_t *data, uint16_t len, uint8_t retries) {
    int i;

    if (len > TUYA_FRAME_MAX_DATA) {
        return 0;
    }
    for (i = 0; i < TUYA_TXQ_NUM; i++) {
        txSlot_t *s = &s_txq[i];
        if (s->state == TX_FREE) {
            s->buf[0] = TUYA_FRAME_HDR0;
            s->buf[1] = TUYA_FRAME_HDR1;
            s->buf[2] = TUYA_FRAME_VERSION;
            s->buf[3] = (uint8_t)(s_txSeq >> 8);
            s->buf[4] = (uint8_t)(s_txSeq & 0xff);
            s->buf[5] = cmd;
            s->buf[6] = (uint8_t)(len >> 8);
            s->buf[7] = (uint8_t)(len & 0xff);
            if (len) {
                memcpy(&s->buf[8], data, len);
            }
            s->buf[8 + len] = tuya_checksum(s->buf, (uint16_t)(8 + len));

            s->seq = s_txSeq;
            s_txSeq = (s_txSeq >= 0xFFF0) ? 0 : (uint16_t)(s_txSeq + 1);
            s->cmd = cmd;
            s->len = (uint16_t)(9 + len);
            s->retries = retries;
            s->expectResp = 1;
            s->state = TX_QUEUED;
            return 1;
        }
    }
    printf("tuya: tx queue full\r\n");
    return 0;
}

/*********************************************************************
 * @fn      tuya_proto_enqueueResp
 *
 * @brief   Build one terminal response frame (echoes the requester's
 *          sequence number, no answer expected) and queue it.
 *
 * @param   cmd     - command id
 * @param   echoSeq - sequence number to echo back
 * @param   data    - payload (may be NULL when len == 0)
 * @param   len     - payload length
 *
 * @return  1 if queued, 0 if the queue is full or len is too big
 */
static uint8_t tuya_proto_enqueueResp(uint8_t cmd, uint16_t echoSeq, const uint8_t *data, uint16_t len) {
    int i;

    if (len > TUYA_FRAME_MAX_DATA) {
        return 0;
    }
    for (i = 0; i < TUYA_TXQ_NUM; i++) {
        txSlot_t *s = &s_txq[i];
        if (s->state == TX_FREE) {
            s->buf[0] = TUYA_FRAME_HDR0;
            s->buf[1] = TUYA_FRAME_HDR1;
            s->buf[2] = TUYA_FRAME_VERSION;
            s->buf[3] = (uint8_t)(echoSeq >> 8);
            s->buf[4] = (uint8_t)(echoSeq & 0xff);
            s->buf[5] = cmd;
            s->buf[6] = (uint8_t)(len >> 8);
            s->buf[7] = (uint8_t)(len & 0xff);
            if (len) {
                memcpy(&s->buf[8], data, len);
            }
            s->buf[8 + len] = tuya_checksum(s->buf, (uint16_t)(8 + len));

            s->seq = echoSeq;
            s->cmd = cmd;
            s->len = (uint16_t)(9 + len);
            s->retries = TUYA_TX_RETRY_RESP;     /* extra attempts if the send fails */
            s->expectResp = 0;
            s->state = TX_QUEUED;
            return 1;
        }
    }
    printf("tuya: tx queue full\r\n");
    return 0;
}

/*********************************************************************
 * @fn      tuya_proto_init
 *
 * @brief   Reset the queue and ask ES32 for its product info (0x01).
 *
 * @return  None
 */
void tuya_proto_init(void) {
    memset(s_txq, 0, sizeof(s_txq));
    s_txSeq = 0;
    s_lastNetStatus = 0xFF;
    s_pidResends = 0;
    s_netNotified = false;
    s_initTime = clock_time();
    s_lastRxAt = clock_time();
    tuya_proto_enqueue(TUYA_CMD_PRODUCT_INFO, NULL, 0, 0);
#if (TUYA_OTA_PROBE == ON)
    /* One-shot capability probe: version query, then an OTA initiate
     * with a deliberately wrong checksum. ES32 must answer 0x0B and
     * either reject 0x0C (0x01) or ignore it; no image is ever sent. */
    TL_ZB_TIMER_SCHEDULE(tuya_proto_otaProbeCb, NULL, TIMEOUT_3SEC);
#endif
}

/*********************************************************************
 * @fn      tuya_proto_netStatus
 *
 * @brief   Current Tuya network status derived from the BDB state.
 *
 * @return  0x00 not joined, 0x01 joined, 0x03 pairing in progress
 */
uint8_t tuya_proto_netStatus(void) {
    if (zb_isDeviceJoinedNwk()) {
        return 0x01;
    }
    if (BDB_STATE_GET() == BDB_STATE_COMMISSIONING_NETWORK_STEER) {
        return 0x03;
    }
    return 0x00;
}

/*********************************************************************
 * @fn      tuya_proto_txStep
 *
 * @brief   Run the TX state machine: terminal responses go out first
 *          and free the slot at once, a pending request enforces the
 *          response timeout with optional retry, then the next queued
 *          request is sent (one frame per poll).
 *
 * @return  None
 */
static void tuya_proto_txStep(void) {
    int i;

    /* Terminal responses: send and free on success. A failed send keeps
     * the slot queued for another attempt, bounded by retries. */
    for (i = 0; i < TUYA_TXQ_NUM; i++) {
        txSlot_t *s = &s_txq[i];
        if (s->state == TX_QUEUED && s->expectResp == 0) {
            if (app_uart_send(s->buf, s->len)) {
                tuya_proto_logFrame("TX", s->cmd, s->seq, &s->buf[8], (uint16_t)(s->len - 9));
                s->state = TX_FREE;
            } else if (s->retries) {
                s->retries--;
            } else {
                printf("tuya: tx failed for resp cmd 0x%02x\r\n", s->cmd);
                s->state = TX_FREE;
            }
            return;                             /* one frame per poll */
        }
    }

    /* A pending request waits for its response (timeout + retry). */
    for (i = 0; i < TUYA_TXQ_NUM; i++) {
        txSlot_t *s = &s_txq[i];
        if (s->state == TX_SENT) {
            if (clock_time_exceed(s->sentAt, TUYA_RESP_TIMEOUT_US)) {
                if (s->retries) {
                    s->retries--;
                    s->sentAt = clock_time();
                    tuya_proto_logFrame("TX", s->cmd, s->seq, &s->buf[8], (uint16_t)(s->len - 9));
                    app_uart_send(s->buf, s->len);
                } else if (s->cmd == TUYA_CMD_PRODUCT_INFO) {
                    /* No product info: chain of retries (3 fast, then
                     * every 15 s) until ES32 finally answers 0x01. */
                    s->state = TX_FREE;
                    TL_ZB_TIMER_SCHEDULE(tuya_proto_pidRetryCb, NULL,
                                         (s_pidResends < 3) ? TIMEOUT_1SEC : TIMEOUT_15SEC);
                    s_pidResends++;
                    printf("tuya: no product info, resend #%d in %s\r\n",
                           s_pidResends, (s_pidResends <= 3) ? "1s" : "15s");
                } else {
                    /* Include the DP so a silent ES32 is attributable.
                     * tl_printf supports %c %d %s %o %x only (no %u). */
                    if (s->cmd == TUYA_CMD_DP_SET && s->len >= 10) {
#if UART_PRINTF_MODE
                        static const char *const dpTypes[] = {
                            "raw", "bool", "value", "str", "enum", "bitmap",
                        };
                        uint8_t type = s->buf[9];
                        APP_DEBUG(DEBUG_UART_EN,
                                  "tuya: timeout waiting resp for cmd 0x%02x (dp=%d type=%s)\r\n",
                                  s->cmd, s->buf[8],
                                  (type < sizeof(dpTypes) / sizeof(dpTypes[0]))
                                      ? dpTypes[type] : "?");
#endif
                    } else {
                        APP_DEBUG(DEBUG_UART_EN,
                                  "tuya: timeout waiting resp for cmd 0x%02x\r\n", s->cmd);
                    }
                    s->state = TX_FREE;
                }
            }
            return;                             /* one transaction at a time */
        }
    }

    /* Next queued request in line. */
    for (i = 0; i < TUYA_TXQ_NUM; i++) {
        txSlot_t *s = &s_txq[i];
        if (s->state == TX_QUEUED) {
            if (!app_uart_send(s->buf, s->len)) {
                if (s->retries) {
                    s->retries--;               /* retry on the next poll */
                } else {
                    printf("tuya: tx failed for cmd 0x%02x\r\n", s->cmd);
                    s->state = TX_FREE;
                }
                return;
            }
            s->state = TX_SENT;
            s->sentAt = clock_time();
            tuya_proto_logFrame("TX", s->cmd, s->seq, &s->buf[8], (uint16_t)(s->len - 9));
            return;
        }
    }
}

/*********************************************************************
 * @fn      tuya_proto_recover
 *
 * @brief   UART watchdog: after TUYA_RX_SILENCE_MS without a valid frame
 *          from ES32, reinit the UART and resync the protocol state
 *          (drop the pending queue, ask for product info again and force
 *          a net status notification, as after a peer reboot).
 *
 * @return  None
 */
static void tuya_proto_recover(void) {
    printf("tuya: no rx for %d s, uart reinit\r\n", TUYA_RX_SILENCE_MS / 1000);

    app_uart_init();                        /* ring, parser, DMA, pins    */
    memset(s_txq, 0, sizeof(s_txq));         /* stale transactions        */
    s_lastNetStatus = 0xFF;                 /* forces 0x02 (+0x28 if joined) */
    s_lastRxAt = clock_time();
    tuya_proto_enqueue(TUYA_CMD_PRODUCT_INFO, NULL, 0, 0);
}

/*********************************************************************
 * @fn      tuya_proto_poll
 *
 * @brief   Main service routine (app_task): receive side first, then the
 *          UART watchdog, network status change notification, then the
 *          TX machine.
 *
 * @return  None
 */
void tuya_proto_poll(void) {
    uint8_t st;

    app_uart_poll();

    if (clock_time_exceed(s_lastRxAt, TUYA_RX_SILENCE_MS * 1000)) {
        tuya_proto_recover();
    }

    st = tuya_proto_netStatus();
    if (!s_netNotified) {
        /* Suppress early 00/03 pushes until the grace period expires;
         * a join notifies immediately, like the stock firmware. */
        if (st == 0x01 || clock_time_exceed(s_initTime, TUYA_NETSTATUS_GRACE_MS * 1000)) {
            if (tuya_proto_enqueue(TUYA_CMD_NET_STATUS_SYNC, &st, 1, TUYA_TX_RETRY_REQ)) {
                s_netNotified = true;
                s_lastNetStatus = st;
                if (st == 0x01) {
                    tuya_proto_sendDpQuery();   /* in network: full dump once per entry */
                }
            }
        }
    } else if (st != s_lastNetStatus) {
        if (tuya_proto_enqueue(TUYA_CMD_NET_STATUS_SYNC, &st, 1, TUYA_TX_RETRY_REQ)) {
            s_lastNetStatus = st;
            if (st == 0x01) {
                tuya_proto_sendDpQuery();   /* in network: full dump once per entry */
            }
        }
    }

    tuya_proto_txStep();
}

/*********************************************************************
 * @fn      tuya_proto_onFrame
 *
 * @brief   Dispatch a complete frame from the transport layer.
 *
 * @param   f - parsed 0x55AA frame
 *
 * @return  None
 */
void tuya_proto_onFrame(const tuyaFrame_t *f) {
    int i;
    uint8_t rsp[8];
    uint16_t sentLen;

    s_lastRxAt = clock_time();
    tuya_proto_logFrame("RX", f->cmd, f->seq, f->data, f->len);

    /* Release the pending transaction on a matching response. Ordinary
     * replies echo our seq + cmd; the 0x05 reply to a DP_SET never does
     * (ES32 stamps its own counter - stock captures: 0 of 50 echoes), and
     * for DP18 ES32 stays silent altogether, confirming through a DP
     * report instead - so those cases are matched by the echoed payload. */
    for (i = 0; i < TUYA_TXQ_NUM; i++) {
        txSlot_t *s = &s_txq[i];
        if (s->state != TX_SENT) {
            continue;
        }
        if (s->cmd == f->cmd && s->seq == f->seq) {
            s->state = TX_FREE;                     /* plain seq echo */
            break;
        }
        if (s->cmd == TUYA_CMD_DP_SET &&
            (f->cmd == TUYA_CMD_DP_RESPONSE || f->cmd == TUYA_CMD_DP_REPORT)) {
            sentLen = (uint16_t)(s->len - 9);       /* our payload length */
            if (sentLen > 0 && f->len == sentLen &&
                memcmp(f->data, &s->buf[8], sentLen) == 0) {
                s->state = TX_FREE;                 /* payload echo */
                break;
            }
        }
    }

    switch (f->cmd) {
    case TUYA_CMD_PRODUCT_INFO: {               /* response to our 0x01 */
        s_pidInfoLen = (f->len < TUYA_PROTO_PID_INFO_MAX)
                     ? (uint8_t)f->len : TUYA_PROTO_PID_INFO_MAX;
        memcpy(s_pidInfo, f->data, s_pidInfoLen);
        s_pidInfo[s_pidInfoLen] = 0;
        printf("tuya: product info %s\r\n", s_pidInfo);
        break;
    }

    case TUYA_CMD_MCU_VERSION:                  /* response to our 0x0B */
        if (f->len >= 1) {
            s_mcuVersion = f->data[0];
            printf("tuya: mcu version 0x%02x\r\n", s_mcuVersion);
        }
        break;

    case TUYA_CMD_OTA_INIT:                     /* response to our 0x0C probe */
        printf("tuya: 0x0C resp len=%d data0=0x%02x\r\n",
               f->len, (f->len >= 1) ? f->data[0] : 0xFF);
        break;

    case TUYA_CMD_DP_REPORT:                    /* 0x06/0x2C: accept + map */
    case TUYA_CMD_DP_REPORT_NOLINK:
        /* The serial protocol requires a failure response while the
         * device is not paired: the report cannot reach the gateway. */
        rsp[0] = (tuya_proto_netStatus() == 0x01) ? 0x01 : 0x00;
        tuya_proto_enqueueResp(f->cmd, f->seq, rsp, 1);
        app_datapoint_handleDp(f->data, f->len);
        break;

    case TUYA_CMD_DP_RESPONSE:                  /* 0x05: confirmed state */
        rsp[0] = 0x01;
        tuya_proto_enqueueResp(TUYA_CMD_DP_RESPONSE, f->seq, rsp, 1);
        app_datapoint_handleDp(f->data, f->len);
        break;

    case TUYA_CMD_NET_STATUS_Q:                 /* 0x20 */
        rsp[0] = tuya_proto_netStatus();
        tuya_proto_enqueueResp(TUYA_CMD_NET_STATUS_Q, f->seq, rsp, 1);
        break;

    case TUYA_CMD_TIME_SYNC: {                  /* 0x24 from local counter */
        uint32_t utc = 0;
        uint32_t local = 0;

        if (!app_time_isSynced()) {
            break;                              /* no real time yet: stay silent */
        }
        app_time_getUnix(&utc, &local);
        rsp[0] = (uint8_t)(utc >> 24);
        rsp[1] = (uint8_t)(utc >> 16);
        rsp[2] = (uint8_t)(utc >> 8);
        rsp[3] = (uint8_t)(utc);
        rsp[4] = (uint8_t)(local >> 24);
        rsp[5] = (uint8_t)(local >> 16);
        rsp[6] = (uint8_t)(local >> 8);
        rsp[7] = (uint8_t)(local);
        tuya_proto_enqueueResp(TUYA_CMD_TIME_SYNC, f->seq, rsp, 8);
        break;
    }

    case TUYA_CMD_RESET_PAIR:                   /* 0x03 from ES32 button */
        tuya_proto_enqueueResp(TUYA_CMD_RESET_PAIR, f->seq, NULL, 0);
        if (f->len >= 1 && f->data[0] == 0x01) {
            if (zb_isDeviceJoinedNwk()) {
                nlme_leave_req_t req;
                ZB_IEEE_ADDR_COPY(req.deviceAddr, g_zbMacPib.extAddress);
                req.rejoin = 0;
                req.removeChildren = 0;
                zb_nlmeLeaveReq(&req);          /* leaveCnf starts steering */
            } else {
                bdb_networkSteerStart();
            }
        } else if (f->len >= 1 && f->data[0] == 0x00) {
            /* ACK first: let the terminal frame go out, then reset. */
            TL_ZB_TIMER_SCHEDULE(app_softReset, NULL, TIMEOUT_250MS);
        }
        break;

    case TUYA_CMD_OTA_REQ:                      /* 0x0D: fail, no payload */
        rsp[0] = 0x01;
        tuya_proto_enqueueResp(TUYA_CMD_OTA_REQ, f->seq, rsp, 1);
        break;

    case TUYA_CMD_OTA_RESULT:                   /* 0x0E: acknowledge */
        rsp[0] = 0x00;
        tuya_proto_enqueueResp(TUYA_CMD_OTA_RESULT, f->seq, rsp, 1);
        break;

    case TUYA_CMD_UNBIND:                       /* ACK of our 0x00 */
    case TUYA_CMD_NET_STATUS_SYNC:              /* ACK of our 0x02 */
    case TUYA_CMD_DP_SET:                       /* ACK of our 0x04 */
    case TUYA_CMD_DP_QUERY:                     /* ACK of our 0x28 */
        break;

    default:
        printf("tuya: unknown cmd 0x%02x len %d\r\n", f->cmd, f->len);
        break;
    }
}

/*********************************************************************
 * @fn      tuya_proto_sendDpSet
 *
 * @brief   Send a DP message to ES32 (cmd 0x04), one retry on timeout.
 *
 * @param   dpMsg - dp/type/len16be/value bytes
 * @param   len   - message length
 *
 * @return  None
 */
void tuya_proto_sendDpSet(const uint8_t *dpMsg, uint16_t len) {
    tuya_proto_enqueue(TUYA_CMD_DP_SET, dpMsg, len, TUYA_TX_RETRY_DP);
}

/*********************************************************************
 * @fn      tuya_proto_sendUnbind
 *
 * @brief   Notify ES32 that the device was removed from the network.
 *
 * @return  None
 */
void tuya_proto_sendUnbind(void) {
    uint8_t v = 0x01;
    tuya_proto_enqueue(TUYA_CMD_UNBIND, &v, 1, TUYA_TX_RETRY_REQ);
}

/*********************************************************************
 * @fn      tuya_proto_sendDpQuery
 *
 * @brief   Ask ES32 for a full DP report (cmd 0x28).
 *
 * @return  None
 */
void tuya_proto_sendDpQuery(void) {
    tuya_proto_enqueue(TUYA_CMD_DP_QUERY, NULL, 0, TUYA_TX_RETRY_REQ);
}

#if (TUYA_OTA_PROBE == ON)
/*********************************************************************
 * @fn      tuya_proto_otaProbeCb
 *
 * @brief   Send 0x0B (MCU version query) and 0x0C (OTA initiate with
 *          an intentionally invalid checksum) once, 3 s after boot.
 *
 * @param   arg - unused
 *
 * @return  -1 (one-shot)
 */
static int32_t tuya_proto_otaProbeCb(void *arg) {
    uint8_t probe[17];

    (void)arg;

    /* PID reported by ES32 itself, default to the observed one. */
    if (s_pidInfoLen == 8) {
        memcpy(probe, s_pidInfo, 8);
    } else {
        memcpy(probe, "geabeatp", 8);
    }
    probe[8]  = 0x40;                           /* version 1.0.0       */
    probe[9]  = 0x00;                           /* size 0x00001000     */
    probe[10] = 0x00;
    probe[11] = 0x10;
    probe[12] = 0x00;
    probe[13] = 0xDE;                           /* wrong checksum      */
    probe[14] = 0xAD;
    probe[15] = 0xBE;
    probe[16] = 0xEF;

    tuya_proto_enqueue(TUYA_CMD_MCU_VERSION, NULL, 0, 0);
    tuya_proto_enqueue(TUYA_CMD_OTA_INIT, probe, 17, 0);
    return -1;
}
#endif /* TUYA_OTA_PROBE */

/*********************************************************************
 * @fn      tuya_proto_pidRetryCb
 *
 * @brief   One-shot retry of the product info request when ES32 did
 *          not answer: 3 fast resends, then every 15 s, until a
 *          response is stored in s_pidInfo.
 *
 * @param   arg - unused
 *
 * @return  -1 (one-shot)
 */
static int32_t tuya_proto_pidRetryCb(void *arg) {
    (void)arg;

    if (s_pidInfoLen > 0) {
        return -1;                          /* answered: stop the chain */
    }
    tuya_proto_enqueue(TUYA_CMD_PRODUCT_INFO, NULL, 0, 0);
    return -1;
}
